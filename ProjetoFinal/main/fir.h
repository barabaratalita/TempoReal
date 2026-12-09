#pragma once
#include "config.h"

/* Estado interno do FIR: preservado entre blocos (nunca reiniciado na troca) */
typedef struct {
    float hist[FIR_NUM_TAPS];  /* hist[pos] = x[n], hist[pos+1] = x[n-1] ... */
    int   pos;
} fir_t;

extern const float FIR_COEFFS[FIR_NUM_TAPS];

void  fir_init(fir_t *f);
float fir_process(fir_t *f, float x);   /* y[n] = sum b[k] x[n-k] */
