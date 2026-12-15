#include "notify_policy.h"

#include <string.h>

static bool is_alert_state(soil_state_t s)
{
    return s == SOIL_STATE_DRY || s == SOIL_STATE_WET;
}

void notify_policy_init(notify_policy_t *p, uint32_t cooldown_ms)
{
    memset(p, 0, sizeof(*p));
    p->cooldown_ms = cooldown_ms;
}

bool notify_policy_allow(notify_policy_t *p, notify_type_t type,
                         soil_state_t state, int64_t now_ms)
{
    switch (type) {
    case NOTIFY_STATUS_REPORT:
        if (p->status_sent) {
            return false;
        }
        p->status_sent = true;
        if (is_alert_state(state)) {
            /* The report already tells the owner; avoid a duplicate alert. */
            p->has_alert[state] = true;
            p->last_alert_ms[state] = now_ms;
            p->alert_active = true;
        }
        return true;

    case NOTIFY_ALERT:
        if (!is_alert_state(state)) {
            return false;
        }
        if (p->has_alert[state] &&
            (now_ms - p->last_alert_ms[state]) < (int64_t)p->cooldown_ms) {
            return false;   /* still inside the cool-down period */
        }
        p->has_alert[state] = true;
        p->last_alert_ms[state] = now_ms;
        p->alert_active = true;
        return true;

    case NOTIFY_RECOVERY:
        if (!p->alert_active) {
            return false;
        }
        p->alert_active = false;
        return true;

    default:
        return false;
    }
}