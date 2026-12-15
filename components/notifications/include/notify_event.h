#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "monitoring.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NOTIFY_STATUS_REPORT = 0,   /* first confirmed state after boot */
    NOTIFY_ALERT,               /* confirmed transition to DRY or WET */
    NOTIFY_RECOVERY,            /* confirmed return to NORMAL after an alert */
} notify_type_t;

typedef struct {
    notify_type_t type;
    soil_state_t  soil_state;
    float         soil_percent;
    int           soil_raw;
    float         temperature_c;
    float         humidity_pct;
    bool          climate_valid;
    time_t        wall_time;     /* 0 or very small if the clock is not synced */
    int64_t       uptime_us;     /* time since boot at measurement */
} notify_event_t;

#ifdef __cplusplus
}
#endif