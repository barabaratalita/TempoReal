#include "nota.h"
#include <stdio.h>      
#include <string.h>
#include <math.h>

static const char *NOTAS[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};

nota_t nota_da_frequencia(float f)
{
    nota_t r;
    r.midi = -1;
    r.f_ref = 0.0f;
    r.cents = 0.0f;
    strcpy(r.nome, "----");
    r.status = "----";
    if (f <= 0.0f) return r;

    int m = (int)roundf(69.0f + 12.0f * log2f(f / 440.0f));
    if (m < 0) m = 0;
    if (m > 127) m = 127;

    float f_ref = 440.0f * powf(2.0f, (m - 69) / 12.0f);
    float cents = 1200.0f * log2f(f / f_ref);

    int oitava = m / 12 - 1;
    snprintf(r.nome, sizeof(r.nome), "%s%d", NOTAS[m % 12], oitava);
    r.midi  = m;
    r.f_ref = f_ref;
    r.cents = cents;

    if (fabsf(cents) <= 10.0f)      r.status = "afinado";
    else if (cents < -10.0f)        r.status = "abaixo";
    else                            r.status = "acima";
    return r;
}