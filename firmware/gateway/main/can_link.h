#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * Start the CAN node, the task that reads received frames (it decodes the
 * wheel node's status frame and ends a DRIVE when it reports a stall), the
 * task that streams the setpoint frame every 20 ms (the DRIVE speed while a
 * drive is going, 0 otherwise) and the monitor's print task.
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

/** The counter of the last setpoint frame sent. */
uint8_t can_link_last_counter(void);

/** How the last DRIVE ended, or that one is running. */
typedef enum {
    CAN_LINK_DRIVE_NONE,     // no DRIVE since boot
    CAN_LINK_DRIVE_RUNNING,  // streaming its speed now
    CAN_LINK_DRIVE_TIME,     // its time ran out
    CAN_LINK_DRIVE_STOP,     // STOP ended it
    CAN_LINK_DRIVE_STALL,    // the wheel's status frame reported a stall
} can_link_drive_end_t;

can_link_drive_end_t can_link_drive_end(void);
const char *can_link_drive_end_name(can_link_drive_end_t end);

/** The wheel node's last status frame (STATUS_0), decoded. */
typedef struct {
    bool seen;              // false until the first one arrives
    uint32_t ms;            // gateway uptime when it arrived
    int16_t rpm_deci;       // measured speed, 0.1 rpm
    int8_t duty_pct;
    uint8_t mode;           // TINY_PROTO_STATUS_0_MODE_*_CHOICE
    bool fault_stall;
    bool fault_timeout;
    uint8_t counter;        // the wheel's own frame counter
    uint8_t setpoint_seen;  // counter of the last setpoint frame the wheel took
} can_link_wheel_t;

/** Copy of the last status frame; false if none has arrived yet. */
bool can_link_wheel(can_link_wheel_t *out);

/** Milliseconds since the last status frame; false if none has arrived yet. */
bool can_link_status_age(uint32_t *age_ms);

/**
 * Print each frame as one line, received ones as
 *   C,<ms>,<id>,<len>,<data hex>
 * and the setpoint frames the gateway sends as
 *   CT,<ms>,<id>,<len>,<data hex>
 * (a CAN controller doesn't receive its own frames). <ms> is the gateway's
 * uptime when the frame was taken from the RX queue or handed to the TX queue,
 * <id> three hex digits, <data hex> two hex digits per byte (empty for len 0).
 * A low-priority task prints them; lines it can't keep up with are dropped.
 */
void can_link_set_monitor(bool on);
bool can_link_monitor(void);

/** Monitor lines dropped since boot because the print queue was full. */
uint32_t can_link_monitor_dropped(void);
