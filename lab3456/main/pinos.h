#ifndef PINOS_H
#define PINOS_H

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_idf_version.h"

/*
 *   LED1 -> GPIO 2   (LED da placa, ou externo + resistor ~330 ohm)
 *   LED2 -> GPIO 4   (LED externo + resistor ~330 ohm)
 *   LED3 -> GPIO 5   (LED externo + resistor ~330 ohm)
 *   BOTAO1 -> GPIO 18 (entre o pino e o GND)
 *   BOTAO2 -> GPIO 19 (entre o pino e o GND)
 *   POTENCIOMETRO (cursor) -> GPIO 34 (extremos em 3V3 e GND) */
#define LED1_GPIO       GPIO_NUM_2
#define LED2_GPIO       GPIO_NUM_4
#define LED3_GPIO       GPIO_NUM_5

#define BOTAO1_GPIO     GPIO_NUM_18
#define BOTAO2_GPIO     GPIO_NUM_19

/* ADC1 canal 6 = GPIO34 no ESP32 (entrada apenas) */
#define ADC_UNIDADE     ADC_UNIT_1
#define ADC_CANAL       ADC_CHANNEL_6

/* ADC_ATTEN_DB_12  */
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
#define ADC_ATENUACAO   ADC_ATTEN_DB_12
#else
#define ADC_ATENUACAO   ADC_ATTEN_DB_11
#endif

#endif 
