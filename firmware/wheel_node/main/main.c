#include <stdbool.h>

#include "can_node.h"
#include "commands.h"
#include "drive.h"
#include "driver/gpio.h"
#include "encoder.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pins.h"
#include "telemetry.h"
#include "tiny_common.h"
#include "tiny_console.h"

#define BLINK_HALF_PERIOD_MS  500   // 1 Hz blink: the firmware is alive

static void led_set(bool on)
{
    gpio_set_level(LED_GPIO, LED_ACTIVE_LOW ? !on : on);
}

static void led_task(void *arg)
{
    const gpio_config_t led_cfg = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&led_cfg));

    bool on = false;
    for (;;) {
        on = !on;
        led_set(on);
        vTaskDelay(pdMS_TO_TICKS(BLINK_HALF_PERIOD_MS));
    }
}

void app_main(void)
{
    tiny_common_print_banner("wheel node");

    // The drive task reads the encoder and sends telemetry, so both start
    // first; the console last, so no command arrives before the drive exists.
    encoder_start();
    telemetry_start();
    drive_start();
    can_node_start();  // hands setpoints to the drive, so after it

    // The C3's native USB port (/dev/ttyACM0); keeps GPIO20/21 (UART0) free.
    const tiny_console_config_t console = {
        .transport = TINY_CONSOLE_USB_SERIAL_JTAG,
        .table = &wheel_commands,
        .tx_buffer = 1024,  // telemetry at 100 Hz is ~3 kB/s (rows of ~30 bytes)
        .rx_buffer = 256,
        .stack = 4096,
        .priority = 3,
    };
    ESP_ERROR_CHECK(tiny_console_start(&console));

    BaseType_t ok = xTaskCreate(led_task, "led", 2048, NULL, 1, NULL);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
