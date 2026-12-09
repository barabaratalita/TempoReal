#include "fir.h"
#include <string.h>

/* Projeto: scipy.signal.firwin(31, 4000, fs=16000, window="hamming") */
const float FIR_COEFFS[FIR_NUM_TAPS] = {
    -0.0017003969f,
    0.0000000000f,
    0.0029373316f,
    0.0000000000f,
    -0.0067300914f,
    0.0000000000f,
    0.0140938879f,
    0.0000000000f,
    -0.0267850358f,
    0.0000000000f,
    0.0490989606f,
    0.0000000000f,
    -0.0969383328f,
    0.0000000000f,
    0.3156195633f,
    0.5008082269f,
    0.3156195633f,
    0.0000000000f,
    -0.0969383328f,
    0.0000000000f,
    0.0490989606f,
    0.0000000000f,
    -0.0267850358f,
    0.0000000000f,
    0.0140938879f,
    0.0000000000f,
    -0.0067300914f,
    0.0000000000f,
    0.0029373316f,
    0.0000000000f,
    -0.0017003969f,
};

void fir_init(fir_t *f)
{
    memset(f, 0, sizeof(*f));
}

float fir_process(fir_t *f, float x)
{
    /* buffer circular: a amostra mais nova entra uma posicao "antes" */
    f->pos = (f->pos == 0) ? (FIR_NUM_TAPS - 1) : (f->pos - 1);
    f->hist[f->pos] = x;

    float acc = 0.0f;
    int idx = f->pos;
    for (int k = 0; k < FIR_NUM_TAPS; k++) {
        acc += FIR_COEFFS[k] * f->hist[idx];
        if (++idx == FIR_NUM_TAPS) idx = 0;
    }
    return acc;
}
