/* app_config.h - parametros do projeto */
#pragma once

/* Aquisicao / blocos */
#define FS            16000          /* taxa de amostragem (Hz) */
#define N             1024           /* amostras por bloco = pontos da FFT */
#define RES_HZ        ((float)FS / N)/* resolucao da FFT = 15,625 Hz */
#define CHUNK         64             /* amostras por descritor DMA (4 ms) */
#define GANHO_MIC     8.0f           /* ganho digital do INMP441 */

/* FFT */
#define F_MIN_HZ      80.0f
#define F_MAX_HZ      1200.0f
#define USE_HANN      1              /* janela de Hann antes da FFT */
#define USE_INTERP    1              /* interpolacao parabolica do pico (melhora cents) */

/* Deteccao de evento (calibrar com o seu microfone) */
#define E_ON          0.0020f        /* limiar de disparo (energia media) */
#define E_OFF         0.0008f        /* histerese: so rearma abaixo disso */
#define REFRATARIO    3              /* blocos de bloqueio apos um evento (3 x 64 ms) */

/* Pinos do microfone I2S INMP441 (L/R em GND = canal esquerdo) */
#define PIN_BCLK      14
#define PIN_WS        15
#define PIN_SD        32
