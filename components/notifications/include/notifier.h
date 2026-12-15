#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "notify_event.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Create the event queue and start the notification task. */
esp_err_t notifier_init(void);

/**
 * Apply the notification policy and, if allowed, queue the event.
 * Never blocks. Call from a single task only (the monitoring task).
 * Returns true if the event was queued.
 */
bool notifier_post(const notify_event_t *ev);

#ifdef __cplusplus
}
#endif