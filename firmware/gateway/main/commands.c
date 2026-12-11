#include "commands.h"

#include <inttypes.h>
#include <stdio.h>

#include "can_link.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tiny_can.h"
#include "tiny_proto.h"

static bool cmd_status(int argc, char *argv[], char *reply, size_t size)
{
    (void)argc;
    (void)argv;
    tiny_can_stats_t st;
    tiny_can_get_stats(&st);
    char age[16] = "none";
    uint32_t age_ms;
    if (can_link_status_age(&age_ms)) {
        snprintf(age, sizeof age, "%" PRIu32, age_ms);
    }
    // Handlers run in the console task, so NULL is that task: the least free stack
    // it has had since boot, in bytes on ESP-IDF (FreeRTOS counts in words elsewhere).
    unsigned stack_free = (unsigned)uxTaskGetStackHighWaterMark(NULL);
    snprintf(reply, size, "up_ms=%llu ver=%s heap=%lu can=%s status_age_ms=%s drive=%d canmon=%s console_stack_free=%u",
             (unsigned long long)(esp_timer_get_time() / 1000),
             esp_app_get_description()->version,
             (unsigned long)esp_get_free_heap_size(),
             tiny_can_state_name(st.state), age, can_link_setpoint() / 10,  // DRIVE takes whole rpm
             can_link_monitor() ? "on" : "off", stack_free);
    return true;
}

static bool cmd_can(int argc, char *argv[], char *reply, size_t size)
{
    (void)argc;
    (void)argv;
    tiny_can_stats_t st;
    tiny_can_get_stats(&st);
    snprintf(reply, size,
             "state=%s tec=%u rec=%u tx_ok=%" PRIu32 " tx_failed=%" PRIu32 " tx_rejected=%" PRIu32
             " rx=%" PRIu32 " rx_dropped=%" PRIu32 " bus_errors=%" PRIu32 " bus_off=%" PRIu32,
             tiny_can_state_name(st.state), st.tec, st.rec, st.tx_ok, st.tx_failed, st.tx_rejected,
             st.rx, st.rx_dropped, st.bus_errors, st.bus_off);
    return true;
}

static bool cmd_canmon(int argc, char *argv[], char *reply, size_t size)
{
    (void)argc;
    if (tiny_cmd_equals(argv[1], "ON")) {
        can_link_set_monitor(true);
    } else if (tiny_cmd_equals(argv[1], "OFF")) {
        can_link_set_monitor(false);
    } else {
        snprintf(reply, size, "usage: CANMON ON|OFF");
        return false;
    }
    snprintf(reply, size, "canmon %s dropped=%" PRIu32, can_link_monitor() ? "on" : "off",
             can_link_monitor_dropped());
    return true;
}

static const char *wheel_mode_name(uint8_t mode)
{
    switch (mode) {
    case TINY_PROTO_STATUS_0_MODE_IDLE_CHOICE: return "idle";
    case TINY_PROTO_STATUS_0_MODE_RUN_CHOICE: return "run";
    case TINY_PROTO_STATUS_0_MODE_FAULT_CHOICE: return "fault";
    }
    return "?";
}

static bool cmd_wheel(int argc, char *argv[], char *reply, size_t size)
{
    (void)argc;
    (void)argv;
    can_link_wheel_t w;
    bool seen = can_link_wheel(&w);
    uint32_t age_ms = 0;
    seen = seen && can_link_status_age(&age_ms);
    const char *end = can_link_drive_end_name(can_link_drive_end());
    int drive = can_link_setpoint() / 10;
    if (!seen) {
        snprintf(reply, size, "status=none drive=%d drive_end=%s", drive, end);
        return true;
    }
    // 0.1 rpm as a decimal without floats; the sign separately, so -0.5 keeps it.
    int rpm = w.rpm_deci < 0 ? -w.rpm_deci : w.rpm_deci;
    // Worst case about 125 characters, within the 187 a reply can carry.
    snprintf(reply, size,
             "mode=%s rpm=%s%d.%d duty=%d stall=%d timeout=%d age_ms=%" PRIu32
             " sp_seen=%u sp_sent=%u drive=%d drive_end=%s",
             wheel_mode_name(w.mode), w.rpm_deci < 0 ? "-" : "", rpm / 10, rpm % 10, w.duty_pct,
             w.fault_stall, w.fault_timeout, age_ms, w.setpoint_seen, can_link_last_counter(),
             drive, end);
    return true;
}

#define DRIVE_MAX_RPM      100  // the setpoint frame's range (tiny_proto.dbc), about the wheel's top speed
#define DRIVE_DEFAULT_S    5
#define DRIVE_MAX_S        30

static bool cmd_drive(int argc, char *argv[], char *reply, size_t size)
{
    long rpm;
    long seconds = DRIVE_DEFAULT_S;
    if (!tiny_cmd_parse_long(argv[1], -DRIVE_MAX_RPM, DRIVE_MAX_RPM, &rpm) ||
        (argc == 3 && !tiny_cmd_parse_long(argv[2], 1, DRIVE_MAX_S, &seconds))) {
        snprintf(reply, size, "usage: DRIVE <-%d..%d> [1..%d s]", DRIVE_MAX_RPM, DRIVE_MAX_RPM, DRIVE_MAX_S);
        return false;
    }
    can_link_drive((int16_t)(rpm * 10), (uint32_t)seconds * 1000);
    snprintf(reply, size, "drive=%ld rpm for %ld s", rpm, seconds);
    return true;
}

static bool cmd_stop(int argc, char *argv[], char *reply, size_t size)
{
    (void)argc;
    (void)argv;
    can_link_stop();
    snprintf(reply, size, "setpoint 0");
    return true;
}

static const tiny_cmd_t s_cmds[] = {
    {"STATUS", "STATUS", "uptime, firmware version, free heap, CAN state, ms since the last wheel status frame, setpoint being sent (rpm), monitor state, least free console stack (bytes)",
     0, 0, cmd_status},
    {"CAN", "CAN", "CAN state, TEC/REC, frames sent/failed/rejected, received/dropped, bus errors, bus-off count",
     0, 0, cmd_can},
    {"DRIVE", "DRIVE <-100..100> [seconds]", "stream a wheel speed setpoint (rpm) every 20 ms, default 5 s, max 30, then 0; a new DRIVE replaces the old",
     1, 2, cmd_drive},
    {"STOP", "STOP", "end a DRIVE: setpoint 0 at once (stops CAN runs; a run started on the wheel's console ignores CAN)",
     0, 0, cmd_stop},
    {"WHEEL", "WHEEL", "the wheel's last status frame: mode, rpm, duty %, faults, its age; setpoint counters seen/sent; drive (rpm) and how it ended",
     0, 0, cmd_wheel},
    {"CANMON", "CANMON ON|OFF", "print frames as C,<ms>,<id>,<len>,<data hex> (received) and CT,... (sent); reply counts lines dropped",
     1, 1, cmd_canmon},
};

const tiny_cmd_table_t gateway_commands = {s_cmds, sizeof s_cmds / sizeof s_cmds[0]};
