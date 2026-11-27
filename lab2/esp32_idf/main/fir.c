#include "fir.h"
#include "coeficientes.h"

static float fir_hist[2 * FIR_TAPS];
static int   fir_idx = 0;

float fir_process(float x)
{
    fir_idx = (fir_idx == 0) ? FIR_TAPS - 1 : fir_idx - 1;
    fir_hist[fir_idx] = x;
    fir_hist[fir_idx + FIR_TAPS] = x;
    const float *h = &fir_hist[fir_idx];
    float y = 0.0f;
    for (int k = 0; k < FIR_TAPS; k++) y += FIR_B[k] * h[k];
    return y;
}

int fir_num_taps(void) { return FIR_TAPS; }