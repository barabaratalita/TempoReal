#pragma once
/* FFT de N pontos, dividida em passos para criar pontos de preempcao no escalonador RM.
 * Uso fatiado:  fft_iniciar(y); while(!fft_passo()) {...devolve controle...}; f = fft_resultado();
 * Passos: 1 (bit-reversal) + log2(N) estagios = 11 passos. */
void  fft_init(void);                        /* tabelas (twiddles e janela) */
void  fft_iniciar(const float *y);           /* copia bloco, aplica janela */
int   fft_passo(void);                       /* executa 1 passo; retorna 1 quando terminou */
float fft_resultado(void);                   /* pico em 80..1200 Hz (sem DC) */
float fft_freq_dominante(const float *y);    /* versao completa (uso em teste) */
