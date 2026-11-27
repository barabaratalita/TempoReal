/* aquisicao.h - aquisicao + FIR como atividade do executivo ciclico  */
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t fir_bloco_us;        /* FIR+escrita acumulado no ultimo bloco */
    uint32_t fir_max_us;          /* pior bloco */
    uint32_t fir_ns_amostra_max;  /* pior caso por amostra */
} aquisicao_stats_t;

void aquisicao_iniciar(void);     /* so configura o I2S (DMA) */
bool aquisicao_passo(void);       /* roda em todo quadro; true se fechou um bloco de 1024 amostras */
aquisicao_stats_t aquisicao_stats(void);
