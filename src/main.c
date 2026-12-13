#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "sensor_data.h"
#include "sht31.h"
#include "soil_sensor.h"

#define SENSOR_PERIOD_MS 5000

static const char *TAG = "main";

static void sensor_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        sensor_reading_t reading = {0};
        reading.timestamp_us = esp_timer_get_time();

        esp_err_t err = sht31_read(&reading.temperature_c, &reading.humidity_pct);
        reading.climate_valid = (err == ESP_OK);
        if (!reading.climate_valid) {
            ESP_LOGW(TAG, "SHT31 invalid: %s", esp_err_to_name(err));
        }

        err = soil_sensor_read_raw(&reading.soil_raw);
        reading.soil_valid = (err == ESP_OK);
        if (!reading.soil_valid) {
            ESP_LOGW(TAG, "Soil sensor invalid: %s", esp_err_to_name(err));
        }

        if (reading.climate_valid) {
            ESP_LOGI(TAG, "Temp: %.2f C | Humidity: %.2f %%RH",
                     reading.temperature_c, reading.humidity_pct);
        }
        if (reading.soil_valid) {
            ESP_LOGI(TAG, "Soil raw ADC: %d", reading.soil_raw);
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Smart Plant Monitoring - sensor test");

    if (soil_sensor_init() != ESP_OK) {
        ESP_LOGE(TAG, "Soil sensor init failed");
        return;
    }
    if (sht31_init() != ESP_OK) {
        ESP_LOGE(TAG, "SHT31 init failed");
        return;
    }

    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}