#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "soil_sensor.h"

#define SENSOR_PERIOD_MS 5000

static const char *TAG = "main";

static void sensor_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        int raw = 0;
        esp_err_t err = soil_sensor_read_raw(&raw);

        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Soil raw ADC: %d", raw);
        } else {
            ESP_LOGW(TAG, "Soil read failed: %s", esp_err_to_name(err));
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Smart Plant Monitoring - soil sensor test");

    if (soil_sensor_init() != ESP_OK) {
        ESP_LOGE(TAG, "Soil sensor init failed");
        return;
    }

    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}