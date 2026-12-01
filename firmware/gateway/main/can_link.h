#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * Start the CAN node, the task that reads received frames (it notes when the
 * wheel node's status frame last arrived and, with the monitor on, prints every
 * frame as a "C," line) and the task that streams the setpoint frame every
 * 20 ms: the DRIVE speed while a drive is going, 0 otherwise.
 */
void can_link_start(void);

/**
 * Stream `rpm_deci` (0.1 rpm, -1000..1000) for `ms`, then 0. Replaces a drive
 * already going. The first frame goes out at once.
 */
void can_link_drive(int16_t rpm_deci, uint32_t ms);

/** End a drive: the next setpoint, sent at once, is 0. */
void can_link_stop(void);

/** The speed in the last setpoint frame sent, 0.1 rpm. */
int16_t can_link_setpoint(void);

/** Milliseconds since the last status frame; false if none has arrived yet. */
bool can_link_status_age(uint32_t *age_ms);

/**
 * Print each received frame as one line:
 *   C,<ms>,<id>,<len>,<data hex>
 * <ms> is the gateway's uptime when the frame was taken from the queue, <id>
 * three hex digits, <data hex> two hex digits per byte (empty for len 0).
 */
void can_link_set_monitor(bool on);
bool can_link_monitor(void);
