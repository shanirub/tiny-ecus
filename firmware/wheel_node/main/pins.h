#pragma once

// Wheel node pin map (ESP32-C3 Super Mini): every GPIO the firmware uses is
// defined here and nowhere else. The reasons behind each choice are in the
// Phase 1 plan's pin map (.planning/can-rc-car/phase-1-one-wheel-node.md,
// re-mapped 2026-10-22). Rule from there: driver inputs only on pins with no
// pull at reset; pins with a reset pull-up go to inputs.

#include "driver/gpio.h"

// Onboard status LED, active-low (verified 2026-10-17).
#define LED_GPIO          GPIO_NUM_8
#define LED_ACTIVE_LOW    1

// Encoder channels, interrupt inputs. Both have the C3's pull-up on at reset,
// harmless on inputs the encoder drives. GPIO20 is UART0 RX, free because the
// console is on USB.
#define ENC_A_GPIO        GPIO_NUM_6
#define ENC_B_GPIO        GPIO_NUM_20

// DRV8833 module, driven by drive.c: no pull at reset, so the module's
// pull-downs keep the motor off until the firmware drives them.
#define MOTOR_IN1_GPIO    GPIO_NUM_5   // module AIN1 (PWM)
#define MOTOR_IN2_GPIO    GPIO_NUM_7   // module AIN2 (PWM)
#define MOTOR_STBY_GPIO   GPIO_NUM_10  // module STBY: low = driver asleep

// Measurement probe (PROBE ON): high while the encoder interrupt handler runs,
// for the logic analyzer (Phase 1 D.4). Borrows GPIO1, reserved for the corner
// LED in Phase 4. No pull at reset; driven only while the probe is on.
#define ISR_PROBE_GPIO    GPIO_NUM_1

// CAN, to the SN65HVD230 adapter's TX (CTX) and RX (CRX) pins (Phase 2 pin
// map). No pull at reset; the B.4 boot capture showed TX recessive through a
// reset without a pull-up (2026-11-05).
#define CAN_TX_GPIO       GPIO_NUM_4
#define CAN_RX_GPIO       GPIO_NUM_3

// Reserved, not defined until their code exists:
//   GPIO0      battery ADC (Phase 5)
//   GPIO1      corner LED (Phase 4); the probe above until then
