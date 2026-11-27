/* pingpong.h - buffer duplo de amostras JA FILTRADAS */
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t blocos_completos;
    uint32_t sobrescritas;      /* buffer destino ainda em uso pelo processamento */
    uint32_t blocos_perdidos;   /* bloco pronto que ninguem consumiu antes do proximo */
} pingpong_stats_t;

void pingpong_init(void);
bool pingpong_escrever(float y);                        /* true = bloco completo (troca ping-pong feita) */
const float *pingpong_obter_pronto(uint32_t *num_bloco);/* NULL = nao ha bloco novo */
void pingpong_liberar(void);                            /* fim da leitura do bloco */
pingpong_stats_t pingpong_stats(void);
