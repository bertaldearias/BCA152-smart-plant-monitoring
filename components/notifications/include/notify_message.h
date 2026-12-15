#pragma once

#include <stddef.h>

#include "notify_event.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Format a plain-text notification message. Returns the number of
 * characters that would have been written (like snprintf).
 */
int notify_format_message(char *buf, size_t len, const notify_event_t *ev);

#ifdef __cplusplus
}
#endif