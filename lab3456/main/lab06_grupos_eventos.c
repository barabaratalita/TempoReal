#include <stdint.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "esp_attr.h"
#include "esp_log.h"

#include "comum.h"
#include "pinos.h"
#include "lab06_grupos_eventos.h"

static const char *TAG = "LAB06";

#define LED_GPIO            LED1_GPIO

/* Limiar da media (valor bruto, 0..4095): acima dele o LED acende */
#define LIMIAR_ADC          800

#define PERIODO_TAREFA1_S   3     /* Tarefa 1 liberada a cada 3 s  */
#define PERIODO_TAREFA2_S   15    /* Tarefa 2 liberada a cada 15 s */

#define EVT_TAREFA1         (1U << 0)
#define EVT_TAREFA2         (1U << 1)

#define TAMANHO_FILA        10

/* Ambas no mesmo nucleo e Tarefa 1 com prioridade maior: nos multiplos
 * de 15 s a amostra e enviada ANTES de a Tarefa 2 calcular a media. */
#define TAREFAS_NUCLEO      0
#define TAREFA1_PRIORIDADE  6
#define TAREFA2_PRIORIDADE  5
#define TAREFA1_STACK_SIZE  3072
#define TAREFA2_STACK_SIZE  4096

static EventGroupHandle_t grupo_eventos = NULL;
static QueueHandle_t      fila_amostras = NULL;
static gptimer_handle_t   timer_1s      = NULL;
static volatile uint32_t  segundos      = 0;

/* ISR do timer (a cada 1 s): libera as tarefas ativando bits do grupo.
 * Nos multiplos de 15 s os dois bits sao ativados juntos. */
static bool IRAM_ATTR isr_timer_1s(gptimer_handle_t timer,
                                   const gptimer_alarm_event_data_t *edata,
                                   void *user_ctx)
{
    (void)timer; (void)edata; (void)user_ctx;

    BaseType_t acordou_tarefa_maior = pdFALSE;
    EventBits_t bits = 0;

    segundos++;

    if ((segundos % PERIODO_TAREFA1_S) == 0) {
        bits |= EVT_TAREFA1;
    }
    if ((segundos % PERIODO_TAREFA2_S) == 0) {
        bits |= EVT_TAREFA2;
    }

    if (bits != 0) {
        xEventGroupSetBitsFromISR(grupo_eventos, bits, &acordou_tarefa_maior);
    }

    return (acordou_tarefa_maior == pdTRUE);
}

/* Tarefa 1: a cada 3 s le o ADC e envia pela fila */
static void tarefa1_adc(void *pv)
{
    (void)pv;

    for (;;) {
        xEventGroupWaitBits(grupo_eventos, EVT_TAREFA1, pdTRUE, pdFALSE, portMAX_DELAY);

        int amostra = 0;
        if (!adc_comum_ler(&amostra)) {
            continue;
        }

        printf("[t=%2lus] Tarefa 1: ADC = %4d -> enviando pela fila\n",
               (unsigned long)segundos, amostra);

        if (xQueueSend(fila_amostras, &amostra, 0) != pdTRUE) {
            ESP_LOGW(TAG, "Fila cheia: amostra descartada");
        }
    }
}

/* Tarefa 2: a cada 15 s calcula a media e liga/apaga o LED */
static void tarefa2_media(void *pv)
{
    (void)pv;

    for (;;) {
        xEventGroupWaitBits(grupo_eventos, EVT_TAREFA2, pdTRUE, pdFALSE, portMAX_DELAY);

        int64_t soma = 0;
        int quantidade = 0;
        int amostra;

        while (xQueueReceive(fila_amostras, &amostra, 0) == pdTRUE) {
            soma += amostra;
            quantidade++;
        }

        if (quantidade == 0) {
            printf("[t=%2lus] Tarefa 2: nenhuma amostra na fila\n", (unsigned long)segundos);
            continue;
        }

        float media = (float)soma / quantidade;
        bool acima = (media > LIMIAR_ADC);
        gpio_set_level(LED_GPIO, acima ? 1 : 0);

        int mv = 0;
        if (adc_comum_para_mv((int)(media + 0.5f), &mv)) {
            printf("[t=%2lus] Tarefa 2: media de %d amostras = %7.2f (%4d mV) | limiar = %d | LED %s\n",
                   (unsigned long)segundos, quantidade, media, mv, LIMIAR_ADC,
                   acima ? "LIGADO" : "APAGADO");
        } else {
            printf("[t=%2lus] Tarefa 2: media de %d amostras = %7.2f | limiar = %d | LED %s\n",
                   (unsigned long)segundos, quantidade, media, LIMIAR_ADC,
                   acima ? "LIGADO" : "APAGADO");
        }
    }
}

static void timer_iniciar(void)
{
    gptimer_config_t cfg = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000,           /* 1 MHz -> 1 contagem = 1 us */
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&cfg, &timer_1s));

    gptimer_event_callbacks_t cbs = { .on_alarm = isr_timer_1s };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer_1s, &cbs, NULL));
    ESP_ERROR_CHECK(gptimer_enable(timer_1s));

    gptimer_alarm_config_t alarme = {
        .alarm_count = 1000000,             /* 1 s */
        .reload_count = 0,
        .flags.auto_reload_on_alarm = true,
    };
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer_1s, &alarme));
    ESP_ERROR_CHECK(gptimer_start(timer_1s));
}

void lab06_iniciar(void)
{
    if (!lab_reservar("Lab 06 - Grupos de eventos")) return;

    /* LED */
    gpio_config_t cfg_led = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_led));
    gpio_set_level(LED_GPIO, 0);

    adc_comum_iniciar();

    grupo_eventos = xEventGroupCreate();
    fila_amostras = xQueueCreate(TAMANHO_FILA, sizeof(int));
    if (grupo_eventos == NULL || fila_amostras == NULL) {
        ESP_LOGE(TAG, "Falha ao criar o grupo de eventos ou a fila");
        return;
    }

    xTaskCreatePinnedToCore(tarefa2_media, "Tarefa2_Media", TAREFA2_STACK_SIZE, NULL,
                            TAREFA2_PRIORIDADE, NULL, TAREFAS_NUCLEO);
    xTaskCreatePinnedToCore(tarefa1_adc, "Tarefa1_ADC", TAREFA1_STACK_SIZE, NULL,
                            TAREFA1_PRIORIDADE, NULL, TAREFAS_NUCLEO);

    timer_iniciar();   

    ESP_LOGI(TAG, "Timer iniciado: interrupcao a cada 1 s");
}
