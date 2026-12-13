#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SOIL_STATE_UNKNOWN = 0,
    SOIL_STATE_DRY,
    SOIL_STATE_NORMAL,
    SOIL_STATE_WET,
} soil_state_t;

/* Number of successive readings needed to confirm a state change. */
#define SOIL_CONFIRM_COUNT 3

typedef struct {
    soil_state_t confirmed;
    soil_state_t candidate;
    int          count;
} soil_tracker_t;

/**
 * Convert a raw ADC value to a moisture index (0-100 %).
 * A capacitive sensor reads HIGHER in dry conditions and LOWER when wet.
 */
float soil_raw_to_percent(int raw);

/**
 * Classify a moisture percentage with hysteresis, relative to the
 * currently confirmed state (prevents flickering near a threshold).
 */
soil_state_t soil_classify(float percent, soil_state_t current);

void soil_tracker_init(soil_tracker_t *t);

/**
 * Feed one observed state. Returns true only when a new state has been
 * observed SOIL_CONFIRM_COUNT times in a row (a confirmed transition).
 */
bool soil_tracker_update(soil_tracker_t *t, soil_state_t observed);

const char *soil_state_name(soil_state_t state);

#ifdef __cplusplus
}
#endif