#include "ntfy.h"

#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "sdkconfig.h"

#define NTFY_TIMEOUT_MS 10000

static const char *TAG = "ntfy";

esp_err_t ntfy_send_text(const char *title, const char *text)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (strlen(CONFIG_PLANT_NTFY_TOPIC) == 0) {
        ESP_LOGE(TAG, "ntfy topic is not configured");
        return ESP_ERR_INVALID_STATE;
    }

    /* The topic name acts like a secret on the public server, so the URL is never logged. */
    char url[256];
    int n = snprintf(url, sizeof(url), "%s/%s",
                     CONFIG_PLANT_NTFY_SERVER, CONFIG_PLANT_NTFY_TOPIC);
    if (n <= 0 || n >= (int)sizeof(url)) {
        return ESP_ERR_INVALID_SIZE;
    }

    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = NTFY_TIMEOUT_MS,
        .crt_bundle_attach = esp_crt_bundle_attach,   /* TLS certificate verification */
    };

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == NULL) {
        return ESP_FAIL;
    }

    esp_http_client_set_header(client, "Content-Type", "text/plain");
    if (title != NULL && title[0] != '\0') {
        esp_http_client_set_header(client, "Title", title);
    }
    esp_http_client_set_header(client, "Tags", "seedling");
    esp_http_client_set_post_field(client, text, (int)strlen(text));

    esp_err_t result;
    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        if (status == 200) {
            ESP_LOGI(TAG, "Message delivered (HTTP 200)");
            result = ESP_OK;
        } else {
            ESP_LOGW(TAG, "ntfy rejected the request (HTTP %d)", status);
            result = ESP_ERR_INVALID_RESPONSE;
        }
    } else {
        ESP_LOGW(TAG, "HTTP request failed: %s", esp_err_to_name(err));
        result = err;
    }

    esp_http_client_cleanup(client);
    return result;
}