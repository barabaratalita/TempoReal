#include "fft.h"
#include "app_config.h"
#include <math.h>

static float fft_re[N], fft_im[N];
static float tw_cos[N / 2], tw_sin[N / 2];
#if USE_HANN
static float janela[N];
#endif
static int log2n;
static int estagio;

void fft_init(void)
{
    for (int i = 0; i < N / 2; i++) {
        tw_cos[i] = cosf(2.0f * (float)M_PI * i / N);
        tw_sin[i] = -sinf(2.0f * (float)M_PI * i / N);
    }
#if USE_HANN
    for (int i = 0; i < N; i++) janela[i] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * i / (N - 1));
#endif
    log2n = 0;
    while ((1 << log2n) < N) log2n++;
}

void fft_iniciar_bloco(const float *y)
{
    for (int i = 0; i < N; i++) {
#if USE_HANN
        fft_re[i] = y[i] * janela[i];
#else
        fft_re[i] = y[i];
#endif
        fft_im[i] = 0;
    }
    for (int i = 1, j = 0; i < N; i++) {        /* bit-reversal */
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = fft_re[i]; fft_re[i] = fft_re[j]; fft_re[j] = t;
            t = fft_im[i]; fft_im[i] = fft_im[j]; fft_im[j] = t;
        }
    }
    estagio = 0;
}

bool fft_estagios(int n)
{
    while (n-- > 0 && estagio < log2n) {
        int len = 2 << estagio, meio = len >> 1, passo = N / len;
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
        estagio++;
    }
    return estagio >= log2n;
}

#if USE_INTERP
static float mag_bin(int k)
{
    return sqrtf(fft_re[k] * fft_re[k] + fft_im[k] * fft_im[k]) + 1e-20f;
}
#endif

float fft_resultado_freq(void)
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
    fft_iniciar_bloco(y);
    fft_estagios(64);
    return fft_resultado_freq();
}
