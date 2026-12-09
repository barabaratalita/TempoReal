#include "note.h"
#include <math.h>
#include <stdio.h>

static const char *NAMES[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};

void note_identify(float f, note_info_t *out)
{
    int m = (int)lroundf(69.0f + 12.0f * log2f(f / 440.0f));
    out->midi     = m;                                     //frequencia recebida
    out->f_ref_hz = 440.0f * powf(2.0f, (m - 69) / 12.0f); // frequencia de referenciaa
    out->cents    = 1200.0f * log2f(f / out->f_ref_hz); //distancia entre f_ref e f_receb

    int idx = ((m % 12) + 12) % 12; 
    int oct = m / 12 - 1;
    snprintf(out->name, sizeof(out->name), "%s%d", NAMES[idx], oct);

    if (out->cents <= -10.0f)      out->status = NOTE_ABAIXO;
    else if (out->cents >= 10.0f)  out->status = NOTE_ACIMA;
    else                           out->status = NOTE_AFINADO;
}

const char *note_status_str(note_status_t s)
{
    switch (s) {
    case NOTE_ABAIXO: return "abaixo";
    case NOTE_ACIMA:  return "acima";
    default:          return "afinado";
    }
}
