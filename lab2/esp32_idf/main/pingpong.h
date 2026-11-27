#pragma once
#include <stdint.h>

/* Buffer ping-pong de 2 x N amostras JA FILTRADAS. */
enum { PP_EVENTO = 0, PP_FFT = 1, PP_NUM_CONSUMIDORES };

void         pp_iniciar(void);
void         pp_escrever(float y);                 /* chamado por tau1, amostra a amostra */
const float *pp_obter(uint32_t *seq);              /* ultimo bloco pronto (NULL se nenhum) */
void         pp_consumir(int consumidor, uint32_t seq); /* "terminei de ler o bloco seq" */
uint32_t     pp_blocos(void);                      /* blocos completados */
uint32_t     pp_overruns(void);                    /* trocas em que o bloco anterior ainda nao fora consumido */
