#include "dsp_fft.h"
#include "config.h"
#include <math.h>

#define N FFT_SIZE
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float s_re[N], s_im[N];
static float s_cos[N / 2 + 1], s_sin[N / 2 + 1];

void fft_init(void)
{
    for (int k = 0; k <= N / 2; k++) {
        s_cos[k] = cosf(2.0f * (float)M_PI * k / N);
        s_sin[k] = sinf(2.0f * (float)M_PI * k / N);
    }
}

/* FFT radix-2 iterativa, in-place */
static void fft_radix2(void)
{
    /* permutacao bit-reversal */
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = s_re[i]; s_re[i] = s_re[j]; s_re[j] = t;
            t = s_im[i]; s_im[i] = s_im[j]; s_im[j] = t;
        }
    }
    for (int len = 2; len <= N; len <<= 1) {
        int half = len >> 1, step = N / len;
        for (int i = 0; i < N; i += len) {
            for (int k = 0; k < half; k++) {
                float wr =  s_cos[k * step];
                float wi = -s_sin[k * step];
                int a = i + k, b = a + half;
                float tr = s_re[b] * wr - s_im[b] * wi;
                float ti = s_re[b] * wi + s_im[b] * wr;
                s_re[b] = s_re[a] - tr;  s_im[b] = s_im[a] - ti;
                s_re[a] += tr;           s_im[a] += ti;
            }
        }
    }
}

static inline float mag2(int k) { return s_re[k] * s_re[k] + s_im[k] * s_im[k]; }

float fft_dominant_freq(const float *block)
{
    for (int n = 0; n < N; n++) {
#if FFT_USE_HANN
        /* w[n] = 0.5 - 0.5 cos(2 pi n / N), usando a tabela de cosseno */
        float c = (n <= N / 2) ? s_cos[n] : s_cos[N - n];
        s_re[n] = block[n] * (0.5f - 0.5f * c);
#else
        s_re[n] = block[n];
#endif
        s_im[n] = 0.0f;
    }
    fft_radix2();

    const float res = (float)AUDIO_FS_HZ / N;           /* 15,625 Hz */
    int kmin = (int)ceilf(FFT_F_MIN_HZ / res);
    int kmax = (int)floorf(FFT_F_MAX_HZ / res);
    if (kmin < 1) kmin = 1;                              /* ignora DC */

    int   kpk = kmin;
    float best = 0.0f;
    for (int k = kmin; k <= kmax; k++) {
        float m = mag2(k);
        if (m > best) { best = m; kpk = k; }
    }
    if (best <= 0.0f) return 0.0f;

    float delta = 0.0f;
#if FFT_USE_INTERP
    /* interpolacao parabolica sobre o log da magnitude */
    float a = logf(mag2(kpk - 1) + 1e-20f);
    float b = logf(best + 1e-20f);
    float c = logf(mag2(kpk + 1) + 1e-20f);
    float den = a - 2.0f * b + c;
    if (fabsf(den) > 1e-12f) delta = 0.5f * (a - c) / den;
    if (delta > 0.5f) delta = 0.5f;
    if (delta < -0.5f) delta = -0.5f;
#endif
    return ((float)kpk + delta) * res;
}
