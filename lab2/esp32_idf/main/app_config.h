#pragma once
/* Parametros do projeto. Incluido por todos os modulos. */
#include <stdint.h>
#include "esp_timer.h"

/* ---------------- Parametros obrigatorios ---------------- */
#define FS            16000
#define N             1024                      /* amostras por bloco (64 ms) */
#define FRAME_US      (1000000UL * N / FS)      /* 64000 us */
#define F_MIN_HZ      80.0f
#define F_MAX_HZ      1200.0f
#define RES_HZ        ((float)FS / N)           /* 15,625 Hz */

/* ---------------- Hardware (INMP441) ---------------- */
#define PIN_BCLK      14
#define PIN_WS        15
#define PIN_SD        32
#define GANHO_MIC     8.0f
#define CHUNK         128                       /* amostras por descritor DMA (8 ms) */
#define MAX_LEITURA   (4 * CHUNK)               /* maximo drenado do DMA por ativacao de tau1 */
#define CPU_MHZ       240                       /* para converter ciclos -> us (medicao do FIR) */
#define REMOVER_DC    1                         /* remove offset DC do INMP441 antes do FIR */
#define DC_ALPHA      0.001f

/* ---------------- Deteccao de evento ---------------- */
#define E_ON          0.004f
#define E_OFF         0.002f
#define REFRATARIO    3
#define E_SINAL       0.0003f
#define BLOCOS_AQUECIMENTO 8

/* ---------------- FFT / nota ---------------- */
#define USE_HANN      1
#define USE_INTERP    0

/* ---------------- Escalonamento por taxa monotonica (RM) ----------------
 * A prioridade NAO e configurada: e derivada do periodo (menor T = maior
 * prioridade). Empate (tau2 x tau3): vale a ordem de registro (tau2 primeiro).
 *   tau1  aquisicao + FIR      T =   8 ms
 *   tau2  energia + evento     T =  64 ms
 *   tau3  FFT + nota           T =  64 ms
 *   tau4  saida serial         T = 256 ms
 * Todo o sistema roda em UM nucleo (app_main, sem criar tarefas FreeRTOS). */
#define PERIODO_AQUISICAO_US  (1000000UL * CHUNK / FS)   /* 8000 us */
#define PERIODO_EVENTO_US     FRAME_US                    /* 64000 us */
#define PERIODO_FFT_US        FRAME_US                    /* 64000 us */
#define PERIODO_SAIDA_US      256000UL                    /* 256 ms */
#define SAIDAS_POR_TABELA     10

#define micros()      ((uint32_t)esp_timer_get_time())
