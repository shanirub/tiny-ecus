#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "tiny_motor.h"

/**
 * Configure the motor driver pins (driver asleep, inputs low) and start the
 * 100 Hz drive loop, which also sends the telemetry rows. Call once at
 * startup, after encoder_start() and telemetry_start().
 */
void drive_start(void);

/**
 * Start a timed run at `duty_pct` percent (-100..100, capped to the duty cap),
 * for `seconds`, then ramp to a stop. Sets `*run_pct` to the duty it will run
 * at, after the cap. Returns false while a stall fault is latched. Takes effect
 * at the next control period (within 10 ms). Like every console run, it holds
 * CAN runs off until a 0 setpoint arrives after it (see drive_can_setpoint).
 */
bool drive_run(int32_t duty_pct, uint32_t seconds, int32_t *run_pct);

/**
 * Start a timed speed-controlled run at `rpm` wheel rpm (signed like the duty),
 * for `seconds`, then ramp to a stop. The PI controller sets the duty every
 * period; the duty cap, slew, stall trip and timeout still apply. Sent during
 * a SPEED run, it changes the setpoint and restarts the timer without
 * resetting the controller. Returns false while a stall fault is latched.
 * Holds CAN runs off like drive_run().
 */
bool drive_speed(int32_t rpm, uint32_t seconds);

typedef enum {
    DRIVE_CAN_OK,       // applied (a run started, changed or stopped, or re-armed)
    DRIVE_CAN_LOCAL,    // ignored: a console run is going and has priority
    DRIVE_CAN_TIMEOUT,  // ignored: fault_timeout is latched until a 0 setpoint
    DRIVE_CAN_HELD,     // ignored: after a console run or STOP, CAN runs wait for a 0 setpoint
    DRIVE_CAN_STALL,    // ignored: a stall fault is latched (a 0 setpoint clears one from a CAN run)
} drive_can_result_t;

/**
 * Apply one CAN setpoint, in 0.1 rpm. Non-zero starts or continues a speed run
 * that ends CAN_RUN_STEPS periods (100 ms) after the last setpoint; if it ends
 * that way, fault_timeout latches. 0 stops a CAN run at once (coast) and clears
 * fault_timeout and the console's hold. Every setpoint is ignored while a
 * console run is going; after it ends (or after the console's STOP) non-zero
 * setpoints are ignored until a 0 arrives, so a DRIVE still streaming can't
 * restart the wheel by itself.
 */
drive_can_result_t drive_can_setpoint(int32_t rpm_deci);

typedef struct {
    tiny_motor_mode_t mode;
    int32_t duty_permille;  // output duty, signed
    int32_t rpm_milli;      // speed measured in the last period
    bool fault_timeout;     // latched: a CAN run lost its setpoints
    bool can_run;           // the run going was started over CAN
    bool can_hold;          // after a console run or STOP: CAN runs wait for a 0 setpoint
} drive_snapshot_t;

/** A consistent copy of the drive state, for the status frame and STATUS. */
void drive_snapshot(drive_snapshot_t *out);

/**
 * Stop at once (coast, driver asleep) and clear a stall fault. Also holds CAN
 * runs off until the gateway sends a 0 setpoint, so a DRIVE still streaming
 * can't restart the wheel. fault_timeout stays; only a 0 setpoint clears it.
 */
void drive_stop(void);

/**
 * Select the PWM decay mode for the next runs (slow at boot). Refused (returns
 * false) while a run is going, so the pin mapping never changes mid-run.
 */
bool drive_set_decay(tiny_motor_decay_t decay);

typedef enum {
    DRIVE_GAIN_KP,  // permille duty per rpm of error
    DRIVE_GAIN_KI,  // permille duty per rpm of error per second
    DRIVE_GAIN_FF,  // feedforward, permille duty per rpm of setpoint
} drive_gain_t;

/** Change one controller gain; takes effect at the next period, also mid-run. */
void drive_set_gain(drive_gain_t gain, float value);

/** The current controller gains. */
void drive_gains(float *kp, float *ki, float *ff);

/** Current mode, output duty in percent and decay mode. */
void drive_status(tiny_motor_mode_t *mode, int32_t *duty_pct, tiny_motor_decay_t *decay);
