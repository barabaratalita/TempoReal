#pragma once
/* Filtro FIR passa-baixas (4 kHz), amostra a amostra. Estado preservado entre blocos. */
float fir_process(float x);
int   fir_num_taps(void);
