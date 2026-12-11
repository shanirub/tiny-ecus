# Findings & Decisions

## Requirements
From `docs/can-rc-car-project-overview.md`:
- Four wheel nodes drive together smoothly, with no twitching or veering from timing mismatches.
- Each wheel knows its actual speed (encoder feedback), not just the commanded one.
- Blinkers and lights at all four corners stay in sync.
- Fail-safe: if a node or the remote link goes silent, the car stops on its own.
- Battery protection: the car stops before the battery runs too low.
- The camera streams video over WiFi, separate from control traffic. The ESP32-CAM's exact role was open; it is now decided as the gateway.
- Principles: learning over importance, skid-steer only, safety enforced in hardware first, phased development, not a race car.

## Research Findings
Hardware (from `docs/can-rc-car-parts-list-final.md`):
- **Motors:** TT encoder motor, 3–12 V, 0.82 A stall (listing figure; contradicted by measurement, see Encoder motor specs below), 1:90 gearing, Hall A/B encoder powered from 3.3 V.
- **Drivers:** DRV8833, one per wheel node. Its motor supply range is 2.7–10.8 V (TI datasheet, checked 2026-10-21), and 2S full charge is 8.4 V, so it is within range.
- **Power:** 2S 18650 with PCM (3 A continuous, no balancing), 8.4 V charger board, MP1584EN buck to 5 V, 3 A mini blade main fuse with 5 A as fallback, KCD11 switch.
- **Nodes:** four ESP32-C3 Super Mini, five CAN transceiver adapters (SN65HVD230), one ESP32-CAM with expansion board.
- **Tools:** multimeter, logic analyzer (PulseView), Raspberry Pi 3B+ as an optional sniffer.

Technical notes (from general knowledge, verify when relevant):
- The ESP32-C3 has native USB-Serial-JTAG. On the ESP32-CAM, UART0 goes through the expansion board's USB-UART and is shared with boot logs.
- TWAI pins route through the GPIO matrix, so any free GPIO can be used. On the ESP32-CAM, candidate free pins are the SD-card pins (GPIO 2, 4, 12, 13, 14, 15) when no SD card is used. GPIO12 and GPIO2 are strapping pins, and GPIO4 drives the flash LED.

### Phase 0 discovery (2026-09-28)
- **Upstream ESP-IDF releases** (`gh release list -R espressif/esp-idf`): v6.1 is "Latest" (2026-08-27). Maintenance lines: v6.0.3 (2026-09-02), v5.5.5 (2026-07-17), v5.3.6, v5.2.8.
- **This desktop:** `~/esp/esp-idf-v5.5.5` (stable), and `~/esp/esp-idf` (a `master` dev checkout at v6.1-dev-5253; do not use for the project). Tools are in `~/.espressif` for Xtensa and RISC-V, with Python envs for idf5.5 and idf6.2 on Python 3.14 (idf6.1 added by item A; the idf6.2 env belongs to the master checkout). `idf.py` is not on PATH by default, so `export.sh` must be sourced.
- **Host tools present:** docker, podman, pulseview, sigrok-cli. The user is in the `dialout` group. picocom and minicom are not installed; `idf.py monitor` is enough.
- **esp32-camera component** (v2.1.8, 2026-09-25) declares `idf: ">=5.1"` with no upper bound. The dependency constraint is fine for 6.x, but runtime compatibility is not proven until Phase 7.

- **TWAI drivers** (checked in the local v5.5.5 source and in upstream v6.1 via the GitHub API):
  - Both versions ship two drivers. The legacy `driver/twai.h` (blocking `twai_receive`, `twai_read_alerts`) and the new `esp_driver_twai` (`esp_twai.h` + `esp_twai_onchip.h`). The new driver is event-driven: `on_rx_done`, `on_state_change` and `on_error` callbacks, with `twai_node_receive_from_isr` only inside `on_rx_done`, and no blocking receive API. Source: the v5.5 migration guide, `docs/en/migration-guides/release-5.x/5.5/peripherals.rst`.
  - The new driver was introduced in 5.5. Its public function set is identical in 6.1. 6.1 only adds `enable_scheduled_tx` (a hardware-dependent TX at a trigger time, not yet checked for ESP32/C3) and `tx_queue_priority`.
  - The legacy driver is still available in 5.5 with no compile warning. In 6.1 it emits `#warning "The legacy TWAI driver is deprecated"`. The two drivers must not be mixed.
  - Both versions support RX frame timestamps (`timestamp_resolution_hz`), which is relevant to Phase 4 clock sync.
- **GitHub Actions** (docs.github.com, product-billing/github-actions): "free for self-hosted runners and for public repositories that use standard GitHub-hosted runners." Larger runners are always billed. Artifact storage counts against the account's plan quota, and cache storage above 10 GB per repo is billed. So: standard runners only, and don't upload build artifacts.

- **IDF v6.x install methods** (from `~/esp/esp-idf-v6.1/docs/en/get-started/`): the default since v6.0 is **EIM** (ESP-IDF Installation Manager, available from an Espressif DNF repo). `git clone` + `install.sh` is still documented as "legacy" in `linux-macos-setup-legacy.rst`, with no removal notice. We use the legacy route, which matches the existing installs on this desktop. The legacy RPM prerequisites line is `git wget flex bison gperf python3 cmake ninja-build ccache dfu-util libusbx`; the doc says `yum` / CentOS, and on Fedora the same packages install with `dnf`.
- **Shell convention on this desktop:** `~/.zshrc:120` has `alias idf55='. ~/esp/esp-idf-v5.5.5/export.sh'`, so the new alias follows it as `idf61`.

### Encoder motor specs (2026-10-11, from the user's AliExpress listing)
- Listing text: "TT encoder motor, 12PPR hall encoder, high torque 1:90 gearbox, metal shaft dc geared motor, dc 3-12v". Manufacturer: Kongxiang Lab Tech ("Nulllab").
- Not stated in the listing: the voltage at which the 0.82 A stall current applies, the encoder supply range, the output type (push-pull or open-collector) and the cable pinout.
- A web search found no Nulllab datasheet. Similar TT encoder motors (DFRobot FIT0450) have conflicting PPR figures and a wrong pinout on their wiki, so measure rather than trust listings.
- Expected resolution, if "12 PPR" means pulses per motor-shaft revolution per channel:
  - 12 × 90 = 1080 rising edges on channel A per output-shaft revolution.
  - 4320 counts per output revolution with 4× quadrature decoding (both edges on both channels).
  - Phase 1 firmware measures this (optional no-firmware hand count in F.4). If the result is 12 or 48, the PPR is quoted at the output shaft instead.
  - **Measured 2026-10-16 (F.4, spare motor):** one full hand turn of the encoder magnet disc (motor shaft) = 47 counts in PulseView's Gray code decoder, i.e. 48 within hand-positioning error. So 12 PPR is per motor-shaft revolution, as assumed: 48 counts per motor revolution in 4× decoding. The 4320 per output revolution still depends on the 1:90 ratio, which Phase 1 firmware confirms. Confirmed by firmware 2026-10-29 (C.3): exactly 480 for 10 disc turns, and 43 858 for 10 hand turns of the wheel (4386 per turn, +1.5 %; taken as hand-positioning error, a real ratio of ~1:91.4 not ruled out).
  - Capture: `docs/images/f4 encoder quadrature pulseview.webp` (PulseView, 1 MHz, D0 = A, D1 = B, Gray code decoder). It shows the end of that turn, count 12 → 47, with the phase cycling 1 → 2 → 3 → 0 (the decoder prints the Gray state as a binary step number). The uneven pulse widths come from turning by hand, not from the encoder. Read off the traces as (A, B) (2026-10-25): 10 → 11 → 01 → 00 → 10, i.e. A leads B in that turn's direction; PulseView's phase number treats B as the high bit (phase 1 = A only, 2 = both, 3 = B only). Which direction is "forward" is still open (Phase 1 D.4).
  - Encoder supply current at 3.3 V: 3 mA. Outputs are push-pull or internally pulled up: clean square waves with no external pull-ups. Multimeter: high 3.28 V, low 0 V on both A and B, comfortably inside the C3 input thresholds (≈ 2.5 V / 0.8 V at 3.3 V, recalled from the datasheet).
- Stall current at a given voltage: estimate it from the winding resistance, I ≈ V / R (F.2).
- Sound (2026-10-14, 2 motors): gearbox whine with a periodic "wow-wow", the same on both motors, so a trait of this gearbox, not a fault. Source gear stage not identified. Phase 1: expect a small periodic speed ripple in the encoder data (possibly once per output turn); don't mistake it for a firmware or controller bug.
- Measured (2026-10-14): R ≈ 3.0 Ω and 3.1 Ω on the first two motors (3.2 / 3.3 Ω read, 0.2 Ω leads). Stall ≈ 2.0 A at 6 V, ≈ 2.8 A at 8.4 V; 4 motors stalled ≈ 11 A. The listing's 0.82 A doesn't fit V/R at any listed voltage. No-load at 6 V ≈ 0.1 A on all 5 (2026-10-14/15). Caveats: R measured on two motors only; an ohmmeter's tiny test current can overstate brush resistance, so the real stall current may be somewhat higher.

### Encoder connector pinout (F.3, 2026-10-14)
- Encoder PCB silkscreen "HallEncoder"; pins left to right: `+  GND  A  B  V  -`.
- `+`/`-` (outer pins) are the motor terminals M+/M−; confirmed by ohmmeter (they read the ~3 Ω winding). `V`/`GND` are the encoder supply and `A`/`B` the quadrature outputs (inferred from the silkscreen; confirmed by F.4 on 2026-10-16). The motor power and the encoder share the one 6-pin cable.
- Cable colors (2026-10-15, read visually at the PCB connector on all 5 motors; identical on every motor):

  | Pin | Function | Color |
  |-----|----------|-------|
  | `+` | motor M+ | red (outer) |
  | `GND` | encoder ground | yellow |
  | `A` | encoder channel A | green |
  | `B` | encoder channel B | blue |
  | `V` | encoder supply | red (inner, second red) |
  | `-` | motor M− | black (outer) |
- Two red wires: `+` (motor, outer) and `V` (encoder supply, inner). Never pick by color alone; feeding motor voltage into `V` would likely kill the Hall sensors.
- The encoder has its own supply (`V`/`GND`) because the Hall sensors are active ICs that need a steady logic supply, while the motor terminals see a PWM-chopped voltage whose polarity reverses with direction. Powering `V` at 3.3 V also sets the output high level (if push-pull) to the C3's logic level. Encoder `GND` must be common with the node's ground.
- The cable's far end is individual female Dupont housings; male-to-male jumpers in them give clip-able test points.

### CAN adapter termination (E.2, 2026-10-14)
- All 5 SN65HVD230 adapters measure 118–120 Ω between CANH and CANL, so each has a 120 Ω terminator fitted.
- A correct bus has exactly 2 terminators, about 60 Ω total. All 5 together would be about 24 Ω, which overloads the transceiver drivers and shrinks the differential signal.
- These boards have no termination jumper and no solder bridge on the back.
- The front 2-pin header connects directly to CANH and CANL (checked by continuity). It is a second bus connector, useful for daisy-chaining the harness, and is not related to termination.
- So the terminator is a fixed SMD resistor. Located from `docs/images/can adaptor front.webp`: the part marked "121" on the front, bottom edge, next to the "120R" silkscreen label. In Phase 3, confirm its ends read about 120 Ω, then lift one end on the 3 non-end adapters.

### Old car (F.1 teardown, 2026-10-14)
- Photos: `docs/images/before teardown up.webp` (top) and `docs/images/before teardown bottom.webp` (bottom).
- Drive board: Keyes L298N V2 with screw terminals and an onboard buck. Removed.
- Motors: 4 yellow TT motors; the two on each side appear wired in parallel through the centre hole. Per-terminal polarity and suppression caps aren't visible in the photos.
- Fit concern (rough estimate from the bottom photo, scaled from a ~70 mm TT motor): about 10 mm between each motor's back end and the next motor's gearbox. The encoder motors are longer at that end. Resolved 2026-10-14 (F.5): the encoder motors fit with about 1 mm to spare and don't rub.
- Still on the chassis: the old MCU-with-camera board and its BT antenna.

### 2-deck chassis (2026-10-15)
- Photo: `docs/images/2-deck chassis before teardown.webp` (from an earlier, unrelated car project; none of its parts are reused).
- Common 2-deck acrylic 4WD kit: wider than the first chassis, many holes and slots, four brass standoffs for an upper plate. Motors mount with acrylic T-brackets through deck slots; front and rear motors face each other, gearboxes outward.
- Plan: mount it flipped, motors underneath and the whole top for electronics; ground clearance rises by roughly 20 mm (estimate).
- Fit risk: the middle gap between motor ends is roughly 12 mm from the photo (scale estimate); measure it with the encoder and connector in mind (F.5).

### Wiring research (2026-10-15, web; secondary sources unless noted)
- **WAGO 221-415:** 0.2–4 mm² solid/stranded, 0.14–4 mm² fine-stranded (24–12 AWG), strip 11 mm (element14 / datasheet mirror). Typical Dupont jumpers (26–28 AWG) are below that range.
- **Wire current (practical, short runs in a small vehicle):** sources disagree because they mix "chassis wiring" and "power transmission" tables. Conservative working figures: 26 AWG ≈ 1 A, 24 AWG ≈ 2 A (jumper listings), 22 AWG ≈ 3–5 A, 20 AWG ≈ 5–7 A, 18 AWG ≈ 10+ A. Treat as rules of thumb, not specs.
- **Breadboards:** BB830-style spec ≈ 36 V / 2 A per contact, 21–26 AWG insertion; practical advice ≈ 1 A per contact.
- **DRV8833 parallel mode:** TI datasheet (SLVSAR1E) application section: both H-bridges can be paralleled (inputs and outputs tied) for about double the current; internal dead time prevents cross-conduction between bridges. Per bridge 1.5 A RMS / 2 A peak, paralleled 3 A RMS / 4 A peak, for the HTSSOP (PWP) package our module has (TI datasheet, checked 2026-10-21; see DRV8833 datasheet below).
- **JST XH:** 2.5 mm pitch (not 2.54; fits 0.1" perfboard acceptably for small pin counts), 3 A with 22 AWG, wire 22–30 AWG. Pre-crimped leads are easy to buy.
- **DroneCAN convention:** 4-pin JST-GH (1.25 mm) daisy-chain cable carrying 5 V, CAN_H, CAN_L, GND; devices have two connectors (in/out); termination only at the two ends (~60 Ω check). Validates the "power + CAN in one 4-wire chain" idea. GH needs a fine crimp tool or pre-made cables; XH is more hobby-friendly.

### Board bring-up (item C, 2026-10-17)
- **C3 Super Mini:** ESP32-C3 (QFN32) rev v0.4, 4 MB embedded flash (XMC), on `/dev/ttyACM0` (USB-Serial-JTAG, `303a:1001`). Onboard LED on GPIO8, active-low: confirmed. No BOOT button needed to flash.
- **ESP32-CAM:** ESP32-D0WD-V3 rev v3.1, 4 MB flash (BoyaMicro), on `/dev/ttyUSB0` via the expansion board's CH340 (`1a86:7523`). Auto-reset into the bootloader works, so no IO0 jumper is needed. Console is on UART0 (GPIO1/3).
- **ESP32-CAM red LED is hidden:** it sits on the back of the ESP32-CAM, the side that plugs into the expansion board, so the LED itself can't be seen with the board stacked. Only its glow leaks out at the edge, and it is easy to miss. Look at the gap between the two boards. The bright white flash LED (GPIO4) on the camera side stays off.
- Both boot logs warn that the image header says 2 MB of flash while the chip has 4 MB (`CONFIG_ESPTOOLPY_FLASHSIZE` default). Harmless; change it only if the space is needed. The ESP32-CAM also logs "Detected boya flash chip but using generic driver"; the generic driver works.
- **Shell pitfall:** running `idf61` in a terminal where another IDF was already active (here `~/esp/esp-idf`, the master checkout, probably injected by the VS Code ESP-IDF extension; not confirmed) keeps `IDF_PYTHON_ENV_PATH` pointing at the `idf6.2` venv, and the v6.1 export fails its Python dependency check (`esp-idf-kconfig`, `esp-idf-monitor` too old). Fix: `unset IDF_PATH IDF_PYTHON_ENV_PATH` before `idf61`, or use a fresh terminal.

### DRV8833 module (2026-10-17, photos)
- Photos: `docs/images/drv8833 module front.webp` (components) and `docs/images/drv8833 module back.webp` (pin labels). Red board marked "V318", TI DRV8833 (marking "DRV8833 83K AV16"; per TI's marking table, "DRV8833" is the HTSSOP-16 PowerPAD package, PWP, while the plain TSSOP is marked "8833PW").
- Pins, labeled side, left row top to bottom: NC, AIN2, AIN1, STBY, BIN1, BIN2, NC, GND. Right row: VM, NC, GND, AO1, AO2, BO2, BO1, GND. NC = not connected. All four GND pins are joined on the board (continuity, 2026-10-22, after soldering the header).
- **STBY** is the chip's sleep input (nSLEEP in TI's datasheet): low = asleep, outputs off; high = awake. **No fault output (nFAULT) is brought out**, so firmware can't read driver faults directly; it relies on its own stall detection.
- No logic-supply pin: the DRV8833 makes its own internal supply from VM, and its inputs take 3.3 V logic (checked 2026-10-21: input-high thresholds in DRV8833 datasheet below).
- Components: a 10 µF 25 V tantalum capacitor (likely on VM) and two small SMD parts, probably the chip's required VINT and VCP capacitors (not confirmed). STBY on the board: pulled down, no pull-up (A.1 below).
- **A.1 STBY measurement (2026-10-21, unpowered, probes on the bare pads):** STBY–GND on the 2 MΩ range reads 222 kΩ with the probes either way round. On the 200 kΩ range it reads 123.1 kΩ one way and OL the other. A value that changes with range and probe direction means a semiconductor junction is in the path (the pin's 6.5 V clamp Zener or its protection diode), not only a resistor. The steady 222 kΩ is a pull-down to GND; it's below the datasheet's 500 kΩ, so the board may add a resistor in parallel (about 400 kΩ would give 222 kΩ), or the unpowered chip reads low. Either way it pulls STBY low, which is what the plan needs. STBY–VM on the 2 MΩ range: the reading climbs (the meter charging the 10 µF VM capacitor through the STBY–GND path), then settles at 1.81 MΩ one way and climbs to OL with the probes swapped. A pull-up resistor would read the same both ways, so this is no pull-up: the one-way path is most likely STBY → pull-down → GND → the H-bridge FETs' body diodes (the diode built into every power transistor) → VM, which conducts only from GND towards VM. The probe direction fits: 1.81 MΩ with red (the meter's + in ohm mode) on STBY and black on VM, the direction those diodes conduct. Result: STBY has no pull-up; it sits low unless driven. The real check is powered: VM on, STBY unconnected, STBY should read about 0 V (Phase 1 A.5). Done 2026-10-25: 0 V with VM at 7.4 V, both with the item B firmware running and in download mode.

### DRV8833 datasheet (TI SLVSAR1E, rev. July 2015, fetched 2026-10-21)
- nSLEEP (our STBY): internal 500 kΩ pull-down to GND, plus a Zener that clamps the pin at 6.5 V; more than 250 µA into the pin can damage it. TI suggests a 20–75 kΩ pull-up if nSLEEP is tied to VM. Wake-up (tWAKE): up to 1 ms from nSLEEP high to the H-bridge on.
- Input thresholds: nSLEEP low ≤ 0.5 V, high ≥ 2.5 V; all other inputs low ≤ 0.7 V, high ≥ 2 V. A 3.3 V C3 output meets both, with less margin on nSLEEP (0.8 V).
- Other inputs (AIN1/2, BIN1/2): internal 150 kΩ pull-downs, so the motor inputs also sit low while the C3 boots.
- VM undervoltage lockout: the outputs turn off below 2.6 V (max), with 90 mV hysteresis.
- Current, HTSSOP (PWP) package: 1.5 A RMS / 2 A peak per bridge; VM 2.7–10.8 V. (The plain TSSOP, PW, is only 0.5 A RMS; ours is PWP by its marking.)
- Overcurrent protection (OCP): trips at 2 A minimum, 3.3 A typical, after a 4 µs deglitch; that bridge turns off for 1.35 ms, then retries, and keeps cycling while the fault lasts. The other bridge keeps running. A stalled motor at 8.4 V (~2.8 A, see Encoder motor specs) can reach the trip level, so on the battery a stall may show as the driver cutting in and out rather than a steady current. On the bench the PSU's 1.5 A limit comes first.
- Thermal shutdown at 150 °C minimum.
- Option for later, if one bridge's current is too low: TI's datasheet allows paralleling both bridges (AIN1+BIN1, AIN2+BIN2, AO1+BO1, AO2+BO2) for about double the current (see Wiring research). Not used in Phase 1.

### ESP32-C3 pin states at reset (2026-10-22, Espressif ESP32-C3 datasheet pin table)
- "After reset" settings, kept until firmware reconfigures a pin: GPIO6 (MTCK) and GPIO20 (U0RXD) have the internal weak pull-up on (45 kΩ typical); GPIO9 too (strapping); GPIO21 (U0TXD) is an output. GPIO2, 3, 4, 5, 7, 8 and 10: input only, no pull. GPIO0/1: no pull.
- Consequence: a pin with a reset pull-up must not drive a "keep off" input. Against the DRV8833's 500 kΩ nSLEEP pull-down, 45 kΩ gives ≈ 3.0 V (≈ 2.7 V with the measured 222 kΩ), above its 2.5 V high threshold. This led to the Phase 1 pin re-map.
- The wheel node's console is USB-Serial-JTAG (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`, no secondary console), so UART0's pins (GPIO20/21) are free for other use.

### ESP32-C3 peripherals (2026-10-17, from IDF v6.1 `components/soc/esp32c3/include/soc/soc_caps.h`)
- **No PCNT** (pulse counter): `SOC_PCNT_SUPPORTED` is defined for ESP32, S2, S3, C5, C6, H2, P4 and others, but not for the C3. The roadmap had assumed PCNT for the encoders; changed to a GPIO interrupt with 4× quadrature decoding (decision in `task_plan.md`).
- Present: LEDC (6 channels, 14-bit timers), GPTimer, RMT, dedicated GPIO (fast CPU pin access), a per-pin glitch filter (removes only spikes a few clock cycles long), one CPU core.

### 18650 cells (2026-10-21)
- LiitoKala Lii-35A: label 3500 mAh, 3.7 V nominal, flat top on both ends. Both 3.59 V on arrival, so matched (well within 0.05 V).
- No LiitoKala datasheet found. Retail listings claim 10 A continuous (marketing, unverified). A forum user measured 3268–3345 mAh and 25–30 mΩ internal resistance on four cells, below the label, and another thought it resembles the Samsung 35E, which Samsung rates at 8 A continuous (inference, not confirmed). Working figure: about 8 A continuous, treated as unverified.
- Fit with our budget: the holder's PCM cuts off at 3 A continuous, well below 8 A, so in normal use the PCM, not the cells, is the limit. The all-four-stalled worst case (~11 A) is above the cells' likely rating too; firmware stall detection and the fuse must stop it before it lasts.
- Sources: budgetlightforum.com/t/q-about-liitokala-35a-ncr18650ga-based-and-other-battery-tips/46686, 18650batterystore.com (Samsung 35E 8 A), rozetka.com.ua listing (10 A claim).

### USB console on the C3 (item B, 2026-10-20, bench-verified)
- **Opening the port can reset the board.** The C3's USB-Serial-JTAG resets the chip when RTS is high and DTR low. Linux raises both lines on open, and pyserial applies DTR before RTS, so asking for both low passes through the reset state (`rst:0x15 USB_UART_CHIP_RESET`). Opening with DTR high and RTS low never resets it: checked over 3 open/close cycles and hours of tool use. `tools/plot_run.py` `open_port()` does this; `send_cmd.py` reuses it.
- **With no host reading, the USB driver drops output itself.** Writes wait once for up to 50 ms, then the bytes are discarded. Telemetry on with the port closed for 5 s: the console still answered at once, and `drops` stayed 0, because that loss happens in the driver, not in our queue. `drops` only counts samples the writer task fell behind on.
- The host machine lacks `libasan`/`libubsan`, so local host tests run with `-DSANITIZE=OFF`; CI always runs the sanitizers.
- **Plot window (2026-10-20):** on this Fedora desktop, matplotlib had no GUI backend (`tkinter` comes in the separate `python3-tkinter` package, not installed; no Qt in the venv), so it fell back to Agg silently and `plot_run.py` opened no window. Fixed by pinning `PyQt6==6.11.0` (released 2026-03-30; pulls `PyQt6-Qt6` 6.11.2): matplotlib picks `qtagg`, and the window opens on Wayland. Size: 91 MB download, ~260 MB installed; the venv went from 180 MB to 440 MB. Qt still needs common desktop libraries (libxkbcommon, EGL, fontconfig), so a minimal or headless machine can still lack a window; the script then says so.

### Bench tools (2026-10-16)
- Logic analyzer: 8-channel 24 MHz clone, PulseView/sigrok with the fx2lafw driver; inputs are named D0–D7. PulseView 0.4.2, sigrok-cli 0.7.2 and the libsigrok udev rules are installed on the desktop.
- Lesson from an earlier I2C project: PulseView decoders assign channels by their own defaults, so check the decoder's channel mapping against the actual wiring.

### Motor drive on the bench (D.1–D.2 check, 2026-10-31)
First numbers from the timed runs, for planning only; D.4 measures them properly. Readings in `progress.md`.
- **PSU current ≈ duty × motor current.** 0.032 A at 30 %, 0.059 A at 50 %, 0.104 A at 80 %: about 0.11–0.13 A free-running in the motor, rising a little with speed. Inference: in slow decay the off-part current circulates inside the driver, so the PSU supplies only the on part.
- **Rough speeds at 7.4 V:** ≈ 36 / 67 / 100 wheel rpm at 30 / 50 / 80 % (encoder counts over a timed run, ramps included). Coast after `STOP` from 50 %: ≈ 32°.
- **Stall at 50 %:** the PSU display flashed 0.368 A against an estimate of ≈ 0.6 A. Probably the display averaging over more than the ~0.4 s pulse (not checked); the real peak needs a scope or the logic analyzer.
- **Unmounted motor:** for a stall test hold the motor body and the wheel. Held by the wheel alone, the body turns, the encoder (which measures shaft vs body) sees motion and the stall check never trips.
- Positive duty counts negative on the encoder with this wiring. The forward convention is decided in D.4.

### Telemetry on the bench (D.3 check, 2026-10-31, PR #7)
- **Speed resolution at 30 %:** the hold reads −26 or −27 counts per 10 ms (mean −26.4, −36.6 rpm), so the plain window flickers by one count, ≈ ±0.7 rpm (2 %) at this speed. Low-speed behaviour still to be seen in D.4.
- **Stall wind-up:** with the motor body and wheel held by hand at 50 % duty, the wheel still turned ≈ 112 counts (≈ 9°) during the first 150 ms, peaking at 12 counts per period, before stopping. The stall timer only starts once the counts drop to ≤ 1, so the trip came 450 ms after the start instead of the configured 300 ms. After the cut the wheel swung back ≈ 200 counts, past its start, then ≈ 70 the other way, settling within ~0.3 s. Cause not separated: elastic give (tyre rubber, grip, gearbox slack) and the user's hand tightening its hold (the user felt the wheel move at the start); the swing back past the start suggests the hand was pushing against the motor when it went limp. A rigid clamp would separate the two.
- **Correction:** the D.1–D.2 stall check read the encoder only once, about 1 s after the run (8 / 17 counts), and called it slack. That was the net after the wind-up and swing back, not the size of the movement.

### Direction convention (D.4.1, 2026-11-01, bench spare motor, unmounted)
- Seen from the wheel's outer side, looking along the shaft toward the motor body: positive duty (IN1 driven, IN2 PWM) turns the wheel **clockwise** and the count goes **down**; negative duty turns it counter-clockwise and the count goes up. By the `tiny_qdec` convention (+1 when A leads B), positive duty means B leads A. That comes from the decoder table; the analyzer didn't look at it.
- Readings: `DUTY 20 2` → −3304 / −3299, `DUTY -20 2` → +3284 / +3288 (two runs each), invalid 0 throughout; the two directions agree within 0.6 %. PSU 0.023 A at ±20 % (fits duty × ≈ 0.115 A free-running current).
- On the car (inference, assumes every motor is mounted the same way with its wheel facing outward, mirrored left to right): forward is clockwise for a right-side wheel seen from outside and counter-clockwise for a left-side one. So with this wiring a right wheel goes forward on positive duty with falling counts, and a left wheel needs negative duty and sees rising counts. Each node will need a per-side sign for duty and for counts so that "forward" and positive speed agree; where that sign lives is decided later (item E or Phase 2), and the chassis motors' wiring has to be checked when they're connected.

### Speed vs duty, no load, slow decay (D.4.2, 2026-11-01, bench spare motor, PSU 7.4 V)
- Sweep 5–80 % both ways, 3 s per step, mean over the hold after skipping 0.3 s (≈ 255–268 periods per step). Log: `logs/20261101-123741-d4-sweep.csv` / `.png`.

  | \|duty\| % | 5 | 10 | 15 | 20 | 30 | 40 | 50 | 60 | 70 | 80 |
  |---|---|---|---|---|---|---|---|---|---|---|
  | wheel rpm, + duty | 0 | 9.46 | 16.38 | 23.16 | 36.98 | 50.64 | 64.47 | 77.98 | 91.57 | 105.00 |
  | wheel rpm, − duty | 0.06 | 9.28 | 16.28 | 23.12 | 36.95 | 50.64 | 64.41 | 78.00 | 91.54 | 105.15 |

- From 10 to 80 % the speed is a straight line: ≈ 1.367 rpm per % duty, crossing 0 at ≈ 3 % (+ duty: 1.3665 rpm/%, intercept −4.09 rpm; − duty: 1.3693, −4.24); the largest point off the line is 0.23 rpm. The two directions agree within 0.2 rpm.
- At 5 % the wheel doesn't start (static friction holds it), though the line says it would turn at ≈ 2.7 rpm once moving. So the start threshold is between 5 and 10 %; the controller (item E) needs a minimum duty or must accept that targets below ≈ 10 rpm aren't reachable from rest.
- Spread within a step: standard deviation ≈ 0.4–0.6 counts per period, i.e. the ±1-count flicker of the plain window (D.3), not real speed ripple that this method could see.
- Extrapolated to 100 %: ≈ 133 rpm (not measured; duty is capped at 80 %).
- Invalid transitions: 0 after the whole sweep, including 3 s at ±80 % (≈ 7.6 k edges/s).

- **30 s per step (user request, same day, log `logs/20261101-124339-d4-sweep30.csv` / `.png`):** ≈ 2950 periods per step, so each mean is good to ≈ ±0.01 rpm (standard error); the sweep ran continuously for ≈ 10.5 min, + duty first.

  | \|duty\| % | 5 | 10 | 15 | 20 | 30 | 40 | 50 | 60 | 70 | 80 |
  |---|---|---|---|---|---|---|---|---|---|---|
  | wheel rpm, + duty (min 0–5) | 0 | 9.47 | 16.35 | 23.15 | 36.94 | 50.46 | 64.32 | 77.95 | 91.63 | 105.38 |
  | wheel rpm, − duty (min 5–10) | 0 | 9.50 | 16.52 | 23.48 | 37.64 | 51.48 | 65.40 | 79.12 | 92.58 | 106.31 |

  - + duty: 1.3697 rpm/%, intercept −4.22 rpm (zero at 3.1 %), largest point off the line 0.11 rpm; within 0.4 rpm of the 3 s sweep at every step.
  - − duty: 1.3837 rpm/%, intercept −4.10 rpm, 0.3–2.0 % faster than + duty (most in the middle, 30–40 %). The 3 s sweep had both directions within 0.2 rpm, so this is likely not direction but warm-up: the − half ran after 5 min of continuous running. A warmer gearbox (thinner lubricant, less friction) would do this; not confirmed. Within each 30 s step the two halves agree within 0.2 rpm, so the change is slow. An alternating ± run after a warm-up would separate the two causes.
  - 5 % stayed at 0 counts for the full 30 s both ways.
  - Invalid transitions 0 over the whole sweep (`pos=13807 invalid=0` at the end), including 30 s at each of ±80 % (≈ 7.6 k edges/s, ≈ 450 k edges at 80 %). This covers D.4.3 (invalid transitions at full speed) at the 80 % cap.

- **Warm-up vs direction (alternating check, same day, log `logs/20261101-135018-d4-alt.csv`):** motor cold (≈ 1 h rest), then +40 % and −40 % alternating, 10 s each, 24 pairs (≈ 9 min), PSU current read from a camera photo 4 s into each run.
  - Both directions speed up together: + from 50.52 rpm (first 3 runs) to 51.06 (last 3), +1.1 %; − from 50.89 to 51.27, +0.7 %. Meanwhile the current falls from 0.044–0.046 A to 0.043 A in both directions. Less current with more speed means less friction torque, which fits the gearbox warming up (thinner lubricant). Still an inference, but now with two consistent signs.
  - − duty is a little faster all along: 0.37 rpm (0.7 %) at the start, 0.21 rpm (0.4 %) at the end. The 3 s sweep didn't show it (both 50.64 at 40 %), so a direction offset exists but is under 1 % and not repeatable between runs.
  - Conclusion: most of the 2 % gap in the 30 s sweep was warm-up (its − half ran 5 min later); direction adds under 1 %. Both are well within what item E's PI controller corrects.
  - Camera: 48 photos, 47 read cleanly; run 2 reads 0.045 or 0.049 A (the display was mid-update, one segment half lit). The camera had moved between the test shot and the run, so the crop is chosen from a full photo each session.

### Fast decay, first look (D.4.5, 2026-11-01, branch `phase1/d-measure`)
- Moved to [`docs/design/pwm-decay-mode.md`](../../docs/design/pwm-decay-mode.md) (2026-11-05).

### Encoder interrupt load (D.4.4, 2026-11-01, branch `phase1/d-measure`, logic analyzer)
- Moved to [`docs/design/encoder-timing-margin.md`](../../docs/design/encoder-timing-margin.md) (2026-11-05).

### Fast vs slow decay, downward sweep (D.4.5, 2026-11-01, branch `phase1/d-measure`)
- Moved to [`docs/design/pwm-decay-mode.md`](../../docs/design/pwm-decay-mode.md) (2026-11-05).

### Encoder sign flipped (Phase 1 E, 2026-11-01)
- Since item E, `encoder.c` feeds B as the decoder's first channel, so positive duty counts **up** and gives positive rpm (`DUTY 20 2` → `pos=3320`). The D.4.1 finding above (positive duty counts down) describes the firmware before the flip; all logs up to D.4 have the opposite sign. The per-side sign for left and right wheels on the car is still open (Phase 2 or when the chassis motors are wired).

### PI speed control on the bench (Phase 1 E, 2026-11-01, spare motor, wheel free, PSU 7.4 V)
- Moved to [`docs/design/pi-speed-control.md`](../../docs/design/pi-speed-control.md) (2026-11-05).

### USB console output dropped when nobody reads the port (2026-11-03, live TUI work)

With telemetry left on and no program holding `/dev/ttyACM0`, the USB-Serial-JTAG TX buffer fills and the driver discards output after one 50 ms wait (as noted in `telemetry.c`). A freshly started `send_cmd.py` then opens the port into that full buffer, and the first reply can be lost, although the command still runs (`TELEM OFF` took effect, `STATUS` showed `telem=off`). It is not replies spliced into telemetry rows: with the port read continuously, 90/90 replies arrived during streaming. Matters for Phase 2 if the gateway or a host tool expects every reply; a tool that reads all the time (`live.py`) is not affected.

### Phase 2 pre-checks: TWAI API and pins (2026-11-03, desk only, nothing wired)

**TWAI API in ESP-IDF v6.1** (read from `~/esp/esp-idf-v6.1`, tag `v6.1`):
- The old `driver/twai.h` (`twai_driver_install`, `twai_start`, `twai_receive`, ...) still compiles but emits `#warning "The legacy TWAI driver is deprecated, please use esp_twai.h"`. Use the new node API in `esp_driver_twai`: `esp_twai.h`, `esp_twai_onchip.h`, `esp_twai_types.h`. The examples list both ESP32 and ESP32-C3 as supported; each chip has one controller (`SOC_TWAI_CONTROLLER_NUM 1`).
- Lifecycle: `twai_new_node_onchip(&cfg, &node)` → `twai_node_register_event_callbacks()` → `twai_node_enable()`; teardown `twai_node_disable()` / `twai_node_delete()`.
- Config `twai_onchip_node_config_t`: `io_cfg.tx`, `io_cfg.rx` (plus `quanta_clk_out`, `bus_off_indicator`, set -1), `bit_timing.bitrate` (+ optional `sp_permill`), `tx_queue_depth`, `fail_retry_cnt` (-1 = retry forever, 0 = single-shot), `intr_priority`, flags `enable_self_test`, `enable_loopback`, `enable_listen_only`, `no_receive_rtr`.
- Frame `twai_frame_t`: `header` (`id`, `dlc`, `ide`, `rtr`, `timestamp`), `buffer` pointer, `buffer_len`, `tx_queue_priority`. The data lives in a caller buffer, not inside the struct.
- Transmit: `twai_node_transmit(node, &frame, timeout_ms)`, ISR-safe. The frame and its buffer must stay valid until `on_tx_done` fires (it is queued by pointer).
- **Receive has no blocking task-level call.** Only `twai_node_receive_from_isr()`, called inside the `on_rx_done` callback (ISR context). Pattern: copy the frame in the callback and hand it to a task with a FreeRTOS queue.
- Callbacks (`twai_event_callbacks_t`): `on_tx_done`, `on_rx_done`, `on_state_change`, `on_error`; each returns "a higher-priority task was woken".
- Bus-off: `on_state_change` reports it; call `twai_node_recover()` from a task. The controller rejoins after 129 × 11 recessive bits. Status and counters: `twai_node_get_info()` (state, TEC, REC, TX queue space, bus error count).
- Filters: `twai_node_config_mask_filter()`; on the ESP32 only one mask filter (`SOC_TWAI_MASK_FILTER_NUM 1`), dual 16-bit mode via `twai_make_dual_filter()`.
- Kconfig: `CONFIG_TWAI_ISR_IN_IRAM`, `CONFIG_TWAI_ISR_CACHE_SAFE` (callbacks must then be `IRAM_ATTR`, the driver checks).

**ESP32-CAM (AI-Thinker) pins.** Camera map from Espressif's `CameraWebServer/camera_pins.h` (`CAMERA_MODEL_AI_THINKER`): PWDN 32, XCLK 0, SIOD 26, SIOC 27, Y2–Y9 = 5, 18, 19, 21, 36, 39, 34, 35, VSYNC 25, HREF 23, PCLK 22; flash LED 4, red LED 33. IDF GPIO doc (`gpio/esp32.inc`): GPIO6–11 and 16–17 are SPI0/1 (flash/PSRAM), GPIO12 and 15 strapping (GPIO0, 2, 5 also strapping per datasheet). UART0 = GPIO1/3 (console).
- Left over: the SD-card pins 2, 4, 12, 13, 14, 15. Avoid 12 (sets flash voltage at reset: high → 1.8 V → boot fails), 2 (must be low for download mode), 15 (boot-log strap), 4 (flash LED: TX idles high, so the LED would be lit).
- **Proposed TWAI pins: TX GPIO14, RX GPIO13** (not strapping, not camera, not flash LED). Checked in the ESP32 datasheet v5.3 (strapping section and IO_MUX appendix): the strapping pins are GPIO0, GPIO2, MTDI (GPIO12), MTDO (GPIO15), GPIO5; GPIO13 (MTCK) and GPIO14 (MTMS) are not. Both are off (oe=0, ie=0) during reset, and after reset they are inputs, GPIO14 with weak pull-up and GPIO13 with weak pull-down. Neither is driven as an output by the chip before the app configures it.
- Why TX is GPIO14 and not 13: SN65HVD230 datasheet (TI, Table 3) says D open → recessive, via a weak internal pull-up, and TI recommends an external 1–10 kΩ pull-up on D. Between reset and `twai_node_enable()`, GPIO14's weak pull-up agrees with that (recessive, bus left alone); GPIO13's weak pull-down would fight it and could hold the bus dominant while the gateway boots. RX (transceiver R output, actively driven) doesn't care about the pin's pull.
- **Gateway boot capture: GPIO14 (CAN TX) across a reset** (2026-11-29, PR #17 review; `logs/20261129-143211-c-gateway-boot.sr`, D0 = gateway TX, D1 = C3 TX, D2 = gateway RX, 4 MHz, 2.2 s streamed; reset by pulsing the CH340's RTS for 100 ms with DTR released; SD slot empty; C3 on `can_probe`). Before the reset the gateway's only TX activity is the 2 µs ACK bit for each C3 frame. Its last ACK is at 529.6 ms; from 629.4 ms the C3 retransmits unACKed (2036 attempts) until the gateway's next ACK at 1019.06 ms. In between, **D0 stays high (recessive) with no edge for 489.5 ms**, through ROM, bootloader and app start, so GPIO14 puts nothing on the bus while the gateway boots. The often-repeated claim that GPIO14 outputs PWM at boot did not show here. **No pull-up needed.**
- **App version loses `-dirty`** (2026-11-29, PR #17 review). IDF 6.1 takes `PROJECT_VER` from `git describe --dirty` (`tools/cmake/third_party/GetGitRevisionDescription.cmake`) and cuts it to 31 characters (`components/esp_app_format/CMakeLists.txt:31`, `esp_app_desc_t.version[32]`). `v0.2-one-wheel-node-12-g11d1753-dirty` is 37, so the build flashed on 2026-11-29 with uncommitted `can_link.c` edits reported `v0.2-one-wheel-node-12-g11d1753`. Fix chosen: shorter tags from the next one on (`task_plan.md` Decisions). Not chosen: setting `PROJECT_VER` from our own CMake.
- ~~The expansion (MB) board breaks out no pins (user, 2026-11-03)~~. Corrected 2026-11-04 from photos: this USB-C MB variant (CH340C) has a second row of 8 male pins along each edge, next to each female socket, breaking out all 16 module pins. Taken as given without a continuity test: the user used these male pins in an earlier project and they worked (2026-11-04). So TWAI uses the MB male pins, no soldering; which male pin is IO13/IO14 is read off at wiring time.
- **MB orientation:** the module fits both ways (2×8 header, rotated 180°), but only one is correct: camera parallel to the MB's USB-C connector (user, used in an earlier project, 2026-11-04). The rotated fit puts reverse polarity on the module's 5V input.

**ESP32-C3 reset states** (datasheet v2.4, Table 2-1): GPIO3 is IE at and after reset, GPIO4 (MTMS) IE after reset, no pull on either, so TX floats until TWAI starts and only the transceiver's weak pull-up holds recessive. An external 10 kΩ pull-up on TX is cheap insurance, unless the breakout already has one.

**ESP32-C3 wheel node pins.** In use (`pins.h`): 1 (ISR probe), 5, 7 (motor PWM), 6, 20 (encoder), 8 (LED), 10 (STBY). Reserved: 2, 8, 9 strapping; 12–17 flash; 18–19 USB-JTAG (console). Free and not strapping: **0, 3, 4, 21**. Proposed TWAI: **TX GPIO4, RX GPIO3**. GPIO21 is avoided because it is U0TXD, where the boot ROM prints its log (would put garbage on the CAN TX line at reset).

### Tool notes (2026-11-03)

- **plotext 6** has a new object API: `plotext.figure.signal(x, y, marker=...).lines()`, `figure.draw(signal)`, `figure.ruler("x"|"y").lim(lo, hi)` and `.ticks(positions, labels)`, `figure.plot_size(w, h)`, `figure.theme("dusk")`, `figure.build().string()` (ANSI text). The 5.x module functions are gone. It caps plots at the detected terminal size unless `plotext.terminal.limit(False, False)`. `textual-plotext` is unmaintained since 2024-11 and caps plotext below 6.
- **Mermaid:** a subgraph's `direction` is ignored as soon as one of its nodes links to a node outside it; link to the subgraph itself instead. Render check: `podman run --rm -v <dir>:/data:Z docker.io/minlag/mermaid-cli -i /data/x.mmd -o /data/x.png -s 2`, one call per diagram (the user's permission rule matches that form).

### CAN bring-up on the bench (Phase 2 B, 2026-11-05, `can_probe`, 500 kbit/s)
- **Analyzer channels as actually clipped** (found by decoding, not by looking): D0 = gateway TX (only `0x7E0`), D1 = C3 TX (only `0x7E1`), D2 = gateway RX, i.e. the bus as the gateway's transceiver sees it (both IDs, ≈ 125 ns behind the sender). The user confirmed this by looking at the clips (analyzer CH1/CH2/CH3 = D0/D1/D2). The plan and `docs/images/phase2-a-wiring.png` said D0 = gateway RX, D1 = gateway TX, D2 = C3 TX; both were updated to the clipping (user's choice, 2026-11-05).
- **Self-test** (`enable_self_test` + `enable_loopback`): a node alone on the bus receives its own frames, TEC stays 0, and the frame ends with a NACK (nobody acknowledges). With both nodes in self-test, each still ACKs the other's frames.
- **ACK errors when the only other node is missing:** with `fail_retry_cnt = -1`, a node whose frames nobody acknowledges retransmits back to back (one attempt every ≈ 202 µs for a 4-byte frame) and its TEC climbs by 8 per attempt until error-passive (≈ 127 seen), then decays by 1 per good frame once a peer is back. Seen on the C3 while the gateway was being flashed (TEC 67, 28 763 bus errors, 40 sends rejected because the TX queue was full) and on the gateway while the C3 reset (TEC 126, 329 errors = 66 ms / 202 µs). Expected CAN behaviour, not a fault; with four wheel nodes on the bus a single missing node won't cause it. It does mean the counters' totals include every flash and reset, so a bench run is judged by how they change during it.
- **The gateway's port resets it on open:** on the ESP32-CAM-MB, opening `/dev/ttyUSB0` restarts the ESP32 whatever pyserial sets first (the kernel raises DTR and RTS on open). Holding both on keeps it in reset; DTR on with RTS off leaves it in download mode on the next reset (what `nodelink.open_port` does, which suits the C3). With both off after open it runs. Closing the port doesn't reset it. Solved in item C, next entry.
- **Fix: leave the port at B0** (2026-11-08, item C). Linux raises DTR and RTS on open only if the port's speed setting isn't B0 ("hang up"), and the setting is kept between opens while the CH340 stays plugged in. Setting B0 drops both lines, and the CH340 driver keeps the chip at its last real baud rate, so data still flows at 115200. The MB wires RTS → EN and DTR → IO0 through one transistor each (both on = held in reset, DTR alone = IO0 low), which matches every state seen above. Bench: with the port at B0, 3 raw opens, 2 pyserial opens at `baudrate=0` and 10 `open_port(..., "cam")` cycles showed DTR/RTS off and no reset (gateway uptime tracked wall time ±1 ms), and every reply arrived, so not in download mode. `nodelink.prepare_cam_port()` sets 115200 then B0 when the port isn't at B0 yet. That open resets the board once: after a flash (esptool leaves the port at 460800, seen) or a replug (9600 by default; not tried on the bench). B0 drops both lines in one USB request, so EN and IO0 rise together and the ESP32 boots normally. Re-armed by anything that sets a real baud rate on the port (esptool, a pyserial open at 115200): the next `open_port(..., "cam")` resets the gateway once (seen 2026-11-29, `up_ms=748` after a reset script).
- **Writes to a node that doesn't read block, and so does close()** (2026-11-29). A write to `/dev/ttyACM0` while the C3 runs `can_probe` (no console) never completes: `send_cmd.py` hung for minutes. With pyserial's `write_timeout` the write gives up, but `close()` then waits for the queued bytes up to the tty's `closing_wait`, 30 s on `/dev/ttyACM0` (measured: 30.0 s). Discarding the output first (`reset_output_buffer()`, i.e. `tcflush(TCOFLUSH)`) makes the close take 0.04 s. `nodelink.send()` does both since then (`WRITE_TIMEOUT_S` 1 s).
- **`uart_read_bytes()` waits for the whole length** (IDF 6.1), unlike `usb_serial_jtag_read_bytes()`, which returns what is there. Asking for 32 bytes made the gateway console answer only once 32 bytes had arrived. `tiny_console` waits for 1 byte, then reads what `uart_get_buffered_data_len()` reports.
- **5-minute run, both directions** (logs `logs/20261105-173833-b3-*.txt`): C3 +3040 frames sent and +3040 received in 304 s, gateway 3194 / 3197 in 320 s; during the run 0 counter gaps, 0 bus errors, 0 failed or rejected sends on both; TEC/REC 0/0 at the end on both, error-active throughout. Every frame on the bus has its ACK bit set (sigrok `can` decoder, the same decoder PulseView uses).
- **B.4 boot capture: C3 TX across a reset** (`logs/20261105-174418-b4-c3-boot.sr`, D1 = C3 TX, 8 MHz; reset through USB-Serial-JTAG, RTS high + DTR low; the clone streamed 1.30 s of the 4 s asked for). Last C3 frame at 1194.4 ms (ACKed); from 1210 ms the gateway's frames go unacknowledged; the C3's TX stays **recessive (high) for the whole reset and boot**, until its first ACK bit at 1276.45 ms (TWAI running ≈ 66–82 ms after the reset) and its first frame at 1277.31 ms. The gateway counted 329 bus errors in that window, which is exactly its own NACKed retries, so the C3 put nothing on the bus. **No pull-up needed** (plan B.4).
  - Limits: one capture, and a chip reset rather than a power-on or a flash; GPIO4 has no pull at reset (datasheet table above), so what held the line high during boot (the transceiver's input or the analyzer's) isn't known. Repeat on power-on when the wheel node is reflashed (E).
- **Bus-offs after the first gateway flash in E, not reproduced** (2026-12-01, `phase2/e-wheel-can`). With both nodes on the E firmware for the first time (wheel node flashed first, then the gateway), the gateway reported `bus_off=19 bus_errors=32 tx_ok=0` 0.7 s after its next reset and the node `bus_off=2`, TEC 150–161 and a rising REC; within ≈ 20 s both recovered by themselves (F.3 recovery working) and stayed error-active with TEC/REC 0. A plain gateway reset during a capture gave no errors on either node, and a reflash of the same image only gave the expected ACK-error climb on the node (TEC 128, error-passive, back to 0 once the gateway ran). Cause unknown; the first flash wrote the whole image (long download-mode time) while later ones didn't. Watch for it on the next real flash with the analyzer running.

## Technical Decisions
See the "Decisions Made" table in `task_plan.md`, which is the source of truth.

## Issues Encountered
| Issue | Resolution |
|-------|------------|
|       |            |

## Resources
- `docs/can-rc-car-project-overview.md`: goals, learning goals, principles
- `docs/can-rc-car-parts-list-final.md`: bill of materials
- `~/.claude/plans/recursive-waddling-robin.md`: original plan-mode output for the roadmap, now mirrored in `task_plan.md`

### Locked-section length vs the encoder (2026-11-02, PR #9 review)
- Moved to [`docs/design/encoder-timing-margin.md`](../../docs/design/encoder-timing-margin.md) (2026-11-05).

### Wheel-node PCB: cost and lead time (2026-11-14, web search, unverified against a live quote)
For the open option in `option-wheel-node-pcb.md`. Web content, so treat as rough data.
- JLCPCB lists 5 two-layer boards ≤ 100 × 100 mm (1 oz, green) for $2; only one $2 offer per package. Whether the promo is still running today was not confirmed. Source: https://jlcpcb.com/blog/free-assembly-for-1-6-layer-pcbs-and-discounts-on-8-20-layer-pcba
- Shipping is calculated at checkout from weight, destination and method; import charges come on top and JLCPCB doesn't estimate them. Source: https://jlcpcb.com/help/article/76-How-much-does-shipping-cost
- Air-mail customs clearance can take 5–7 working days; contact support after 20 working days. Source: https://jlcpcb.com/help/article/Shipping-Methods-and-Delivery-Time
- A 2026 comparison blog (secondary, US-based) estimates ≈ $33 landed for 5 boards with DHL ≈ $18. Source: https://pamfinds.pages.dev/guides/jlcpcb-vs-pcbway-vs-osh-park/
- No Israel-specific JLCPCB rate or transit time found. Israeli import VAT threshold not checked.
- Trace widths (IPC-2221, outer layer, computed by Claude): 3 A → 1.4 mm (1 oz, +10 °C) / 0.9 mm (1 oz, +20 °C); 6 A → 3.6 mm (1 oz, +10 °C). Table in `option-wheel-node-pcb.md`.

## Wheel CAN TX dead after a bus-off (2026-12-09; fixed in `tiny_can`)
- Seen: after the wire-pull test (progress, "E bus loss during a `DRIVE`") the wheel node received setpoints normally but never transmitted again: `tx_ok` frozen, every `tiny_can_send()` rejected (status frames, 50/s), still so a minute later. Wheel: 5 TX slots (`tx_queue_len` 4 + 1), `bus_off` = 5.
- Cause, measured with the new wheel command `CANDIAG` (free `tiny_can` slots, free driver queue places, bus-offs, recoveries and the state each went to): **one TX slot leaks per bus-off on the C3**. Each bus-off took one slot for good (free 5 → 3 after 2 bus-offs, → 0 after 5), `tx_failed` stayed 0, every recovery went to ERROR_ACTIVE, and the driver queue stayed empty (4 of 4 free). With 0 free slots every send is rejected while the driver sits idle. Log: `logs/20261209-candiag-rx-pulls.log`.
- Where, in IDF 6.1 `esp_twai_onchip.c`: the bus-off aborts the frame in the controller without a TX-done event, so `on_tx_done` is never called for it. On BUS_OFF → ACTIVE the ISR either starts the next queued frame (overwriting `p_curr_tx[0]`) or marks TX idle (clearing it): the aborted frame's pointer is dropped. The classic ESP32 (gateway) does report it: 4 bus-offs, `tx_failed` = 4, no leak. Worth an upstream report.
- An earlier note here said the aborted frame always comes back as failed and suspected the driver staying busy after a recovery reported as WARNING/PASSIVE; that was wrong for the C3 (the gateway's `tx_failed` = 1 had misled it). All recoveries measured went to ACTIVE.
- Fix (`tiny_can`, user-approved 2026-12-09): after each recovery `recover_task` takes a send lock (also held by `tiny_can_send()` while it lends a slot), waits up to 50 ms with `twai_node_transmit_wait_all_done()` for the driver to be idle, and then rebuilds the free list with every slot: an idle driver holds none. Counted as `reclaimed` (in `CANDIAG`) with a warning log line. The 128 × 11 recessive-bit recovery stays the controller's. Cost: one lock per send; sends during the ≤ 50 ms check are rejected (timeout 0), at most one 20 ms status frame. Rebuilding the node instead was rejected: it skips the 128 × 11 rule and needs the same lock.
- Also: `tiny_can_send()` now returns `ESP_ERR_INVALID_STATE` without calling the driver while bus-off (state kept by `on_state_change`), since the driver logged an error line for each refused send, 50/s, mixed into console replies.
- Checked: 3 RX-wire pulls of ≈ 5 s, 34 bus-offs in all, every slot reclaimed, free slots back to 5 and status frames flowing after each; no driver error lines with the second change (`logs/20261209-candiag-reclaim-fix.log`).
- Consequence before the fix: a wheel that can't send status frames is invisible to the gateway (`WHEEL` only shows a growing `age_ms`) while still obeying setpoints, so E.3a's stall-ending can't work for it.

## Logic analyzer channels (2026-12-09)
- Saleae Logic clone, 8 channels, `sigrok-cli -d fx2lafw` (seen as `fx2lafw:conn=1.6`). Clipped now: D0 = gateway TX, D1 = C3 TX, D2 = gateway RX (CAN, since Phase 2 A), D3 = encoder A (C3 GPIO6, green), D4 = ISR probe (C3 GPIO1), D5 = encoder B (C3 GPIO20, blue); D6, D7 free. Unconnected channels read 1.
- Identified from the signals, not from the clip labels: CAN channels toggle at idle; with `PROBE ON` and the wheel turned (motor `DUTY 20 2`, then by hand), D3 and D5 toggled in quadrature and D4 pulsed once per encoder edge (17378 edges = 2 × (4345 + 4344)), pulses ≈ 1 µs. A vs B from the phase: at a rising D3 edge D5 is high, as A/B in the 2026-11-01 capture at positive duty (`logs/20261101-151253-d4-isr-duty30.sr`), assuming the motor wiring is unchanged.

## Encoder glitches under load (2026-12-09, E.5 analyzer runs)
- Short spikes on encoder A/B (a line flips and back within < 1 µs, mostly next to a transition on the other line): about 110 per 2 s at 80 % duty, with or without CAN traffic. In one flood run 251, and that run counted 304 invalid transitions (−2.9 % counts); other flood runs 0, 0, 0, 2 invalid. Without the flood 0 (2 runs).
- Not interrupt latency: edge → ISR start ≤ 3.8 µs with and without the flood (glitches excluded), never past the next real edge.
- About half of the spikes fall within 0.5 µs of a gateway CAN edge (about twice chance), so bus switching couples in; the rest are probably the motor's PWM (not captured). The analyzer clips on A/B/GPIO1 may add to it (the 304 run had them) but aren't needed for it (2 invalid without them).
- Open: the closest real A↔B transitions are 4.4 µs here vs 14.4 µs in Phase 1 D.4 at 80 %; check how D.4 counted before relying on either.
- Remedies to weigh at the rewire (not decided): short twisted encoder leads away from the CAN pair and the motor wires; an RC low-pass at the C3 inputs (e.g. 1 kΩ + 1 nF ≈ 1 µs, well below the ≈ 4 µs real spacing); a software check that ignores a change that reverts within the ISR.
