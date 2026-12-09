#pragma once

/* Prepara tabelas de seno/cosseno (chamar uma vez antes de usar) */
void fft_init(void);

/*
 * FFT de FFT_SIZE pontos sobre o bloco ja filtrado.
 * Procura o maior pico entre FFT_F_MIN_HZ e FFT_F_MAX_HZ (ignora DC).
 * Retorna a frequencia dominante em Hz.
 * Nao reentrante: usa buffers estaticos (so a tarefa de FFT deve chamar).
 */
float fft_dominant_freq(const float *block);
