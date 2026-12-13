#include "soil_sensor.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SOIL_ADC_UNIT     ADC_UNIT_1
#define SOIL_ADC_CHANNEL  ADC_CHANNEL_6      /* GPIO34 on classic ESP32 */
#define SOIL_ADC_ATTEN    ADC_ATTEN_DB_12
#define SOIL_NUM_SAMPLES  16
#define SOIL_RAW_MIN      50                 /* below this: shorted / invalid  */
#define SOIL_RAW_MAX      4090               /* above this: disconnected / invalid */

static const char *TAG = "soil_sensor";
static adc_oneshot_unit_handle_t s_adc = NULL;

esp_err_t soil_sensor_init(void)
{
    if (s_adc != NULL) {
        return ESP_OK;
    }

    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = SOIL_ADC_UNIT,
    };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &s_adc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC unit init failed: %s", esp_err_to_name(err));
        s_adc = NULL;
        return err;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = SOIL_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_oneshot_config_channel(s_adc, SOIL_ADC_CHANNEL, &chan_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC channel config failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "Soil sensor ready (ADC1 channel 6 / GPIO34)");
    return ESP_OK;
}

esp_err_t soil_sensor_read_raw(int *raw_out)
{
    if (raw_out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_adc == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    int sum = 0;
    for (int i = 0; i < SOIL_NUM_SAMPLES; i++) {
        int sample = 0;
        esp_err_t err = adc_oneshot_read(s_adc, SOIL_ADC_CHANNEL, &sample);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "ADC read failed: %s", esp_err_to_name(err));
            return err;
        }
        sum += sample;
        vTaskDelay(pdMS_TO_TICKS(2));
    }

    int avg = sum / SOIL_NUM_SAMPLES;
    if (avg <= SOIL_RAW_MIN || avg >= SOIL_RAW_MAX) {
        ESP_LOGW(TAG, "Implausible raw value: %d", avg);
        return ESP_ERR_INVALID_RESPONSE;
    }

    *raw_out = avg;
    return ESP_OK;
}