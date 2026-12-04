#include "comum.h"
#include "pinos.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"

static const char *TAG = "COMUM";

static bool lab_ja_reservado = false;

static bool                      adc_iniciado = false;
static adc_oneshot_unit_handle_t adc_handle   = NULL;
static adc_cali_handle_t         cali_handle  = NULL;   /* NULL = sem calibracao */

bool lab_reservar(const char *nome)
{
    if (lab_ja_reservado) {
        ESP_LOGE(TAG, "%s ignorado: ja existe um experimento ativo. "
                      "Deixe apenas UMA chamada descomentada no main.c.", nome);
        return false;
    }
    lab_ja_reservado = true;
    ESP_LOGI(TAG, "Iniciando %s", nome);
    return true;
}

void adc_comum_iniciar(void)
{
    if (adc_iniciado) {
        return;
    }

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIDADE,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_cfg, &adc_handle));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATENUACAO,
        .bitwidth = ADC_BITWIDTH_DEFAULT,   /* 12 bits no ESP32 */
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, ADC_CANAL, &chan_cfg));

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cali_cfg = {
        .unit_id = ADC_UNIDADE,
        .atten = ADC_ATENUACAO,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_line_fitting(&cali_cfg, &cali_handle) != ESP_OK) {
        cali_handle = NULL;
        ESP_LOGW(TAG, "Calibracao do ADC indisponivel: sera exibido apenas o valor bruto");
    }
#else
    ESP_LOGW(TAG, "Calibracao do ADC nao suportada: sera exibido apenas o valor bruto");
#endif

    adc_iniciado = true;
}

bool adc_comum_ler(int *bruto)
{
    esp_err_t err = adc_oneshot_read(adc_handle, ADC_CANAL, bruto);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Falha na leitura do ADC: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool adc_comum_para_mv(int bruto, int *mv)
{
    if (cali_handle == NULL) {
        return false;
    }
    return adc_cali_raw_to_voltage(cali_handle, bruto, mv) == ESP_OK;
}
