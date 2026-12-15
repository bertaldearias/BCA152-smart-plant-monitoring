#include "notify_message.h"

#include <stdio.h>
#include <time.h>

#include "sdkconfig.h"

/* Wall-clock values before this are treated as "not synchronized". */
#define WALL_TIME_VALID_AFTER 1700000000

static const char *type_name(notify_type_t t)
{
    switch (t) {
    case NOTIFY_STATUS_REPORT: return "STATUS REPORT";
    case NOTIFY_ALERT:         return "ALERT";
    case NOTIFY_RECOVERY:      return "RECOVERY";
    default:                   return "NOTIFICATION";
    }
}

static const char *reason_text(const notify_event_t *ev)
{
    switch (ev->type) {
    case NOTIFY_STATUS_REPORT:
        return "Initial status report";
    case NOTIFY_RECOVERY:
        return "Soil moisture returned to the NORMAL range";
    case NOTIFY_ALERT:
        if (ev->soil_state == SOIL_STATE_DRY) {
            return "Soil moisture below the DRY threshold, the plant needs watering";
        }
        if (ev->soil_state == SOIL_STATE_WET) {
            return "Soil moisture above the WET threshold, the soil is too wet";
        }
        return "Soil moisture state changed";
    default:
        return "Notification";
    }
}

static void format_time(char *out, size_t n, const notify_event_t *ev)
{
    if (ev->wall_time > WALL_TIME_VALID_AFTER) {
        struct tm tm_info;
        localtime_r(&ev->wall_time, &tm_info);
        strftime(out, n, "%Y-%m-%d %H:%M:%S", &tm_info);
    } else {
        snprintf(out, n, "uptime %lld s (clock not synced)",
                 (long long)(ev->uptime_us / 1000000));
    }
}

int notify_format_message(char *buf, size_t len, const notify_event_t *ev)
{
    char when[64];
    char temp[32];
    char hum[32];

    format_time(when, sizeof(when), ev);

    if (ev->climate_valid) {
        snprintf(temp, sizeof(temp), "%.1f C", ev->temperature_c);
        snprintf(hum, sizeof(hum), "%.1f %%RH", ev->humidity_pct);
    } else {
        snprintf(temp, sizeof(temp), "unavailable (sensor error)");
        snprintf(hum, sizeof(hum), "unavailable (sensor error)");
    }

    return snprintf(buf, len,
                    "SMART PLANT MONITORING SYSTEM\n\n"
                    "Plant ID: %s\n"
                    "Event: %s\n"
                    "Temperature: %s\n"
                    "Humidity: %s\n"
                    "Soil Moisture: %s (%.1f %%, raw %d)\n"
                    "Time: %s\n"
                    "Reason: %s\n",
                    CONFIG_PLANT_ID,
                    type_name(ev->type),
                    temp,
                    hum,
                    soil_state_name(ev->soil_state), ev->soil_percent, ev->soil_raw,
                    when,
                    reason_text(ev));
}