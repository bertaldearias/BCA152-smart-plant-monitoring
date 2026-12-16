#include "gmail.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_tls.h"
#include "mbedtls/base64.h"
#include "sdkconfig.h"

#define SMTP_HOST        "smtp.gmail.com"
#define SMTP_PORT        465
#define SMTP_TIMEOUT_MS  15000
#define SMTP_BUF_SIZE    512

static const char *TAG = "gmail";

static esp_err_t smtp_write_all(esp_tls_t *tls, const char *data, size_t len)
{
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = esp_tls_conn_write(tls, data + sent, len - sent);
        if (n == ESP_TLS_ERR_SSL_WANT_READ || n == ESP_TLS_ERR_SSL_WANT_WRITE) {
            continue;
        }
        if (n <= 0) {
            return ESP_FAIL;
        }
        sent += (size_t)n;
    }
    return ESP_OK;
}

/*
 * Read one complete SMTP reply (possibly multi-line) and return its numeric
 * code, or -1 on a read error. The final line of a reply is "NNN text";
 * earlier lines of a multi-line reply are "NNN-text".
 */
static int smtp_read_reply(esp_tls_t *tls)
{
    char buf[SMTP_BUF_SIZE];
    size_t total = 0;

    while (total < sizeof(buf) - 1) {
        ssize_t n = esp_tls_conn_read(tls, buf + total, sizeof(buf) - 1 - total);
        if (n == ESP_TLS_ERR_SSL_WANT_READ || n == ESP_TLS_ERR_SSL_WANT_WRITE) {
            continue;
        }
        if (n <= 0) {
            return -1;
        }
        total += (size_t)n;
        buf[total] = '\0';

        if (buf[total - 1] != '\n') {
            continue;       /* the last line is not complete yet */
        }

        /* Find the start of the last line. */
        size_t end = total - 1;                       /* index of final '\n' */
        if (end > 0 && buf[end - 1] == '\r') {
            end--;
        }
        size_t line_start = 0;
        for (size_t k = end; k > 0; k--) {
            if (buf[k - 1] == '\n') {
                line_start = k;
                break;
            }
        }

        if (total - line_start >= 4 && buf[line_start + 3] == ' ') {
            return atoi(buf + line_start);
        }
        /* Otherwise it is a "NNN-" continuation line: keep reading. */
    }
    return -1;
}

/* Send a command and check the server's reply code. Nothing is logged for
 * the command itself, so credentials never appear in the logs. */
static esp_err_t smtp_command(esp_tls_t *tls, const char *cmd, int expected,
                              const char *step)
{
    if (cmd != NULL) {
        if (smtp_write_all(tls, cmd, strlen(cmd)) != ESP_OK) {
            ESP_LOGW(TAG, "SMTP step '%s': write failed", step);
            return ESP_FAIL;
        }
    }
    int code = smtp_read_reply(tls);
    if (code != expected) {
        ESP_LOGW(TAG, "SMTP step '%s': expected %d, got %d", step, expected, code);
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}

/* Base64 of "src" followed by "\r\n", written into out. */
static esp_err_t base64_line(const char *src, char *out, size_t out_size)
{
    size_t olen = 0;
    int rc = mbedtls_base64_encode((unsigned char *)out, out_size - 3, &olen,
                                   (const unsigned char *)src, strlen(src));
    if (rc != 0) {
        return ESP_ERR_INVALID_SIZE;
    }
    out[olen++] = '\r';
    out[olen++] = '\n';
    out[olen] = '\0';
    return ESP_OK;
}

/* Send the message body line by line with CRLF endings and dot-stuffing. */
static esp_err_t smtp_send_body(esp_tls_t *tls, const char *text)
{
    const char *p = text;

    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t line_len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);

        if (line_len > 0 && p[line_len - 1] == '\r') {
            line_len--;
        }
        if (line_len > 0 && p[0] == '.') {
            if (smtp_write_all(tls, ".", 1) != ESP_OK) {
                return ESP_FAIL;
            }
        }
        if (line_len > 0 && smtp_write_all(tls, p, line_len) != ESP_OK) {
            return ESP_FAIL;
        }
        if (smtp_write_all(tls, "\r\n", 2) != ESP_OK) {
            return ESP_FAIL;
        }

        if (eol == NULL) {
            break;
        }
        p = eol + 1;
    }
    return ESP_OK;
}

esp_err_t gmail_send_text(const char *subject, const char *text)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (strlen(CONFIG_PLANT_GMAIL_ADDRESS) == 0 ||
        strlen(CONFIG_PLANT_GMAIL_APP_PASSWORD) == 0) {
        ESP_LOGE(TAG, "Gmail address or app password is not configured");
        return ESP_ERR_INVALID_STATE;
    }

    const char *recipient = (strlen(CONFIG_PLANT_GMAIL_RECIPIENT) > 0)
                                ? CONFIG_PLANT_GMAIL_RECIPIENT
                                : CONFIG_PLANT_GMAIL_ADDRESS;

    esp_tls_cfg_t cfg = {
        .crt_bundle_attach = esp_crt_bundle_attach,   /* TLS certificate verification */
        .timeout_ms = SMTP_TIMEOUT_MS,
    };

    esp_tls_t *tls = esp_tls_init();
    if (tls == NULL) {
        return ESP_ERR_NO_MEM;
    }

    if (esp_tls_conn_new_sync(SMTP_HOST, strlen(SMTP_HOST), SMTP_PORT, &cfg, tls) != 1) {
        ESP_LOGW(TAG, "TLS connection to %s failed", SMTP_HOST);
        esp_tls_conn_destroy(tls);
        return ESP_FAIL;
    }

    esp_err_t result = ESP_FAIL;
    char line[256];
    char b64[256];

    /* 220 greeting */
    if ((result = smtp_command(tls, NULL, 220, "greeting")) != ESP_OK) {
        goto done;
    }
    if ((result = smtp_command(tls, "EHLO esp32\r\n", 250, "EHLO")) != ESP_OK) {
        goto done;
    }

    /* AUTH LOGIN: username and app password, both base64 encoded. */
    if ((result = smtp_command(tls, "AUTH LOGIN\r\n", 334, "AUTH")) != ESP_OK) {
        goto done;
    }
    if ((result = base64_line(CONFIG_PLANT_GMAIL_ADDRESS, b64, sizeof(b64))) != ESP_OK) {
        goto done;
    }
    if ((result = smtp_command(tls, b64, 334, "AUTH user")) != ESP_OK) {
        goto done;
    }
    if ((result = base64_line(CONFIG_PLANT_GMAIL_APP_PASSWORD, b64, sizeof(b64))) != ESP_OK) {
        goto done;
    }
    if ((result = smtp_command(tls, b64, 235, "AUTH password")) != ESP_OK) {
        goto done;
    }

    snprintf(line, sizeof(line), "MAIL FROM:<%s>\r\n", CONFIG_PLANT_GMAIL_ADDRESS);
    if ((result = smtp_command(tls, line, 250, "MAIL FROM")) != ESP_OK) {
        goto done;
    }
    snprintf(line, sizeof(line), "RCPT TO:<%s>\r\n", recipient);
    if ((result = smtp_command(tls, line, 250, "RCPT TO")) != ESP_OK) {
        goto done;
    }
    if ((result = smtp_command(tls, "DATA\r\n", 354, "DATA")) != ESP_OK) {
        goto done;
    }

    /* Headers */
    snprintf(line, sizeof(line),
             "From: Smart Plant Monitor <%s>\r\n"
             "To: <%s>\r\n"
             "Subject: %s\r\n"
             "MIME-Version: 1.0\r\n"
             "Content-Type: text/plain; charset=UTF-8\r\n"
             "\r\n",
             CONFIG_PLANT_GMAIL_ADDRESS, recipient,
             (subject != NULL) ? subject : "Smart Plant Monitoring");
    if (smtp_write_all(tls, line, strlen(line)) != ESP_OK) {
        result = ESP_FAIL;
        goto done;
    }

    if (smtp_send_body(tls, text) != ESP_OK) {
        result = ESP_FAIL;
        goto done;
    }

    /* End of data. Only a 250 here means Gmail accepted the message. */
    if ((result = smtp_command(tls, ".\r\n", 250, "end of data")) != ESP_OK) {
        goto done;
    }

    ESP_LOGI(TAG, "Email accepted by Gmail");
    smtp_command(tls, "QUIT\r\n", 221, "QUIT");
    result = ESP_OK;

done:
    esp_tls_conn_destroy(tls);
    return result;
}