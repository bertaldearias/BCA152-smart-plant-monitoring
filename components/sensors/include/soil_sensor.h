#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize the capacitive soil moisture sensor (AOUT -> GPIO34, ADC1_CH6).
 */
esp_err_t soil_sensor_init(void);

/**
 * Read the averaged raw ADC value (0-4095).
 * Returns ESP_ERR_INVALID_RESPONSE if the reading is implausible
 * (for example, a disconnected or shorted sensor).
 */
esp_err_t soil_sensor_read_raw(int *raw_out);

#ifdef __cplusplus
}
#endif