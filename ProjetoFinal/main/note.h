#pragma once
#include <stdbool.h>

typedef enum { NOTE_AFINADO, NOTE_ABAIXO, NOTE_ACIMA } note_status_t;

typedef struct {
    int           midi;
    char          name[16];   
    float         f_ref_hz;
    float         cents;
    note_status_t status;
} note_info_t;

void        note_identify(float freq_hz, note_info_t *out);
const char *note_status_str(note_status_t s);
