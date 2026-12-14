#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Send a text message through the Telegram Bot API (HTTPS, certificate
 * verification enabled).
 *
 * Returns ESP_OK only when Telegram answers with HTTP 200.
 * Returns ESP_ERR_INVALID_STATE if the token or chat ID is not configured.
 * Returns ESP_ERR_INVALID_RESPONSE for any other HTTP status
 * (for example 429 when rate limited).
 */
esp_err_t telegram_send_text(const char *text);

#ifdef __cplusplus
}
#endif