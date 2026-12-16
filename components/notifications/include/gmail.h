#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Send a plain-text email through Gmail SMTP (smtp.gmail.com:465, implicit
 * TLS with certificate verification) using an app password.
 *
 * Returns ESP_OK only when the server accepts the message (250 after DATA).
 * Returns ESP_ERR_INVALID_STATE if the Gmail address or app password is not
 * configured. Returns ESP_ERR_INVALID_RESPONSE if any SMTP step is rejected.
 */
esp_err_t gmail_send_text(const char *subject, const char *text);

#ifdef __cplusplus
}
#endif