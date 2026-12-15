#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "notify_event.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t cooldown_ms;
    bool     has_alert[4];        /* indexed by soil_state_t */
    int64_t  last_alert_ms[4];
    bool     alert_active;
    bool     status_sent;
} notify_policy_t;

void notify_policy_init(notify_policy_t *p, uint32_t cooldown_ms);

/**
 * Decide whether a notification may be sent now.
 * - STATUS_REPORT: allowed once per boot.
 * - ALERT: only for DRY/WET, and not again for the same state within the
 *   cool-down period.
 * - RECOVERY: only if an alert is currently active.
 */
bool notify_policy_allow(notify_policy_t *p, notify_type_t type,
                         soil_state_t state, int64_t now_ms);

#ifdef __cplusplus
}
#endif