#include "fir.h"
#include "coeficientes.h"   

static float fir_hist[2 * FIR_TAPS];
static int   fir_idx = 0;

float fir_process(float x)
{
    fir_idx = (fir_idx == 0) ? FIR_TAPS - 1 : fir_idx - 1; //posição da amostra
    fir_hist[fir_idx] = x;
    fir_hist[fir_idx + FIR_TAPS] = x;        //matem duas copias da sequência de histórico 
    const float *h = &fir_hist[fir_idx]; //amostra mais recente
    float y = 0.0f;
    for (int k = 0; k < FIR_TAPS; k++) y += FIR_B[k] * h[k]; //equação da fir 
    return y;
}

int fir_num_taps(void)
{
    return FIR_TAPS;
}
