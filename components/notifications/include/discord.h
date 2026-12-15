#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Send a text message to a Discord channel through a webhook (HTTPS,
 * certificate verification enabled).
 *
 * Returns ESP_OK only when Discord answers with HTTP 200 or 204.
 * Returns ESP_ERR_INVALID_STATE if the webhook URL is not configured.
 * Returns ESP_ERR_INVALID_RESPONSE for any other HTTP status
 * (for example 429 when rate limited).
 */
esp_err_t discord_send_text(const char *text);

#ifdef __cplusplus
}
#endif