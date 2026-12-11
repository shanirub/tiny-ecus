#include "can_node.h"

#include <stdatomic.h>

#include "drive.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pins.h"
#include "tiny_can.h"
#include "tiny_proto.h"

#define CAN_BITRATE       500000
#define STATUS_PERIOD_MS  20
#define CAN_STACK         3072
// Below the drive task (6), so the control loop never waits for CAN; above the
// console (3), so a busy console can't hold back the status frames.
#define CAN_PRIORITY      5

static _Atomic uint32_t s_setpoints;
static _Atomic uint32_t s_bad_frames;
static _Atomic uint32_t s_ignored;
static _Atomic uint8_t s_setpoint_seen;

static void handle_frame(const tiny_can_frame_t *f)
{
    // The filter passes only the setpoint ID; the check stays for a test
    // build that widens the filter (E.5).
    if (f->id != TINY_PROTO_SETPOINT_0_FRAME_ID) {
        return;
    }
    // The generated unpack only rejects short frames; a receiver also checks
    // the DLC is exact (tiny_proto README).
    struct tiny_proto_setpoint_0_t sp;
    if (f->len != TINY_PROTO_SETPOINT_0_LENGTH ||
        tiny_proto_setpoint_0_unpack(&sp, f->data, f->len) != 0) {
        atomic_fetch_add(&s_bad_frames, 1);
        return;
    }
    atomic_fetch_add(&s_setpoints, 1);
    atomic_store(&s_setpoint_seen, sp.counter);
    // Out of the DBC's range (±100.0 rpm) counts as a bad frame, not a clamp:
    // a sender that gets the scale wrong shouldn't drive the wheel at all.
    if (!tiny_proto_setpoint_0_target_rpm_is_in_range(sp.target_rpm)) {
        atomic_fetch_add(&s_bad_frames, 1);
        return;
    }
    if (drive_can_setpoint(sp.target_rpm) != DRIVE_CAN_OK) {
        atomic_fetch_add(&s_ignored, 1);
    }
}

static int32_t clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void send_status(uint8_t counter)
{
    drive_snapshot_t d;
    drive_snapshot(&d);
    const struct tiny_proto_status_0_t st = {
        .rpm = (int16_t)clamp(d.rpm_milli / 100, INT16_MIN, INT16_MAX),  // 0.1 rpm
        .duty = (int8_t)(d.duty_permille / 10),                         // %, |duty| <= 100
        .mode = d.mode == TINY_MOTOR_RUN     ? TINY_PROTO_STATUS_0_MODE_RUN_CHOICE
              : d.mode == TINY_MOTOR_FAULT   ? TINY_PROTO_STATUS_0_MODE_FAULT_CHOICE
                                             : TINY_PROTO_STATUS_0_MODE_IDLE_CHOICE,
        .fault_stall = d.mode == TINY_MOTOR_FAULT,
        .fault_timeout = d.fault_timeout,
        .counter = counter,
        .setpoint_seen = atomic_load(&s_setpoint_seen),
    };
    uint8_t buf[TINY_PROTO_STATUS_0_LENGTH];
    int len = tiny_proto_status_0_pack(buf, &st, sizeof buf);
    // No wait for a TX slot: a status frame that can't go now is stale by
    // the next period anyway (counted as tx_rejected by tiny_can).
    (void)tiny_can_send(TINY_PROTO_STATUS_0_FRAME_ID, buf, (uint8_t)len, 0);
}

// One task for both directions: it waits for a frame until the next status is
// due, so setpoints are handled as they arrive and the status keeps its period.
static void can_task(void *arg)
{
    (void)arg;
    uint8_t counter = 0;
    int64_t next_us = esp_timer_get_time();
    for (;;) {
        int64_t wait_us = next_us - esp_timer_get_time();
        tiny_can_frame_t f;
        if (wait_us > 0 && tiny_can_receive(&f, (uint32_t)((wait_us + 999) / 1000))) {
            handle_frame(&f);
            continue;
        }
        if (esp_timer_get_time() >= next_us) {
            send_status(counter++);
            next_us += STATUS_PERIOD_MS * 1000;
        }
    }
}

void can_node_start(void)
{
    const tiny_can_config_t cfg = {
        .tx_gpio = CAN_TX_GPIO,
        .rx_gpio = CAN_RX_GPIO,
        .bitrate = CAN_BITRATE,
        // Level 1, below the encoder's level 3 (E.4): an encoder edge preempts
        // the TWAI handler, never the other way round.
        .intr_priority = 1,
        // Exactly the setpoint (E.4): every other frame is dropped in hardware,
        // with no interrupt. The E.5 stress build accepts every ID instead.
        .filter_id = TINY_PROTO_SETPOINT_0_FRAME_ID,
#if CONFIG_WHEEL_CAN_ACCEPT_ALL
        .filter_mask = 0,
#else
        .filter_mask = 0x7FF,
#endif
        .rx_queue_len = 8,
        .tx_queue_len = 4,
    };
    ESP_ERROR_CHECK(tiny_can_start(&cfg));
    BaseType_t ok = xTaskCreate(can_task, "can", CAN_STACK, NULL, CAN_PRIORITY, NULL);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

void can_node_get_stats(can_node_stats_t *out)
{
    out->setpoints = atomic_load(&s_setpoints);
    out->bad_frames = atomic_load(&s_bad_frames);
    out->ignored = atomic_load(&s_ignored);
    out->setpoint_seen = atomic_load(&s_setpoint_seen);
}
