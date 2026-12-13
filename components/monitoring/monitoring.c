#include "monitoring.h"

/* ---- Calibration (PLACEHOLDERS: replace with measured values) ----
 * SOIL_RAW_DRY : averaged raw ADC with the sensor in dry conditions (air)
 * SOIL_RAW_WET : averaged raw ADC with the sensor in wet soil / water
 */
#define SOIL_RAW_DRY 3000
#define SOIL_RAW_WET 1300

/* ---- Thresholds in percent, with hysteresis ---- */
#define DRY_ENTER_PCT 30.0f
#define DRY_EXIT_PCT  35.0f
#define WET_ENTER_PCT 70.0f
#define WET_EXIT_PCT  65.0f

float soil_raw_to_percent(int raw)
{
    float span = (float)(SOIL_RAW_DRY - SOIL_RAW_WET);
    if (span <= 0.0f) {
        return 0.0f;
    }

    float pct = ((float)(SOIL_RAW_DRY - raw) / span) * 100.0f;
    if (pct < 0.0f) {
        pct = 0.0f;
    }
    if (pct > 100.0f) {
        pct = 100.0f;
    }
    return pct;
}

soil_state_t soil_classify(float percent, soil_state_t current)
{
    switch (current) {
    case SOIL_STATE_DRY:
        if (percent < DRY_EXIT_PCT) {
            return SOIL_STATE_DRY;
        }
        return (percent > WET_ENTER_PCT) ? SOIL_STATE_WET : SOIL_STATE_NORMAL;

    case SOIL_STATE_WET:
        if (percent > WET_EXIT_PCT) {
            return SOIL_STATE_WET;
        }
        return (percent < DRY_ENTER_PCT) ? SOIL_STATE_DRY : SOIL_STATE_NORMAL;

    default: /* NORMAL or UNKNOWN */
        if (percent < DRY_ENTER_PCT) {
            return SOIL_STATE_DRY;
        }
        if (percent > WET_ENTER_PCT) {
            return SOIL_STATE_WET;
        }
        return SOIL_STATE_NORMAL;
    }
}

void soil_tracker_init(soil_tracker_t *t)
{
    t->confirmed = SOIL_STATE_UNKNOWN;
    t->candidate = SOIL_STATE_UNKNOWN;
    t->count = 0;
}

bool soil_tracker_update(soil_tracker_t *t, soil_state_t observed)
{
    if (observed == t->confirmed) {
        t->candidate = observed;
        t->count = 0;
        return false;
    }

    if (observed == t->candidate) {
        t->count++;
    } else {
        t->candidate = observed;
        t->count = 1;
    }

    if (t->count >= SOIL_CONFIRM_COUNT) {
        t->confirmed = t->candidate;
        t->count = 0;
        return true;
    }
    return false;
}

const char *soil_state_name(soil_state_t state)
{
    switch (state) {
    case SOIL_STATE_DRY:    return "DRY";
    case SOIL_STATE_NORMAL: return "NORMAL";
    case SOIL_STATE_WET:    return "WET";
    default:                return "UNKNOWN";
    }
}