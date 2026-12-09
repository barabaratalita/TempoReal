#pragma once
/*
 * config.h - Parametros do Trabalho Final de STR (FreeRTOS)
 * Mesmos parametros obrigatorios do Laboratorio 1.
 */

/* ---------- Parametros obrigatorios ---------- */
#define AUDIO_FS_HZ          16000
#define BLOCK_SIZE           1024                         /* amostras por bloco   */
#define BLOCK_PERIOD_US      ((int64_t)BLOCK_SIZE * 1000000LL / AUDIO_FS_HZ) /* 64000 us */
#define BLOCK_PERIOD_MS      (BLOCK_PERIOD_US / 1000)     /* 64 ms                */
#define NUM_BUFFERS          2                            /* ping-pong            */

/* ---------- FIR passa-baixas ---------- */
#define FIR_NUM_TAPS         31
#define FIR_CUTOFF_HZ        4000

/* ---------- FFT ---------- */
#define FFT_SIZE             BLOCK_SIZE
#define FFT_F_MIN_HZ         80.0f
#define FFT_F_MAX_HZ         1200.0f
#define FFT_USE_HANN         1   /* 1 = janela de Hann antes da FFT           */
#define FFT_USE_INTERP       1   /* 1 = interpolacao parabolica do pico       */

/* ---------- Deteccao de evento (ajuste conforme o microfone) ---------- */
#define EVENT_ENERGY_ON      0.0020f  /* limiar para disparar o evento        */
#define EVENT_ENERGY_OFF     0.0008f  /* histerese: so rearma abaixo disto    */
#define EVENT_REFRACTORY_MS  256      /* tempo refratario (timer one-shot)    */
#define NOTE_MIN_ENERGY      2.0e-5f  /* abaixo disto considera silencio      */

/* ---------- Entrada de audio ---------- */
#define AUDIO_REMOVE_DC      1        /* remove offset DC do INMP441          */
#define AUDIO_GAIN           1.0f
#define I2S_CHUNK_SAMPLES    128      /* DMA/leitura: 128 amostras = 8 ms     */
#define AUDIO_STREAM_CHUNKS  16       /* stream buffer ISR->acq: 16 chunks (128 ms) */
#define I2S_BCLK_GPIO        26       /* SCK do INMP441                       */
#define I2S_WS_GPIO          25       /* WS  do INMP441                       */
#define I2S_DIN_GPIO         33       /* SD  do INMP441 (L/R -> GND)          */

/* ---------- Tarefas FreeRTOS (prioridade maior = mais urgente) ---------- */
#define PRIO_ACQ             6
#define PRIO_DISPATCH        5
#define PRIO_EVENT           4
#define PRIO_FFT             4
#define PRIO_NOTE            3
#define PRIO_DISPLAY         2
#define PRIO_MONITOR         1

#define CORE_ACQ             1
#define CORE_EVENT           1
#define CORE_DISPATCH        0
#define CORE_FFT             0
#define CORE_NOTE            0
#define CORE_DISPLAY         0
#define CORE_MONITOR         0

#define STACK_ACQ            4096
#define STACK_DISPATCH       3072
#define STACK_EVENT          3072
#define STACK_FFT            4096
#define STACK_NOTE           3072
#define STACK_DISPLAY        5120
#define STACK_MONITOR        3072

/* ---------- Saida ---------- */
#define PRINT_EVERY_N_BLOCKS 4        /* relatorio a cada 256 ms (eventos sempre) */
#define STATS_PERIOD_MS      5000     /* timer de estatisticas                */
#define RESULT_QUEUE_LEN     8
#define WATCHDOG_MS          (3 * BLOCK_PERIOD_MS)   /* sem bloco por 192 ms = audio perdido */
