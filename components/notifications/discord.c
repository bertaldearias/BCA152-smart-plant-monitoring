#include "discord.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "sdkconfig.h"

#define DISCORD_TIMEOUT_MS   10000
#define DISCORD_MAX_CONTENT  1900     /* Discord limit is 2000 characters */

static const char *TAG = "discord";

/* Escape a string for use inside a JSON string value. Caller frees the result. */
static char *json_escape(const char *src)
{
    size_t len = strlen(src);
    if (len > DISCORD_MAX_CONTENT) {
        len = DISCORD_MAX_CONTENT;
    }

    char *out = malloc(len * 2 + 1);
    if (out == NULL) {
        return NULL;
    }

    char *p = out;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)src[i];
        switch (c) {
        case '"':  *p++ = '\\'; *p++ = '"';  break;
        case '\\': *p++ = '\\'; *p++ = '\\'; break;
        case '\n': *p++ = '\\'; *p++ = 'n';  break;
        case '\r': break;
        case '\t': *p++ = '\\'; *p++ = 't';  break;
        default:
            if (c >= 0x20) {
                *p++ = (char)c;
            }
            break;
        }
    }
    *p = '\0';
    return out;
}

esp_err_t discord_send_text(const char *text)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (strlen(CONFIG_PLANT_DISCORD_WEBHOOK_URL) == 0) {
        ESP_LOGE(TAG, "Discord webhook URL is not configured");
        return ESP_ERR_INVALID_STATE;
    }

    char *escaped = json_escape(text);
    if (escaped == NULL) {
        return ESP_ERR_NO_MEM;
    }

    size_t body_len = strlen(escaped) + 128;
    char *body = malloc(body_len);
    if (body == NULL) {
        free(escaped);
        return ESP_ERR_NO_MEM;
    }

    /* allowed_mentions.parse = [] so the message can never ping anyone. */
    snprintf(body, body_len,
             "{\"username\":\"Smart Plant Monitor\","
             "\"allowed_mentions\":{\"parse\":[]},"
             "\"content\":\"%s\"}",
             escaped);
    free(escaped);

    /* The URL is a secret, so it is never logged. */
    esp_http_client_config_t cfg = {
        .url = CONFIG_PLANT_DISCORD_WEBHOOK_URL,
        .method = HTTP_METHOD_POST,
        .timeout_ms = DISCORD_TIMEOUT_MS,
        .crt_bundle_attach = esp_crt_bundle_attach,   /* TLS certificate verification */
    };

    esp_err_t result = ESP_FAIL;
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == NULL) {
        free(body);
        return ESP_FAIL;
    }

    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, body, (int)strlen(body));

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        if (status == 200 || status == 204) {
            ESP_LOGI(TAG, "Message delivered (HTTP %d)", status);
            result = ESP_OK;
        } else {
            ESP_LOGW(TAG, "Discord rejected the request (HTTP %d)", status);
            result = ESP_ERR_INVALID_RESPONSE;
        }
    } else {
        ESP_LOGW(TAG, "HTTP request failed: %s", esp_err_to_name(err));
        result = err;
    }

    esp_http_client_cleanup(client);
    free(body);
    return result;
}