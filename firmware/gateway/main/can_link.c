#include "can_link.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>

#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tiny_can.h"
#include "tiny_proto.h"

// ESP32-CAM: GPIO14 has a weak pull-up at reset, so TX idles recessive while
// the chip boots (findings.md, 2026-11-04; boot capture 2026-11-29: no edge
// on TX through reset and boot).
#define CAN_TX_GPIO   14
#define CAN_RX_GPIO   13
#define CAN_BITRATE   500000

#define RX_STACK      3072
#define RX_PRIORITY   6
// The setpoint stream (Phase 2 D.2, E.6): every 20 ms, and the wheel node
// stops 100 ms after the last one. Above the RX task, so a CANMON flood that
// slows RX down can't delay the setpoints.
#define TX_PERIOD_MS  20
#define TX_STACK      3072
#define TX_PRIORITY   7

static atomic_bool s_monitor;
static atomic_bool s_status_seen;
static _Atomic uint32_t s_status_ms;  // uptime of the last status frame (32 bit: native atomics)

// The drive being streamed; both fields change together, inside s_drive_lock.
static int16_t s_drive_rpm_deci;
static uint32_t s_drive_end_ms;  // uptime at which the stream drops back to 0
static portMUX_TYPE s_drive_lock = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t s_tx_task;
static _Atomic int16_t s_last_setpoint;  // 0.1 rpm, for STATUS

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void print_frame(const tiny_can_frame_t *f)
{
    char hex[2 * TINY_CAN_MAX_LEN + 1] = "";
    for (int i = 0; i < f->len; i++) {
        snprintf(&hex[2 * i], 3, "%02X", f->data[i]);
    }
    // One printf per line, so lines from other tasks don't cut into it.
    printf("C,%" PRIu32 ",%03" PRIX32 ",%u,%s\n", now_ms(), f->id, f->len, hex);
}

static void rx_task(void *arg)
{
    (void)arg;
    tiny_can_frame_t f;
    for (;;) {
        if (!tiny_can_receive(&f, 1000)) {
            continue;
        }
        if (f.id == TINY_PROTO_STATUS_0_FRAME_ID) {
            atomic_store(&s_status_ms, now_ms());
            atomic_store(&s_status_seen, true);
        }
        // printf blocks while the UART's TX buffer is full: above about 400
        // frames/s (one ~28-byte line each at 115200 baud) the monitor slows
        // this task down, frames wait in the RX queue and, once it's full,
        // are lost (counted as rx_dropped). That includes status frames, so
        // status_age_ms then runs late or a status frame goes missing. Fine
        // for a diagnostic; keep CANMON off for E.5 and the F timing checks.
        if (atomic_load(&s_monitor)) {
            print_frame(&f);
        }
    }
}

// The speed to send now: the drive's, until its end time, then 0.
static int16_t current_setpoint(void)
{
    uint32_t now = now_ms();
    portENTER_CRITICAL(&s_drive_lock);
    // Signed difference: right across the 49-day wrap of the uptime in ms.
    int16_t rpm = (int32_t)(s_drive_end_ms - now) > 0 ? s_drive_rpm_deci : 0;
    portEXIT_CRITICAL(&s_drive_lock);
    return rpm;
}

static void tx_task(void *arg)
{
    (void)arg;
    uint8_t counter = 0;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        const struct tiny_proto_setpoint_0_t sp = {
            .target_rpm = current_setpoint(),
            .counter = counter,
        };
        uint8_t buf[TINY_PROTO_SETPOINT_0_LENGTH];
        int len = tiny_proto_setpoint_0_pack(buf, &sp, sizeof buf);
        // No wait for a TX slot: the next frame follows in 20 ms (tiny_can
        // counts a rejected one as tx_rejected).
        (void)tiny_can_send(TINY_PROTO_SETPOINT_0_FRAME_ID, buf, (uint8_t)len, 0);
        atomic_store(&s_last_setpoint, sp.target_rpm);
        counter++;
        // Sleep to the next period, or less when DRIVE or STOP wakes the task
        // to send their first frame at once. The period then restarts from
        // that frame, so the gap to the next one stays 20 ms.
        TickType_t period = pdMS_TO_TICKS(TX_PERIOD_MS);
        TickType_t elapsed = xTaskGetTickCount() - last_wake;
        if (ulTaskNotifyTake(pdTRUE, elapsed < period ? period - elapsed : 0) > 0) {
            last_wake = xTaskGetTickCount();
        } else {
            last_wake += period;
        }
    }
}

void can_link_drive(int16_t rpm_deci, uint32_t ms)
{
    portENTER_CRITICAL(&s_drive_lock);
    s_drive_rpm_deci = rpm_deci;
    s_drive_end_ms = now_ms() + ms;
    portEXIT_CRITICAL(&s_drive_lock);
    xTaskNotifyGive(s_tx_task);
}

void can_link_stop(void)
{
    portENTER_CRITICAL(&s_drive_lock);
    s_drive_rpm_deci = 0;
    s_drive_end_ms = now_ms();
    portEXIT_CRITICAL(&s_drive_lock);
    xTaskNotifyGive(s_tx_task);
}

int16_t can_link_setpoint(void)
{
    return atomic_load(&s_last_setpoint);
}

void can_link_start(void)
{
    const tiny_can_config_t cfg = {
        .tx_gpio = CAN_TX_GPIO,
        .rx_gpio = CAN_RX_GPIO,
        .bitrate = CAN_BITRATE,
        .intr_priority = 1,
        .filter_mask = 0,  // every standard ID, so the monitor shows the whole bus
        .rx_queue_len = 32,
        .tx_queue_len = 16,
    };
    ESP_ERROR_CHECK(tiny_can_start(&cfg));
    BaseType_t ok = xTaskCreate(rx_task, "can_rx", RX_STACK, NULL, RX_PRIORITY, NULL);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ok = xTaskCreate(tx_task, "can_tx", TX_STACK, NULL, TX_PRIORITY, &s_tx_task);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

bool can_link_status_age(uint32_t *age_ms)
{
    if (!atomic_load(&s_status_seen)) {
        return false;
    }
    // Load the stored time before reading the clock: C doesn't order the two
    // operands of '-', and if rx_task stored a newer time between a clock read
    // and the load, the unsigned difference would wrap to about 4.29e9.
    uint32_t last = atomic_load(&s_status_ms);
    *age_ms = now_ms() - last;  // unsigned: right across the 49-day wrap

    return true;
}

void can_link_set_monitor(bool on)
{
    atomic_store(&s_monitor, on);
}

bool can_link_monitor(void)
{
    return atomic_load(&s_monitor);
}
