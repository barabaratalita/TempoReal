#include "nota.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void nota_identificar(float f, nota_t *out)
{
    static const char *nomes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (f <= 0) { strcpy(out->nome, "-"); out->cents = 0; out->status = "-"; return; }
    int m = (int)roundf(69.0f + 12.0f * log2f(f / 440.0f));
    if (m < 0) m = 0;                 /* MIDI valido: 0..127 (oitava -1..9) */
    if (m > 127) m = 127;
    float f_ref = 440.0f * powf(2.0f, (m - 69) / 12.0f);
    out->cents = 1200.0f * log2f(f / f_ref);
    snprintf(out->nome, sizeof(out->nome), "%s%d", nomes[m % 12], m / 12 - 1);
    if (fabsf(out->cents) <= 10.0f) out->status = "afinado";
    else if (out->cents < -10.0f)   out->status = "abaixo";
    else                            out->status = "acima";
}
