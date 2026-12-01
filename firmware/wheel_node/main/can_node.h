#pragma once

#include <stdint.h>

/**
 * Start the TWAI node (500 kbit/s, filter for the setpoint frame only) and the
 * CAN task: it hands each setpoint to the drive and sends the status frame
 * every 20 ms. Call after drive_start().
 */
void can_node_start(void);

typedef struct {
    uint32_t setpoints;   // valid setpoint frames received (ID 0x100, DLC 3)
    uint32_t bad_frames;  // frames with the setpoint ID but the wrong DLC, dropped
    uint32_t ignored;     // valid setpoints the drive ignored (console run, a latch, a stall)
    uint8_t setpoint_seen;  // counter of the last valid setpoint
} can_node_stats_t;

void can_node_get_stats(can_node_stats_t *out);
