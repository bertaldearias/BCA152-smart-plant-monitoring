#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * One combined measurement from all sensors.
 * Passed from the sensor task to the monitoring task.
 */
typedef struct {
    int64_t timestamp_us;   /* time since boot, microseconds */

    float temperature_c;
    float humidity_pct;
    bool  climate_valid;    /* false if the SHT31 read failed or was implausible */

    int   soil_raw;         /* averaged raw ADC value */
    bool  soil_valid;       /* false if the soil read failed or was implausible */
} sensor_reading_t;