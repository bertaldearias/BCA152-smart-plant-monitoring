#include "time_sync.h"

#include <stdlib.h>
#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"

/* Clock values before this are treated as "not synchronized". */
#define TIME_VALID_AFTER 1700000000

static const char *TAG = "time_sync";

static void sync_notification_cb(struct timeval *tv)
{
    ESP_LOGI(TAG, "System time synchronized from NTP");
}

esp_err_t time_sync_init(void)
{
    /* Philippine Standard Time, UTC+8 (POSIX TZ sign is inverted). */
    setenv("TZ", "PST-8", 1);
    tzset();

    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.sync_cb = sync_notification_cb;

    esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SNTP init failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "SNTP started (pool.ntp.org), time zone UTC+8");
    return ESP_OK;
}

bool time_sync_is_synced(void)
{
    return time(NULL) > TIME_VALID_AFTER;
}