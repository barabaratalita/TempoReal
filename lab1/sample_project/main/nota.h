/* nota.h - frequencia -> nota musical (A4 = 440 Hz) */
#pragma once

typedef struct {
    char        nome[16];     /* ex.: "A4", "C#5" */
    float       cents;       /* erro em cents */
    const char *status;      /* "afinado" | "abaixo" | "acima" */
} nota_t;

void nota_identificar(float f, nota_t *out);
