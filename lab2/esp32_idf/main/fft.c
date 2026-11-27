#include "fft.h"
#include "app_config.h"
#include <math.h>

#define LOG2N 10
_Static_assert((1 << LOG2N) == N, "LOG2N inconsistente com N");

static float fft_re[N], fft_im[N];
static float tw_cos[N / 2], tw_sin[N / 2];
#if USE_HANN
static float janela[N];
#endif
static int etapa = 0;   /* 0 = bit-reversal; 1..LOG2N = estagios */

void fft_init(void)
{
    for (int i = 0; i < N / 2; i++) {
        tw_cos[i] = cosf(2.0f * (float)M_PI * i / N);
        tw_sin[i] = -sinf(2.0f * (float)M_PI * i / N);
    }
#if USE_HANN
    for (int i = 0; i < N; i++) janela[i] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * i / (N - 1));
#endif
}

void fft_iniciar(const float *y)
{
    for (int i = 0; i < N; i++) {
#if USE_HANN
        fft_re[i] = y[i] * janela[i];
#else
        fft_re[i] = y[i];
#endif
        fft_im[i] = 0;
    }
    etapa = 0;
}

static void bit_reversal(void)
{
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = fft_re[i]; fft_re[i] = fft_re[j]; fft_re[j] = t;
            t = fft_im[i]; fft_im[i] = fft_im[j]; fft_im[j] = t;
        }
    }
}

static void estagio(int len)
{
    int meio = len >> 1, passo = N / len;
    for (int i = 0; i < N; i += len) {
        for (int k = 0; k < meio; k++) {
            float wr = tw_cos[k * passo], wi = tw_sin[k * passo];
            int a = i + k, b = a + meio;
            float tr = fft_re[b] * wr - fft_im[b] * wi;
            float ti = fft_re[b] * wi + fft_im[b] * wr;
            fft_re[b] = fft_re[a] - tr; fft_im[b] = fft_im[a] - ti;
            fft_re[a] += tr;            fft_im[a] += ti;
        }
    }
}

int fft_passo(void)
{
    if (etapa == 0) { bit_reversal(); etapa = 1; return 0; }
    estagio(1 << etapa);          /* etapa 1 -> len 2 ... etapa 10 -> len 1024 */
    etapa++;
    return etapa > LOG2N;
}

#if USE_INTERP
static float mag_bin(int k)
{
    return sqrtf(fft_re[k] * fft_re[k] + fft_im[k] * fft_im[k]) + 1e-20f;
}
#endif

float fft_resultado(void)
{
    int k_min = (int)ceilf(F_MIN_HZ / RES_HZ);
    int k_max = (int)floorf(F_MAX_HZ / RES_HZ);
    int kp = k_min;
    float mp = -1;
    for (int k = k_min; k <= k_max; k++) {
        float m = fft_re[k] * fft_re[k] + fft_im[k] * fft_im[k];
        if (m > mp) { mp = m; kp = k; }
    }
    float f = kp * RES_HZ;
#if USE_INTERP
    {
        float a = logf(mag_bin(kp - 1)), b = logf(mag_bin(kp)), c = logf(mag_bin(kp + 1));
        float den = a - 2 * b + c;
        if (den != 0) f = (kp + 0.5f * (a - c) / den) * RES_HZ;
    }
#endif
    return f;
}

float fft_freq_dominante(const float *y)
{
    fft_iniciar(y);
    while (!fft_passo()) { }
    return fft_resultado();
}
