#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Publish a text message to an ntfy topic over HTTPS (certificate
 * verification enabled).
 *
 * Returns ESP_OK only when the server answers with HTTP 200.
 * Returns ESP_ERR_INVALID_STATE if the topic is not configured.
 * Returns ESP_ERR_INVALID_RESPONSE for any other HTTP status
 * (for example 429 when rate limited).
 */
esp_err_t ntfy_send_text(const char *title, const char *text);

#ifdef __cplusplus
}
#endif