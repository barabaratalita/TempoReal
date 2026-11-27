#pragma once

typedef struct {
    int   midi;       /* numero MIDI (0..127) ou -1 se invalido */
    float f_ref;      /* frequencia ideal da nota */
    float cents;      /* desvio em cents */
    char  nome[4];    /* ex: "A4" */
    const char *status; /* "afinado" | "abaixo" | "acima" | "----" */
} nota_t;

/* Converte frequencia dominante em nota musical. freq<=0 => invalido. */
nota_t nota_da_frequencia(float freq_hz);