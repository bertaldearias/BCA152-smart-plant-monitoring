#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "monitoring.h"
#include "sensor_data.h"
#include "sht31.h"
#include "soil_sensor.h"
#include "wifi_manager.h"

#define SENSOR_PERIOD_MS   5000
#define READING_QUEUE_LEN  10

static const char *TAG = "main";

/* Sensor task -> monitoring task. Readings are copied by value into the queue. */
static QueueHandle_t s_reading_queue = NULL;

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

        /* Never block the sensing loop: drop the reading if the queue is full. */
        if (xQueueSend(s_reading_queue, &reading, 0) != pdTRUE) {
            ESP_LOGW(TAG, "Reading queue full, reading dropped");
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}

static void monitor_task(void *arg)
{
    soil_tracker_t tracker;
    soil_tracker_init(&tracker);

    sensor_reading_t reading;

    for (;;) {
        if (xQueueReceive(s_reading_queue, &reading, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        ESP_LOGI(TAG, "Wi-Fi: %s",
                 wifi_manager_is_connected() ? "CONNECTED" : "DISCONNECTED");

        if (reading.climate_valid) {
            ESP_LOGI(TAG, "Temp: %.2f C | Humidity: %.2f %%RH",
                     reading.temperature_c, reading.humidity_pct);
        }

        if (!reading.soil_valid) {
            /* Never treat an invalid reading as a normal one. */
            ESP_LOGW(TAG, "Skipping invalid soil reading");
            continue;
        }

        float pct = soil_raw_to_percent(reading.soil_raw);
        soil_state_t observed = soil_classify(pct, tracker.confirmed);

        ESP_LOGI(TAG, "Soil raw: %d | moisture: %.1f %% | observed: %s | confirmed: %s",
                 reading.soil_raw, pct,
                 soil_state_name(observed), soil_state_name(tracker.confirmed));

        if (soil_tracker_update(&tracker, observed)) {
            ESP_LOGI(TAG, "*** CONFIRMED STATE CHANGE -> %s ***",
                     soil_state_name(tracker.confirmed));
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Smart Plant Monitoring - sensing, monitoring and Wi-Fi");

    if (soil_sensor_init() != ESP_OK) {
        ESP_LOGE(TAG, "Soil sensor init failed");
        return;
    }
    if (sht31_init() != ESP_OK) {
        ESP_LOGE(TAG, "SHT31 init failed");
        return;
    }

    s_reading_queue = xQueueCreate(READING_QUEUE_LEN, sizeof(sensor_reading_t));
    if (s_reading_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create reading queue");
        return;
    }

    xTaskCreate(monitor_task, "monitor_task", 4096, NULL, 4, NULL);
    xTaskCreate(sensor_task,  "sensor_task",  4096, NULL, 5, NULL);

    /* Wi-Fi problems must never stop local sensing. */
    if (wifi_manager_init() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi init failed, continuing with local monitoring only");
    }
}