#include "notifier.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "discord.h"
#include "gmail.h"
#include "notify_message.h"
#include "notify_policy.h"
#include "ntfy.h"
#include "telegram.h"
#include "wifi_manager.h"

#define NOTIFY_QUEUE_LEN       4
#define NOTIFY_TASK_STACK      10240     /* TLS handshakes need a large stack */
#define NOTIFY_TASK_PRIORITY   3         /* below sensing (5) and monitoring (4) */
#define NOTIFY_WIFI_WAIT_MS    60000
#define NOTIFY_MAX_ATTEMPTS    3
#define NOTIFY_RETRY_DELAY_MS  2000

typedef esp_err_t (*channel_send_fn)(const char *message);

typedef struct {
    const char     *name;
    channel_send_fn send;
} channel_t;

static esp_err_t gmail_send_wrapper(const char *message)
{
    return gmail_send_text("Smart Plant Monitoring Notification", message);
}

static esp_err_t ntfy_send_wrapper(const char *message)
{
    return ntfy_send_text("Smart Plant Monitoring", message);
}

/* Add new delivery channels here. */
static const channel_t s_channels[] = {
    { "gmail",    gmail_send_wrapper },
    { "telegram", telegram_send_text },
    { "discord",  discord_send_text  },
    { "ntfy",     ntfy_send_wrapper  },
};
#define NUM_CHANNELS (sizeof(s_channels) / sizeof(s_channels[0]))

static const char *TAG = "notifier";

static QueueHandle_t s_queue = NULL;
static notify_policy_t s_policy;

static void notifier_task(void *arg)
{
    notify_event_t ev;
    char msg[512];

    for (;;) {
        if (xQueueReceive(s_queue, &ev, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        notify_format_message(msg, sizeof(msg), &ev);

        /* done[i] is true when channel i is delivered or not configured. */
        bool done[NUM_CHANNELS] = {0};
        bool delivered[NUM_CHANNELS] = {0};

        for (int attempt = 1; attempt <= NOTIFY_MAX_ATTEMPTS; attempt++) {
            if (!wifi_manager_wait_connected(NOTIFY_WIFI_WAIT_MS)) {
                ESP_LOGW(TAG, "Attempt %d/%d: Wi-Fi not connected",
                         attempt, NOTIFY_MAX_ATTEMPTS);
            } else {
                for (size_t i = 0; i < NUM_CHANNELS; i++) {
                    if (done[i]) {
                        continue;
                    }
                    esp_err_t err = s_channels[i].send(msg);
                    if (err == ESP_OK) {
                        done[i] = true;
                        delivered[i] = true;
                    } else if (err == ESP_ERR_INVALID_STATE) {
                        ESP_LOGW(TAG, "%s is not configured, skipping", s_channels[i].name);
                        done[i] = true;
                    } else {
                        ESP_LOGW(TAG, "%s attempt %d/%d failed: %s",
                                 s_channels[i].name, attempt, NOTIFY_MAX_ATTEMPTS,
                                 esp_err_to_name(err));
                    }
                }
            }

            bool all_done = true;
            for (size_t i = 0; i < NUM_CHANNELS; i++) {
                if (!done[i]) {
                    all_done = false;
                }
            }
            if (all_done) {
                break;
            }
            if (attempt < NOTIFY_MAX_ATTEMPTS) {
                vTaskDelay(pdMS_TO_TICKS(NOTIFY_RETRY_DELAY_MS * attempt));
            }
        }

        for (size_t i = 0; i < NUM_CHANNELS; i++) {
            if (delivered[i]) {
                ESP_LOGI(TAG, "%s: delivered", s_channels[i].name);
            } else if (done[i]) {
                ESP_LOGW(TAG, "%s: skipped (not configured)", s_channels[i].name);
            } else {
                ESP_LOGE(TAG, "%s: dropped after %d attempts",
                         s_channels[i].name, NOTIFY_MAX_ATTEMPTS);
            }
        }
    }
}

esp_err_t notifier_init(void)
{
    if (s_queue != NULL) {
        return ESP_OK;
    }

    s_queue = xQueueCreate(NOTIFY_QUEUE_LEN, sizeof(notify_event_t));
    if (s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }

    notify_policy_init(&s_policy,
                       (uint32_t)CONFIG_PLANT_NOTIFY_COOLDOWN_MIN * 60U * 1000U);

    if (xTaskCreate(notifier_task, "notifier_task", NOTIFY_TASK_STACK, NULL,
                    NOTIFY_TASK_PRIORITY, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool notifier_post(const notify_event_t *ev)
{
    if (s_queue == NULL || ev == NULL) {
        return false;
    }

    int64_t now_ms = esp_timer_get_time() / 1000;
    if (!notify_policy_allow(&s_policy, ev->type, ev->soil_state, now_ms)) {
        ESP_LOGI(TAG, "Notification suppressed by policy (type %d, state %s)",
                 (int)ev->type, soil_state_name(ev->soil_state));
        return false;
    }

    if (xQueueSend(s_queue, ev, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Notification queue full, event dropped");
        return false;
    }
    return true;
}