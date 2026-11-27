/* atividades.h - atividades chamadas pela tabela do executivo ciclico */
#pragma once
#include <stdint.h>

void a_verificar_buffer(void);   /* pega o bloco pronto (ping-pong) */
void a_energia_evento(void);
void a_fft_inicio(void);         /* copia+janela+bit-reversal e libera o buffer */
void a_fft_estagios_1(void);     /* estagios 0..3 */
void a_fft_estagios_2(void);     /* estagios 4..6 */
void a_fft_estagios_3(void);     /* estagios 7..9 */
void a_fft_pico(void);           /* frequencia dominante */
void a_nota(void);
void a_saida(void);              /* imprime UMA linha por chamada (+ relatorio de tempos) */
void atividades_set_tempo_quadro(uint32_t us);
