#include "can_link.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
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
// CANMON prints from its own task, below the console's 3: the two CAN tasks
// only queue the lines, so a slow UART never delays a setpoint or a status
// frame. A full queue drops the line (counted, shown by CANMON).
#define MON_QUEUE_LEN 32
#define MON_STACK     3072
#define MON_PRIORITY  2

static const char *TAG = "can_link";

typedef struct {
    uint32_t ms;
    tiny_can_frame_t frame;
    bool sent;  // sent by the gateway, else received
} mon_item_t;

static atomic_bool s_monitor;
static QueueHandle_t s_mon_queue;
static _Atomic uint32_t s_mon_dropped;

// The last status frame, decoded; inside s_wheel_lock.
static can_link_wheel_t s_wheel;
static portMUX_TYPE s_wheel_lock = portMUX_INITIALIZER_UNLOCKED;

// The drive being streamed; both fields change together, inside s_drive_lock.
static int16_t s_drive_rpm_deci;
static uint32_t s_drive_end_ms;  // uptime at which the stream drops back to 0
static portMUX_TYPE s_drive_lock = portMUX_INITIALIZER_UNLOCKED;
static can_link_drive_end_t s_drive_end = CAN_LINK_DRIVE_NONE;  // RUNNING while a DRIVE is on
static TaskHandle_t s_tx_task;
static _Atomic int16_t s_last_setpoint;  // 0.1 rpm, for STATUS
static _Atomic uint8_t s_last_counter;   // counter of the last setpoint frame sent

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

// Hand a frame to the monitor task; never waits.
static void monitor_push(const tiny_can_frame_t *f, uint32_t ms, bool sent)
{
    if (!atomic_load(&s_monitor)) {
        return;
    }
    const mon_item_t item = {.ms = ms, .frame = *f, .sent = sent};
    if (xQueueSend(s_mon_queue, &item, 0) != pdTRUE) {
        atomic_fetch_add(&s_mon_dropped, 1);
    }
}

static void monitor_task(void *arg)
{
    (void)arg;
    mon_item_t m;
    for (;;) {
        xQueueReceive(s_mon_queue, &m, portMAX_DELAY);
        char hex[2 * TINY_CAN_MAX_LEN + 1] = "";
        for (int i = 0; i < m.frame.len; i++) {
            snprintf(&hex[2 * i], 3, "%02X", m.frame.data[i]);
        }
        // One printf per line, so lines from other tasks don't cut into it.
        // At 115200 baud the UART carries about 400 such lines/s; above that
        // the queue fills and lines are dropped, the frames themselves aren't.
        printf("%s,%" PRIu32 ",%03" PRIX32 ",%u,%s\n", m.sent ? "CT" : "C", m.ms, m.frame.id,
               m.frame.len, hex);
    }
}

static void stop_drive(can_link_drive_end_t why)
{
    portENTER_CRITICAL(&s_drive_lock);
    s_drive_rpm_deci = 0;
    s_drive_end_ms = now_ms();
    s_drive_end = why;
    portEXIT_CRITICAL(&s_drive_lock);
    xTaskNotifyGive(s_tx_task);
}

// A DRIVE whose time isn't up yet. Called with s_drive_lock held.
static bool drive_running_locked(uint32_t now)
{
    // Signed difference: right across the 49-day wrap of the uptime in ms.
    return s_drive_end == CAN_LINK_DRIVE_RUNNING && (int32_t)(s_drive_end_ms - now) > 0;
}

static void handle_status(const tiny_can_frame_t *f, uint32_t now)
{
    struct tiny_proto_status_0_t st;
    if (f->len != TINY_PROTO_STATUS_0_LENGTH || tiny_proto_status_0_unpack(&st, f->data, f->len) != 0) {
        return;
    }
    portENTER_CRITICAL(&s_wheel_lock);
    s_wheel = (can_link_wheel_t){
        .seen = true,
        .ms = now,
        .rpm_deci = st.rpm,
        .duty_pct = st.duty,
        .mode = st.mode,
        .fault_stall = st.fault_stall,
        .fault_timeout = st.fault_timeout,
        .counter = st.counter,
        .setpoint_seen = st.setpoint_seen,
    };
    portEXIT_CRITICAL(&s_wheel_lock);

    // A stalled wheel ends the drive (decided 2026-12-06): the setpoint drops
    // to 0, which also clears the wheel's stall latch, and the motor moves
    // again only on the next DRIVE. Without this the wheel would ignore the
    // rest of the drive and the gateway would not know why.
    // Check and end in one locked section, so a DRIVE typed in between isn't
    // ended by this frame. A frame the wheel sent before it took the 0 can
    // still end a DRIVE sent within ~20 ms of the stop; typed commands can't
    // be that fast.
    if (!st.fault_stall) {
        return;
    }
    portENTER_CRITICAL(&s_drive_lock);
    bool running = drive_running_locked(now);
    if (running) {
        s_drive_rpm_deci = 0;
        s_drive_end_ms = now;
        s_drive_end = CAN_LINK_DRIVE_STALL;
    }
    portEXIT_CRITICAL(&s_drive_lock);
    if (running) {
        xTaskNotifyGive(s_tx_task);
        ESP_LOGW(TAG, "wheel stalled: drive ended");
    }
}

static void rx_task(void *arg)
{
    (void)arg;
    tiny_can_frame_t f;
    for (;;) {
        if (!tiny_can_receive(&f, 1000)) {
            continue;
        }
        uint32_t now = now_ms();
        if (f.id == TINY_PROTO_STATUS_0_FRAME_ID) {
            handle_status(&f, now);
        }
        monitor_push(&f, now, false);
    }
}

// The speed to send now: the drive's, until its end time, then 0.
static int16_t current_setpoint(void)
{
    uint32_t now = now_ms();
    portENTER_CRITICAL(&s_drive_lock);
    int16_t rpm = drive_running_locked(now) ? s_drive_rpm_deci : 0;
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
        if (tiny_can_send(TINY_PROTO_SETPOINT_0_FRAME_ID, buf, (uint8_t)len, 0) == ESP_OK) {
            tiny_can_frame_t f = {.id = TINY_PROTO_SETPOINT_0_FRAME_ID, .len = (uint8_t)len};
            memcpy(f.data, buf, (size_t)len);
            monitor_push(&f, now_ms(), true);
        }
        atomic_store(&s_last_setpoint, sp.target_rpm);
        atomic_store(&s_last_counter, counter);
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
    s_drive_end = CAN_LINK_DRIVE_RUNNING;
    portEXIT_CRITICAL(&s_drive_lock);
    xTaskNotifyGive(s_tx_task);
}

void can_link_stop(void)
{
    stop_drive(CAN_LINK_DRIVE_STOP);
}

can_link_drive_end_t can_link_drive_end(void)
{
    uint32_t now = now_ms();
    portENTER_CRITICAL(&s_drive_lock);
    can_link_drive_end_t end = s_drive_end;
    if (end == CAN_LINK_DRIVE_RUNNING && !drive_running_locked(now)) {
        end = CAN_LINK_DRIVE_TIME;
    }
    portEXIT_CRITICAL(&s_drive_lock);
    return end;
}

const char *can_link_drive_end_name(can_link_drive_end_t end)
{
    switch (end) {
    case CAN_LINK_DRIVE_NONE: return "none";
    case CAN_LINK_DRIVE_RUNNING: return "running";
    case CAN_LINK_DRIVE_TIME: return "time";
    case CAN_LINK_DRIVE_STOP: return "stop";
    case CAN_LINK_DRIVE_STALL: return "stall";
    }
    return "?";
}

bool can_link_wheel(can_link_wheel_t *out)
{
    portENTER_CRITICAL(&s_wheel_lock);
    *out = s_wheel;
    portEXIT_CRITICAL(&s_wheel_lock);
    return out->seen;
}

uint8_t can_link_last_counter(void)
{
    return atomic_load(&s_last_counter);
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
    s_mon_queue = xQueueCreate(MON_QUEUE_LEN, sizeof(mon_item_t));
    ESP_ERROR_CHECK(s_mon_queue != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    BaseType_t ok = xTaskCreate(monitor_task, "canmon", MON_STACK, NULL, MON_PRIORITY, NULL);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ok = xTaskCreate(rx_task, "can_rx", RX_STACK, NULL, RX_PRIORITY, NULL);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ok = xTaskCreate(tx_task, "can_tx", TX_STACK, NULL, TX_PRIORITY, &s_tx_task);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

bool can_link_status_age(uint32_t *age_ms)
{
    can_link_wheel_t w;
    if (!can_link_wheel(&w)) {
        return false;
    }
    // The stored time is read before the clock: if rx_task stored a newer time
    // after a clock read, the unsigned difference would wrap to about 4.29e9.
    *age_ms = now_ms() - w.ms;  // unsigned: right across the 49-day wrap
    return true;
}

uint32_t can_link_monitor_dropped(void)
{
    return atomic_load(&s_mon_dropped);
}

void can_link_set_monitor(bool on)
{
    atomic_store(&s_monitor, on);
}

bool can_link_monitor(void)
{
    return atomic_load(&s_monitor);
}
