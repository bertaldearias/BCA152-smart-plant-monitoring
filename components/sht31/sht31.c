#include "sht31.h"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SHT31_SDA_GPIO     21
#define SHT31_SCL_GPIO     22
#define SHT31_I2C_ADDR     0x44          /* 0x45 if the ADDR pin is pulled high */
#define SHT31_I2C_FREQ_HZ  100000
#define SHT31_TIMEOUT_MS   100
#define SHT31_MEASURE_MS   20            /* high-repeatability measurement time */

#define SHT31_TEMP_MIN_C   (-40.0f)
#define SHT31_TEMP_MAX_C   125.0f

static const char *TAG = "sht31";

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_dev = NULL;

/* CRC-8, polynomial 0x31, init 0xFF (per SHT3x datasheet) */
static uint8_t sht31_crc8(const uint8_t *data, int len)
{
    uint8_t crc = 0xFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

esp_err_t sht31_init(void)
{
    if (s_dev != NULL) {
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = SHT31_SDA_GPIO,
        .scl_io_num = SHT31_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed: %s", esp_err_to_name(err));
        s_bus = NULL;
        return err;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SHT31_I2C_ADDR,
        .scl_speed_hz = SHT31_I2C_FREQ_HZ,
    };
    err = i2c_master_bus_add_device(s_bus, &dev_cfg, &s_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C add device failed: %s", esp_err_to_name(err));
        s_dev = NULL;
        return err;
    }

    ESP_LOGI(TAG, "SHT31 ready (SDA=GPIO%d, SCL=GPIO%d, addr=0x%02X)",
             SHT31_SDA_GPIO, SHT31_SCL_GPIO, SHT31_I2C_ADDR);
    return ESP_OK;
}

esp_err_t sht31_read(float *temp_c, float *rh_percent)
{
    if (temp_c == NULL || rh_percent == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_dev == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Single-shot, high repeatability, no clock stretching */
    const uint8_t cmd[2] = {0x24, 0x00};
    esp_err_t err = i2c_master_transmit(s_dev, cmd, sizeof(cmd), SHT31_TIMEOUT_MS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Measurement command failed: %s", esp_err_to_name(err));
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(SHT31_MEASURE_MS));

    uint8_t buf[6] = {0};
    err = i2c_master_receive(s_dev, buf, sizeof(buf), SHT31_TIMEOUT_MS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Read failed: %s", esp_err_to_name(err));
        return err;
    }

    if (sht31_crc8(&buf[0], 2) != buf[2] || sht31_crc8(&buf[3], 2) != buf[5]) {
        ESP_LOGW(TAG, "CRC mismatch");
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_t  = ((uint16_t)buf[0] << 8) | buf[1];
    uint16_t raw_rh = ((uint16_t)buf[3] << 8) | buf[4];

    float t  = -45.0f + 175.0f * ((float)raw_t / 65535.0f);
    float rh = 100.0f * ((float)raw_rh / 65535.0f);

    if (t < SHT31_TEMP_MIN_C || t > SHT31_TEMP_MAX_C || rh < 0.0f || rh > 100.0f) {
        ESP_LOGW(TAG, "Implausible values: %.2f C, %.2f %%RH", t, rh);
        return ESP_ERR_INVALID_RESPONSE;
    }

    *temp_c = t;
    *rh_percent = rh;
    return ESP_OK;
}