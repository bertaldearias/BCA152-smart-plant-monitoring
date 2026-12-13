#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize the SHT31 temperature and humidity sensor over I2C.
 * Wiring: SDA -> GPIO21, SCL -> GPIO22, VIN -> 3V3, GND -> GND.
 */
esp_err_t sht31_init(void);

/**
 * Read temperature (degrees C) and relative humidity (%RH).
 * Returns ESP_ERR_INVALID_CRC if the sensor data is corrupted,
 * ESP_ERR_INVALID_RESPONSE if the values are physically implausible.
 */
esp_err_t sht31_read(float *temp_c, float *rh_percent);

#ifdef __cplusplus
}
#endif