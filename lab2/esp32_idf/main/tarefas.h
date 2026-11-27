#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "nota.h"

/* Resultado compartilhado entre tarefas (escalonador cooperativo => escrita nunca e
 * interrompida no meio de um trecho. */
typedef struct {
    uint32_t seq_evento, seq_fft;
    float    energia;
    uint32_t n_eventos;
    bool     evento_pendente;   /* houve evento desde a ultima saida */
    float    freq;              /* 0 => sem sinal */
    nota_t   nota;
    uint32_t blocos_pulados;    /* blocos que uma tarefa nao conseguiu processar */
} resultado_t;

extern resultado_t g_res;
extern int ID_AQ, ID_EVENTO, ID_FFT, ID_SAIDA;

void  tarefas_registrar(void);                         /* registra tau1..tau4 no escalonador RM */
float tarefas_fir_us_por_amostra(void);                /* tempo medio do FIR */
void  tarefas_linha_extra(char *buf, size_t n);        /* FIR + ping-pong, para a tabela */
