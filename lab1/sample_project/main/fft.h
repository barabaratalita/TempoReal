/* fft.h - FFT 1024 pontos dividida em etapas para distribuir pelos quadros do executivo ciclico */
#pragma once
#include <stdbool.h>

void  fft_init(void);
void  fft_iniciar_bloco(const float *y);   /* copia + janela + bit-reversal */
bool  fft_estagios(int n);                 /* executa ate n estagios; true = FFT completa */
float fft_resultado_freq(void);            /* maior pico em F_MIN..F_MAX, sem DC (+ interpolacao) */
float fft_freq_dominante(const float *y);  /* tudo de uma vez (testes) */
