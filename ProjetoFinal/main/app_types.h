#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "note.h"

/* Mensagem enviada da aquisicao para o despachante (fila s_ready_q) */
typedef struct {
    uint8_t  buf_idx;      /* qual buffer ping-pong esta pronto (0 ou 1)    */
    uint32_t block_id;     /* numero sequencial do bloco                    */
    int64_t  t_ready_us;   /* instante em que o bloco ficou completo        */
    uint32_t fir_us;       /* tempo gasto no FIR para filtrar este bloco    */
} block_msg_t;

/* Resultado final de um bloco (fila s_result_q -> tarefa de exibicao) */
typedef struct {
    uint32_t    block_id;
    float       energy;
    bool        event;
    float       freq_hz;
    bool        note_valid;
    note_info_t note;
    uint32_t    fir_us, event_us, fft_us, note_us;
    uint32_t    proc_us;   /* do bloco pronto ate o fim da identificacao   */
} result_t;
