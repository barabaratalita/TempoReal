#include "app_tasks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"
#include "esp_timer.h"
#include "esp_log.h"

#include "config.h"
#include "app_types.h"
#include "audio_i2s.h"
#include "fir.h"
#include "dsp_fft.h"
#include "event_detect.h"
#include "note.h"

static const char *TAG = "app";

/* Event group de processamento (event + fft -> note) */
#define BIT_EVENT_DONE (1u << 0)
#define BIT_FFT_DONE   (1u << 1)
#define BITS_ALL       (BIT_EVENT_DONE | BIT_FFT_DONE)

/* Event group de sistema: barreira de partida + estado */
#define SYNC_ACQ       (1u << 0)
#define SYNC_DISPATCH  (1u << 1)
#define SYNC_EVENT     (1u << 2)
#define SYNC_FFT       (1u << 3)
#define SYNC_NOTE      (1u << 4)
#define SYNC_DISPLAY   (1u << 5)
#define SYNC_MONITOR   (1u << 6)
#define SYNC_ALL       (0x7Fu)
#define BIT_AUDIO_LOST (1u << 8)

/* ---------- Recursos compartilhados ---------- */
static float s_buf[NUM_BUFFERS][BLOCK_SIZE];     /* buffers ping-pong (ja filtrados) */

static QueueHandle_t      s_ready_q;     /* buffers prontos      (acq -> dispatch)    */
static QueueHandle_t      s_result_q;    /* resultados           (note -> display)    */
static QueueHandle_t      s_latest_q;    /* mailbox (len 1): ultimo resultado         */
static QueueSetHandle_t   s_qset;        /* display espera result_q OU stats_sem      */
static SemaphoreHandle_t  s_free_sem;    /* contador: buffers livres p/ aquisicao     */
static SemaphoreHandle_t  s_stats_sem;   /* binario: timer pede relatorio de stats    */
static SemaphoreHandle_t  s_mutex;       /* protege s_stats                           */
static SemaphoreHandle_t  s_print_mutex; /* recursivo: protege a serial               */
static EventGroupHandle_t s_eg;          /* EVENT_DONE | FFT_DONE                     */
static EventGroupHandle_t s_sys_eg;      /* barreira + AUDIO_LOST                     */
static TimerHandle_t      s_stats_timer, s_refrac_timer, s_wd_timer;

static TaskHandle_t h_acq, h_dispatch, h_event, h_fft, h_note, h_display, h_monitor;

static volatile bool     s_refractory;   /* true durante o tempo refratario */
static volatile uint32_t s_overruns;     /* blocos descartados pela aquisicao */
static volatile uint32_t s_audio_lost;   /* vezes que o watchdog disparou */

/* Trabalho em andamento (no maximo 1 bloco, garantido pelo ping-pong) */
typedef struct {
    block_msg_t msg;
    float       energy;
    bool        event;
    float       freq_hz;
    uint32_t    event_us, fft_us;
} job_t;
static job_t s_job;

typedef struct {
    uint32_t blocks, deadline_miss, wait_timeouts, result_drops, events;
    uint32_t max_fir_us, max_event_us, max_fft_us, max_note_us, max_proc_us;
    uint64_t sum_proc_us;
    /* medidos pela task_monitor */
    uint32_t mon_samples, max_ready_depth, min_free_buffers, max_jitter_us;
} stats_t;
static stats_t s_stats = { .min_free_buffers = 0xFFFFFFFFu };

static inline uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }
static inline void print_lock(void)   { xSemaphoreTakeRecursive(s_print_mutex, portMAX_DELAY); }
static inline void print_unlock(void) { xSemaphoreGiveRecursive(s_print_mutex); }
static inline void barrier(EventBits_t my) { xEventGroupSync(s_sys_eg, my, SYNC_ALL, portMAX_DELAY); }

/* ======================================================================
 * Callbacks dos timers de software (rodam na task "Tmr Svc": nao bloquear)
 * ====================================================================== */
static void refrac_cb(TimerHandle_t t) { s_refractory = false; }

static void wd_cb(TimerHandle_t t)
{
    __atomic_fetch_add(&s_audio_lost, 1, __ATOMIC_RELAXED);
    xEventGroupSetBits(s_sys_eg, BIT_AUDIO_LOST);
}

static void stats_cb(TimerHandle_t t) { xSemaphoreGive(s_stats_sem); }

/* ======================================================================
 * task_acq: stream buffer (alimentado pela ISR do I2S) -> FIR -> buffer ativo
 * ====================================================================== */
static void task_acq(void *arg)
{
    fir_t fir;
    fir_init(&fir);                 /* estado do FIR vive aqui e nunca e reiniciado */

    float raw[I2S_CHUNK_SAMPLES];
    int      w = 0, pos = 0;
    uint32_t block_id = 0, fir_us = 0;

    barrier(SYNC_ACQ);              /* espera todas as tarefas estarem prontas */
    if (audio_start() != ESP_OK) {
        ESP_LOGE(TAG, "falha ao iniciar I2S");
        vTaskDelete(NULL);
    }
    xTimerStart(s_wd_timer, 0);

    for (;;) {
        int got = audio_read(raw, I2S_CHUNK_SAMPLES);     /* dorme ate a ISR entregar */
        int i = 0;
        while (i < got) {
            int n = got - i;
            if (n > BLOCK_SIZE - pos) n = BLOCK_SIZE - pos;

            int64_t t0 = esp_timer_get_time();
            for (int k = 0; k < n; k++)
                s_buf[w][pos + k] = fir_process(&fir, raw[i + k]);   /* FIR antes do buffer */
            fir_us += (uint32_t)(esp_timer_get_time() - t0);

            pos += n;
            i   += n;

            if (pos == BLOCK_SIZE) {                      /* buffer completo */
                pos = 0;
                xTimerReset(s_wd_timer, 0);               /* chegou bloco: rearma watchdog */
                xEventGroupClearBits(s_sys_eg, BIT_AUDIO_LOST);

                if (xSemaphoreTake(s_free_sem, 0) == pdTRUE) {   /* ha buffer livre? */
                    block_msg_t m = {
                        .buf_idx    = (uint8_t)w,
                        .block_id   = block_id,
                        .t_ready_us = esp_timer_get_time(),
                        .fir_us     = fir_us,
                    };
                    xQueueSend(s_ready_q, &m, 0);         /* troca ping-pong */
                    w ^= 1;
                } else {
                    /* Processamento atrasado: descarta o bloco e reaproveita o buffer */
                    __atomic_fetch_add(&s_overruns, 1, __ATOMIC_RELAXED);
                }
                block_id++;
                fir_us = 0;
            }
        }
    }
}

/* ======================================================================
 * task_dispatch: inicio de ciclo de 64 ms. Passa o indice do buffer no VALOR
 * da notificacao e acorda energia/evento e FFT em paralelo.
 * ====================================================================== */
static void task_dispatch(void *arg)
{
    barrier(SYNC_DISPATCH);
    for (;;) {
        block_msg_t m;
        xQueueReceive(s_ready_q, &m, portMAX_DELAY);       /* 1. existe buffer pronto? */
        s_job.msg = m;
        xEventGroupClearBits(s_eg, BITS_ALL);
        xTaskNotify(h_event, m.buf_idx, eSetValueWithOverwrite);   /* 2. energia + evento */
        xTaskNotify(h_fft,   m.buf_idx, eSetValueWithOverwrite);   /* 3. FFT (paralelo)   */
    }
}

/* ======================================================================
 * task_event: energia + evento. Tempo refratario controlado por timer one-shot.
 * ====================================================================== */
static void task_event(void *arg)
{
    event_det_t det;
    event_init(&det);               /* estado do detector persiste entre blocos */
    barrier(SYNC_EVENT);

    for (;;) {
        uint32_t idx;
        xTaskNotifyWait(0, 0xFFFFFFFFu, &idx, portMAX_DELAY);
        const float *y = s_buf[idx & 1u];

        int64_t t0 = esp_timer_get_time();
        float e = event_energy(y, BLOCK_SIZE);
        bool ev = event_update(&det, e, s_refractory);
        s_job.event_us = (uint32_t)(esp_timer_get_time() - t0);
        s_job.energy = e;
        s_job.event  = ev;

        if (ev) {
            s_refractory = true;
            xTimerReset(s_refrac_timer, 0);                /* libera apos EVENT_REFRACTORY_MS */
        }
        xEventGroupSetBits(s_eg, BIT_EVENT_DONE);
    }
}

/* ======================================================================
 * task_fft: FFT 1024 pontos e frequencia dominante (80..1200 Hz)
 * ====================================================================== */
static void task_fft(void *arg)
{
    fft_init();
    barrier(SYNC_FFT);
    for (;;) {
        uint32_t idx;
        xTaskNotifyWait(0, 0xFFFFFFFFu, &idx, portMAX_DELAY);
        const float *y = s_buf[idx & 1u];

        int64_t t0 = esp_timer_get_time();
        float f = fft_dominant_freq(y);
        s_job.fft_us = (uint32_t)(esp_timer_get_time() - t0);
        s_job.freq_hz = f;

        xEventGroupSetBits(s_eg, BIT_FFT_DONE);
    }
}

/* ======================================================================
 * task_note: encontro (event group) -> nota -> confere prazo -> libera buffer
 * ====================================================================== */
static void task_note(void *arg)
{
    barrier(SYNC_NOTE);
    for (;;) {
        bool timeout = false;
        EventBits_t b = xEventGroupWaitBits(s_eg, BITS_ALL, pdTRUE, pdTRUE,
                                            pdMS_TO_TICKS(BLOCK_PERIOD_MS));
        if ((b & BITS_ALL) != BITS_ALL) {                   /* estourou 64 ms */
            timeout = true;
            xEventGroupWaitBits(s_eg, BITS_ALL, pdTRUE, pdTRUE, portMAX_DELAY);
        }

        result_t r = {0};
        r.block_id = s_job.msg.block_id;
        r.energy   = s_job.energy;
        r.event    = s_job.event;
        r.freq_hz  = s_job.freq_hz;
        r.fir_us   = s_job.msg.fir_us;
        r.event_us = s_job.event_us;
        r.fft_us   = s_job.fft_us;

        int64_t t0 = esp_timer_get_time();
        r.note_valid = (r.energy >= NOTE_MIN_ENERGY) && (r.freq_hz > 0.0f);
        if (r.note_valid) note_identify(r.freq_hz, &r.note);
        int64_t t1 = esp_timer_get_time();
        r.note_us = (uint32_t)(t1 - t0);
        r.proc_us = (uint32_t)(t1 - s_job.msg.t_ready_us);

        bool miss = timeout || (r.proc_us > (uint32_t)BLOCK_PERIOD_US);

        xSemaphoreGive(s_free_sem);                         /* devolve o buffer a aquisicao */

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_stats.blocks++;
        if (miss)      s_stats.deadline_miss++;
        if (timeout)   s_stats.wait_timeouts++;
        if (r.event)   s_stats.events++;
        s_stats.max_fir_us   = max_u32(s_stats.max_fir_us,   r.fir_us);
        s_stats.max_event_us = max_u32(s_stats.max_event_us, r.event_us);
        s_stats.max_fft_us   = max_u32(s_stats.max_fft_us,   r.fft_us);
        s_stats.max_note_us  = max_u32(s_stats.max_note_us,  r.note_us);
        s_stats.max_proc_us  = max_u32(s_stats.max_proc_us,  r.proc_us);
        s_stats.sum_proc_us += r.proc_us;
        xSemaphoreGive(s_mutex);

        xQueueOverwrite(s_latest_q, &r);                    /* mailbox: sempre o ultimo */
        if (xQueueSend(s_result_q, &r, 0) != pdTRUE) {
            xSemaphoreTake(s_mutex, portMAX_DELAY);
            s_stats.result_drops++;
            xSemaphoreGive(s_mutex);
        }
    }
}

/* ======================================================================
 * task_monitor: periodica (vTaskDelayUntil) no periodo do bloco: amostra a
 * ocupacao da fila/buffers e mede o jitter do proprio periodo.
 * ====================================================================== */
static void task_monitor(void *arg)
{
    barrier(SYNC_MONITOR);
    TickType_t last = xTaskGetTickCount();
    int64_t prev = esp_timer_get_time();

    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(BLOCK_PERIOD_MS));

        int64_t now = esp_timer_get_time();
        int64_t jit = llabs(now - prev - BLOCK_PERIOD_US);
        prev = now;

        uint32_t depth = (uint32_t)uxQueueMessagesWaiting(s_ready_q);
        uint32_t freeb = (uint32_t)uxSemaphoreGetCount(s_free_sem);

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_stats.mon_samples++;
        s_stats.max_ready_depth  = max_u32(s_stats.max_ready_depth, depth);
        if (freeb < s_stats.min_free_buffers) s_stats.min_free_buffers = freeb;
        s_stats.max_jitter_us    = max_u32(s_stats.max_jitter_us, (uint32_t)jit);
        xSemaphoreGive(s_mutex);
    }
}

/* ======================================================================
 * task_display: espera um QUEUE SET (resultados OU pedido de estatisticas)
 * ====================================================================== */
static void print_result(const result_t *r)
{
    double t = (double)(r->block_id + 1) * BLOCK_PERIOD_MS / 1000.0;
    print_lock();
    printf("\nt = %.3f s\n", t);
    printf("Energia = %.4f\n", r->energy);
    printf("Evento = %s\n", r->event ? "SIM" : "nao");
    if (r->note_valid) {
        printf("Frequencia dominante = %.1f Hz\n", r->freq_hz);
        printf("Nota = %s\n", r->note.name);
        printf("Erro = %+.1f cents\n", r->note.cents);
        printf("Status = %s\n", note_status_str(r->note.status));
    } else {
        printf("Frequencia dominante = --\nNota = --\nErro = --\nStatus = silencio\n");
    }
    printf("Tempo de processamento = %.2f ms\n", r->proc_us / 1000.0);
    print_unlock();
}

static void print_last(const result_t *r)
{
    print_lock();                               /* aninhado: o chamador (print_stats) ja travou */
    printf("Ultimo resultado: %.1f Hz  %s  (%+.1f cents)\n", r->freq_hz, r->note.name, r->note.cents);
    print_unlock();
}

static void print_stats(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    stats_t s = s_stats;
    xSemaphoreGive(s_mutex);

    uint32_t overruns = __atomic_load_n(&s_overruns, __ATOMIC_RELAXED);
    uint32_t lost     = __atomic_load_n(&s_audio_lost, __ATOMIC_RELAXED);
    bool lost_now     = (xEventGroupGetBits(s_sys_eg) & BIT_AUDIO_LOST) != 0;
    double avg = s.blocks ? (double)s.sum_proc_us / s.blocks / 1000.0 : 0.0;

    result_t last;
    bool have_last = (xQueuePeek(s_latest_q, &last, 0) == pdTRUE);

    print_lock();
    printf("\n===== ESTATISTICAS (tempos maximos medidos) =====\n");
    printf("Blocos=%lu  Eventos=%lu  Overruns=%lu  Perdas de prazo=%lu  Timeouts=%lu  Resultados descartados=%lu\n",
           (unsigned long)s.blocks, (unsigned long)s.events, (unsigned long)overruns,
           (unsigned long)s.deadline_miss, (unsigned long)s.wait_timeouts,
           (unsigned long)s.result_drops);
    printf("FIR/bloco=%lu us  Evento=%lu us  FFT=%lu us  Nota=%lu us\n",
           (unsigned long)s.max_fir_us, (unsigned long)s.max_event_us,
           (unsigned long)s.max_fft_us, (unsigned long)s.max_note_us);
    printf("Latencia bloco->resultado: media=%.2f ms  max=%.2f ms  (prazo %lld ms)\n",
           avg, s.max_proc_us / 1000.0, (long long)BLOCK_PERIOD_MS);
    printf("Monitor (%lu amostras): fila pronta max=%lu  buffers livres min=%lu  jitter max=%lu us\n",
           (unsigned long)s.mon_samples, (unsigned long)s.max_ready_depth,
           (unsigned long)(s.min_free_buffers == 0xFFFFFFFFu ? 0 : s.min_free_buffers),
           (unsigned long)s.max_jitter_us);
    printf("Audio: chunks perdidos na ISR=%lu  watchdog disparou=%lu vez(es)  %s\n",
           (unsigned long)audio_dropped_chunks(), (unsigned long)lost,
           lost_now ? "[SEM AUDIO AGORA]" : "[audio ok]");
    if (have_last && last.note_valid) print_last(&last);   /* trava o mesmo mutex de novo (recursivo) */
    printf("Stack livre (words): acq=%u fft=%u event=%u note=%u display=%u monitor=%u\n",
           (unsigned)uxTaskGetStackHighWaterMark(h_acq),
           (unsigned)uxTaskGetStackHighWaterMark(h_fft),
           (unsigned)uxTaskGetStackHighWaterMark(h_event),
           (unsigned)uxTaskGetStackHighWaterMark(h_note),
           (unsigned)uxTaskGetStackHighWaterMark(h_display),
           (unsigned)uxTaskGetStackHighWaterMark(h_monitor));
    printf("=================================================\n");
    print_unlock();
}

static void task_display(void *arg)
{
    barrier(SYNC_DISPLAY);
    for (;;) {
        QueueSetMemberHandle_t m = xQueueSelectFromSet(s_qset, portMAX_DELAY);
        if (m == (QueueSetMemberHandle_t)s_result_q) {
            result_t r;
            if (xQueueReceive(s_result_q, &r, 0) == pdTRUE &&
                (r.event || (r.block_id % PRINT_EVERY_N_BLOCKS) == 0))
                print_result(&r);
        } else if (m == (QueueSetMemberHandle_t)s_stats_sem) {
            xSemaphoreTake(s_stats_sem, 0);
            print_stats();
        }
    }
}

/* ======================================================================
 * Inicializacao
 * ====================================================================== */
esp_err_t app_start(void)
{
    if (configTICK_RATE_HZ != 1000)
        ESP_LOGW(TAG, "tick do FreeRTOS = %d Hz (esperado 1000): timeouts de 64 ms ficam imprecisos. "
                      "Apague o sdkconfig e rode 'idf.py fullclean' para aplicar o sdkconfig.defaults",
                 (int)configTICK_RATE_HZ);

    esp_err_t err = audio_init();
    if (err != ESP_OK) { ESP_LOGE(TAG, "audio_init falhou: %s", esp_err_to_name(err)); return err; }

    s_ready_q  = xQueueCreate(NUM_BUFFERS, sizeof(block_msg_t));
    s_result_q = xQueueCreate(RESULT_QUEUE_LEN, sizeof(result_t));
    s_latest_q = xQueueCreate(1, sizeof(result_t));
    /* Contador: 1 token = o buffer "de fora" esta livre. Inicia em 1 porque a
     * aquisicao comeca escrevendo em um buffer e o outro esta livre. */
    s_free_sem    = xSemaphoreCreateCounting(NUM_BUFFERS, NUM_BUFFERS - 1);
    s_stats_sem   = xSemaphoreCreateBinary();
    s_mutex       = xSemaphoreCreateMutex();
    s_print_mutex = xSemaphoreCreateRecursiveMutex();
    s_eg          = xEventGroupCreate();
    s_sys_eg      = xEventGroupCreate();

    /* Queue set: criado e preenchido ANTES de qualquer item entrar nos membros */
    s_qset = xQueueCreateSet(RESULT_QUEUE_LEN + 1);
    if (s_qset && s_result_q && s_stats_sem) {
        xQueueAddToSet(s_result_q, s_qset);
        xQueueAddToSet(s_stats_sem, s_qset);
    }

    s_stats_timer  = xTimerCreate("stats",  pdMS_TO_TICKS(STATS_PERIOD_MS),     pdTRUE,  NULL, stats_cb);
    s_refrac_timer = xTimerCreate("refrac", pdMS_TO_TICKS(EVENT_REFRACTORY_MS), pdFALSE, NULL, refrac_cb);
    s_wd_timer     = xTimerCreate("wd",     pdMS_TO_TICKS(WATCHDOG_MS),         pdFALSE, NULL, wd_cb);

    if (!s_ready_q || !s_result_q || !s_latest_q || !s_free_sem || !s_stats_sem || !s_mutex ||
        !s_print_mutex || !s_eg || !s_sys_eg || !s_qset ||
        !s_stats_timer || !s_refrac_timer || !s_wd_timer) {
        ESP_LOGE(TAG, "falha ao criar recursos do FreeRTOS");
        return ESP_ERR_NO_MEM;
    }

    /* Todas as tarefas se encontram na barreira (xEventGroupSync) antes de o
     * I2S ser habilitado. */
    xTaskCreatePinnedToCore(task_display,  "display",  STACK_DISPLAY,  NULL, PRIO_DISPLAY,  &h_display,  CORE_DISPLAY);
    xTaskCreatePinnedToCore(task_monitor,  "monitor",  STACK_MONITOR,  NULL, PRIO_MONITOR,  &h_monitor,  CORE_MONITOR);
    xTaskCreatePinnedToCore(task_note,     "note",     STACK_NOTE,     NULL, PRIO_NOTE,     &h_note,     CORE_NOTE);
    xTaskCreatePinnedToCore(task_fft,      "fft",      STACK_FFT,      NULL, PRIO_FFT,      &h_fft,      CORE_FFT);
    xTaskCreatePinnedToCore(task_event,    "event",    STACK_EVENT,    NULL, PRIO_EVENT,    &h_event,    CORE_EVENT);
    xTaskCreatePinnedToCore(task_dispatch, "dispatch", STACK_DISPATCH, NULL, PRIO_DISPATCH, &h_dispatch, CORE_DISPATCH);
    xTaskCreatePinnedToCore(task_acq,      "acq",      STACK_ACQ,      NULL, PRIO_ACQ,      &h_acq,      CORE_ACQ);

    xTimerStart(s_stats_timer, 0);
    return ESP_OK;
}
