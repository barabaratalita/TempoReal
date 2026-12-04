#ifndef COMUM_H
#define COMUM_H

#include <stdbool.h>

bool lab_reservar(const char *nome);
void adc_comum_iniciar(void);
bool adc_comum_ler(int *bruto);
bool adc_comum_para_mv(int bruto, int *mv);

#endif 
