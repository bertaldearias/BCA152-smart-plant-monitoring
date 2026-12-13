#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Start Wi-Fi in station mode and keep it connected.
 * Reconnects automatically with exponential backoff (1 s up to 30 s).
 * Returns immediately; it does not wait for the connection.
 */
esp_err_t wifi_manager_init(void);

/** True while the device has an IP address. */
bool wifi_manager_is_connected(void);

/**
 * Block until connected or until the timeout (milliseconds) expires.
 * Returns true if connected.
 */
bool wifi_manager_wait_connected(uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif