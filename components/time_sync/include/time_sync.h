#pragma once

#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Start SNTP time synchronization (pool.ntp.org) and set the local time
 * zone to Philippine Standard Time (UTC+8).
 * Call after wifi_manager_init(). Returns immediately; it does not wait.
 */
esp_err_t time_sync_init(void);

/** True once the system clock has been set from an NTP server. */
bool time_sync_is_synced(void);

#ifdef __cplusplus
}
#endif