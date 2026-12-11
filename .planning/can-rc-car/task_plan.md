# Task Plan: CAN RC Car (tiny-ecus) — Project Roadmap

## Goal
A 4WD skid-steer RC car built as a distributed system: an ESP32-C3 node per wheel, all nodes talking over CAN, and an ESP32-CAM gateway. The car is driven remotely and fails safe. Learning comes first (see `docs/can-rc-car-project-overview.md`).

## Next Step
**Phase 2 E (2026-12-09), branch `phase2/e-wheel-can`, PR #18:** wheel node on `tiny_console` and on CAN, gateway `DRIVE`/`STOP`/`WHEEL`, E.3a (a stall ends the drive) and E.3b (a console run holds CAN off until a 0) all bench-checked with the motor (progress, 2026-12-09). The bus-loss test found the wheel's CAN TX dead after 5 bus-offs: an IDF 6.1 driver drop on the C3, fixed in `tiny_can` by reclaiming the TX slots after each recovery (`c5bb7de`, findings), checked with 34 bus-offs. Also new: wheel `CANDIAG`, the CAN panel in `live.py`, the gateway README, requirements rows for E. E.5 stress check: the flood doesn't delay the encoder ISR (analyzer), but rare invalid transitions from glitches on the encoder lines (2 of 7 flood runs; findings); user's decision (2026-12-09): open the E PR with E.5 partly verified, fix the glitches at the rewire (shorter twisted encoder leads away from CAN and motor wires, RC filter at the C3 inputs; the user has wires, connectors, resistors and capacitors) and repeat the E.5 runs then. **Next:** PR #18 is open for the user's review (the user merges); then F (exit test). Decided 2026-12-10 (user): F runs on the current wiring, so step 10 (E.5 again) is expected to keep SAFE-03 ⚠️, and E.5 is repeated on the Phase 3 harness; the gateway heartbeat action moves to Phase 3. IDF bug report: set aside (user, 2026-12-09).

**Phase 2 A and B done (2026-11-05):** A wired and checked (CANH–CANL 60.3 Ω, rails 3.29 V, 0 V idle). B (`tiny_can` + `can_probe`) bench-checked on branch `phase2/b-can`: self-test on each board, 5 min both directions with no gaps and TEC/REC 0/0, C3 TX recessive through a reset (no pull-up needed); merged as #14 (`73a35ac`, 2026-11-06). D (`tiny_proto`) merged as #12 (`a7384e9`, 2026-11-06). C (`tiny_console` + gateway console) bench-checked on branch `phase2/c-console` (2026-11-08): `HELP`/`STATUS`/`CAN`/`CANMON` answer on `/dev/ttyUSB0`, and opening the port no longer resets the gateway (port left at B0, findings). PR #17 reviewed file by file with the user 2026-11-28/29 (fixes on the branch, progress log), `main` merged in, CI green; merged as #17 (`bd34405`, 2026-11-29). Next: E (wheel node on CAN; it also moves the wheel node onto `tiny_console`). The analyzer is clipped D0 = gateway TX, D1 = C3 TX, D2 = gateway RX (findings); the A diagram and plan now show this. Requirements traceability matrix: `docs/requirements.md` (2026-11-06); each new plan item adds its rows there. The C3 runs `can_probe` now; the wheel node firmware goes back on in E.

**Phase 2 plan approved (2026-11-04):** `phase-2-can-bring-up.md`. It holds every decision made step by step with the user on 2026-11-03/04 (pins, 500 kbit/s, `tiny_can` + `can_probe`, shared `tiny_console` with no copied code, two cyclic frames from a DBC with generated C, 100 ms setpoint timeout with re-arm, interrupt levels, stress check, scripted exit test, auto bus-off recovery, one PR per item), the byte tables, and what was verified during planning (nested interrupts and TWAI priority in IDF 6.1; the cantools generator). Discussed as fallbacks only if the encoder margin fails under CAN (E.5): 2× decoding, an external quadrature counter (LS7366R, too few C3 pins), the ESP32-C6 (has PCNT, 2 TWAI).

Phase 1 complete (2026-11-03). Done since: the live TUI (PR #10, `506fb26`) and the Mermaid diagrams (PR #11, `b1b451c`), both branches deleted. Next: the Phase 2 detailed planning pass (CAN bring-up + gateway v0), written as `phase-2-can-bring-up.md` for the user's approval before any code: TWAI on the ESP32-CAM and one C3, which ESP32-CAM GPIOs are free (see Risks), termination and the first frame decoded in PulseView, gateway text commands reusing `tiny_cmd`, and the heartbeat plus setpoint-timeout fail-safe. Open items carried into it: the left/right direction convention is a Phase 3 item; the full USB TX buffer drops output when nobody reads the port (findings, 2026-11-03).

Earlier: Phase 1 item D (open-loop drive and protections). D.1 PWM drive + D.2 protections are done (2026-10-31, PR #6, merged as `39c1e68`; all six bench checks pass). D.3 (speed estimation and real telemetry columns) is done (2026-11-01, PR #7, merged as `5da32d8`; bench-checked before merge, `main` flashed and `STATUS` checked after). D.4 measurements 1–3 done on `main` (2026-11-01: direction convention, speed vs duty, invalid transitions at 80 %; results in `findings.md`). The firmware for D.4 measurements 4–5 (`PROBE ON|OFF` on GPIO1 for the logic analyzer, `DECAY SLOW|FAST`) is on branch `phase1/d-measure` (`f11ca27`), bench-checked 2026-11-01, PR #8 merged 2026-11-01 (`8db685b`). D.4 measurements 4–5 done on that branch (2026-11-01): interrupt load ≥ 2.4 % CPU at 80 %, shortest encoder edge gap 14.4 µs (margin ≈ 1.5×); fast decay unusable below ≈ 45 %, slow decay linear down to 5 %; slow decay chosen by the user (2026-11-01). `main` flashed and `STATUS` checked after the merge; branch deleted. Item E is slimmed down (user, 2026-11-01): one PR (PI component, `SPEED`, `SET`, `GAINS`, encoder sign flipped so + duty gives + rpm) plus one short tuning session, then Phase 2. **After E (user request, 2026-11-01):** redraw the ASCII diagrams in the docs as Mermaid in Markdown. Also create `tools/README.md` (user request, 2026-11-01): move the "Bench tools" section of `docs/dev-setup.md` there and leave a one-line link, per the docs layout (move, don't copy). Item C is done (2026-10-29, PR #5; C.3 measured 4386 counts per wheel turn, +1.5 % vs 4320). Item A (bench wiring) is done: A.1 2026-10-21, header 2026-10-22, A.2 wiring and A.4 checks 2026-10-24, A.5 first power-up 2026-10-25 (pass). Item B is done (2026-10-20, PR #2). Phase 1 plan: `phase-1-one-wheel-node.md`.

## Current Phase
Phase 1 complete 2026-11-03; Phase 2 (CAN bring-up + gateway v0) in progress: A–D merged, E bench-checked (E.5 partly: rare encoder glitches, fixed at the rewire), PR #18 open for review, then F. Phase 0 complete 2026-10-17. Parts: all here; the 470 µF 50 V bulk caps for Phase 5 (ordered 2026-10-28) and the spacers arrived (reported 2026-11-27). The wiring order of 2026-10-16 arrived 2026-11-02 (JST-XH pigtails male + female, 22 AWG solid core in several colors, 20 AWG stranded red + black, WAGO connectors), all as ordered. The 18650 cells arrived 2026-10-21; their check and first charge (E.4) is a Phase 5 item.

## Working method
- Plan top-down, one level at a time. Each phase gets its own detailed planning pass before any implementation starts.
- Each phase must end in a working, demonstrable state (the "Phased" principle). Its exit criterion is its acceptance test.

## System architecture (summary)
```
 operator ──UART (text cmds)──► ESP32-CAM gateway ──WiFi──► video (data plane, later)
            (later: TCP socket)        │
                                  TWAI + SN65HVD230
      ═══[120Ω]═════════ CAN bus (control plane) ═════════════[120Ω]═══
            │              │              │              │
         FL node        FR node        RL node        RR node   (ESP32-C3 each:
                                                                  DRV8833+motor, Hall encoder, corner LEDs)
```
Full diagrams (power chain with battery, PCM, fuse, switch and rails; CAN topology; one wheel node): `docs/architecture.md`.
- **Gateway (ESP32-CAM):** translates operator commands into CAN messages and aggregates status back. Owns the operator-link watchdog. Streams video later.
- **Wheel nodes:** run a local closed-loop speed controller. The gateway sends *setpoints*, not PWM duty. Each node has its own fail-safe: it stops if setpoints stop arriving. Each node also drives its corner LEDs.
- **Application protocol on raw CAN:** 11-bit IDs encode priority. Safety and sync messages get the lowest IDs, then setpoints, then telemetry.
- **Monorepo layout:** `firmware/wheel_node`, `firmware/gateway`, shared ESP-IDF components in `components/` (`tiny_common`, `tiny_cmd`, `tiny_qdec`, `tiny_motor`, `tiny_speed`; later `protocol`; see `components/README.md`), host unit tests in `test/host` (`test/README.md`), bench scripts in `tools/`, and `docs/` (protocol spec later).

## Phases

### Phase 0: Foundations
Detail: [`phase-0-foundations.md`](phase-0-foundations.md)
- [x] Detailed planning pass (approved 2026-09-28)
- [x] A. Install ESP-IDF v6.1 natively; write `docs/dev-setup.md` (done 2026-09-28)
- [x] B. Repo skeleton: `firmware/wheel_node` (esp32c3), `firmware/gateway` (esp32), shared `components/tiny_common`, hello-worlds (done 2026-10-16; both build with 0 warnings)
- [x] C. Build and flash both targets; negative test (v5.5.5 build must fail). Build and negative test done 2026-10-16; both boards flashed 2026-10-17 (LEDs GPIO8 / GPIO33 confirmed)
- [x] D. CI: GitHub Actions build of both projects (done 2026-10-17, PR #1, squash-merged)
- [ ] E. Hardware bring-up as parts arrive (C3 boards, CAN termination, bucks, cells). Parts arrived 2026-10-10; the cells 2026-10-21 (bench PSU until Phase 5). E.2 done 2026-10-14 (all 5 adapters terminated). E.3 deferred: check each buck before anything connects to its output
- [ ] F. Chassis prep + motor/encoder bench tests: teardown (2-deck chassis; first chassis done 2026-10-14, then dropped), motor resistance and 6 V spin (done 2026-10-15: R on 2, spin on all 5), encoder pinout (done 2026-10-15), encoder 3.3 V check (done 2026-10-16 on the spare), fit check, mount 4 motors (mechanical only; added 2026-10-11, trimmed 2026-10-14)
- **Exit:** from a clean clone, one repo builds and flashes a hello-world onto a C3 and onto the ESP32-CAM, and CI builds both on push. (E and F are not exit blockers; F.2–F.4 on the spare motor are needed before Phase 1.)
- Open items moved out 2026-10-17 (details stay in `phase-0-foundations.md`): F.1, F.5, F.6 → before Phase 3; E.1 → Phase 3; E.3, E.4 → Phase 5.
- **Status:** complete (2026-10-17)

### Phase 1: One wheel node on the bench
Detail: [`phase-1-one-wheel-node.md`](phase-1-one-wheel-node.md)
- [x] Detailed planning pass (approved 2026-10-17)
- [x] Uses the bench spare motor (5th motor, tested in Phase 0 F); the chassis motors stay mounted
- [x] Encoder counting in a GPIO interrupt, 4× quadrature decoding (the C3 has no PCNT): item C done 2026-10-29 (PR #5)
- [x] DRV8833 PWM via LEDC (item D): D.1 drive and D.2 protections done (PR #6, bench check passed 2026-10-31); D.3 speed and telemetry done (PR #7, merged 2026-11-01); D.4 measurements all done, the firmware for 4–5 in PR #8 (merged 2026-11-01); slow decay chosen
- [x] Measure with firmware (moved from Phase 0 F.4): counts per output revolution (done 2026-10-29, C.3: 4386 by hand, expected 4320 in 4× mode). No-load speed at full PWM: can't be measured, because the firmware caps the duty at 80 %; at the cap it is 105 rpm (D.4.2, 2026-11-01). The left/right direction convention moved to Phase 3, where all four wheels are mounted (user, 2026-11-03)
- [x] Speed measurement, then a PI speed controller: speed measurement done (D.3); PI done and bench-checked 2026-11-01, PR #9 merged 2026-11-03
- [x] Commands over USB serial (temporary): item B done 2026-10-20 (PR #2), with CSV telemetry, host tests in CI and the `plot_run.py` / `send_cmd.py` tools
- **Learning:** embedded control. **Exit:** the wheel holds a commanded speed under finger-drag load and reports actual speed.
- **Status:** complete 2026-11-03. Exit met 2026-11-01: 60 rpm held under a finger on the wheel and reported live (E exit test).

### Phase 2: CAN bring-up + gateway v0
- [x] ESP32-CAM and one C3 over TWAI; 120 Ω only at the two end nodes; decode frames in PulseView (B; frames decoded on the analyzer in the E bus check, progress 2026-11-30/12-01)
- [x] Verify which ESP32-CAM GPIOs are free for TWAI (see Risks): TX GPIO14, RX GPIO13 (B, 2026-11-05)
- [x] First text commands (`DRIVE`, `STOP`, `STATUS`) on the gateway UART, with a transport-independent parser (reuse `components/tiny_cmd` from Phase 1): `tiny_console` (C), `DRIVE`/`STOP`/`WHEEL` (E, on the branch)
- [ ] Fail-safe from the start: heartbeat plus setpoint timeout. The wheel's 100 ms setpoint timeout and its latch are done and bench-checked (E); the gateway sees a silent wheel only as a growing `age_ms` and doesn't act on it yet. Gateway-side heartbeat action moved to Phase 3 (user, 2026-12-10): the Phase 2 exit only needs the wheel to stop; tick this box at F with that note
- **Learning:** CAN protocol, arbitration, termination. **Exit:** a typed command spins the bench wheel, and pulling the CAN wire stops it within a defined timeout.
- **Status:** in progress (plan `phase-2-can-bring-up.md` approved 2026-11-04)

### Phase 3: Protocol spec + four nodes
- [ ] **Before starting:** Phase 0 F.1 (strip the 2-deck chassis) and F.5 (fit check, incl. pod space and middle gap, which confirm wiring option D for the harness), then F.6 (mount the 4 motors). Moved from Phase 0 on 2026-10-17
- [ ] **Host tests for the CAN arbitration (user, 2026-12-10), first code item, before the four-node work touches `drive.c`; may also go right after Phase 2 F.** Today SAFE-02/04/05 are bench-only, so CI can't catch a regression in them.
  1. Wheel: move the state machine behind `drive_can_setpoint()` (console priority, setpoint-timeout latch, STOP hold, re-arm on 0, clearing a CAN stall) out of `drive.c` into a pure component, the way `tiny_motor` is pure and `drive.c` is its hardware shell. Table-test every transition on the host, with mutants in `mutate.py`.
  2. Gateway: the same for `can_link.c`'s status decoding and drive end (time, `STOP`, stall).
  3. Optional: `can_node.c`'s `handle_frame` checks (ID, exact DLC, range → bad frame).
  4. Not planned: `tiny_can` against a fake TWAI driver. It would test our guess of the driver bug, not the driver; the RX-wire pulls cover it.

  Because this refactors bench-verified safety code, re-run E.3a/E.3b and the bus-loss check after it, and add the host tests to the SAFE rows in `docs/requirements.md`.
- [ ] Phase 0 E.1 (moved 2026-10-17): flash the hello-world on every C3 and label the boards FL/FR/RL/RR/spare
- [ ] Write the spec: message catalog, ID/priority allocation, node addressing, error and bus-off handling
- [ ] Reconsider generated mutation testing (Mull, Dextool, universalmutator; see `test/README.md`) for the `protocol` packing code, alongside the hand-picked mutants in `mutate.py` (user request 2026-10-30)
- [ ] Termination: all 5 adapters have a 120 Ω terminator fitted (Phase 0 E.2). It is a fixed SMD resistor marked "121", beside the "120R" silkscreen label, with no jumper (the 2-pin header is just a second CANH/CANL connector), so lift one end of the resistor on the 3 adapters that aren't at the bus ends. Use the 2-pin headers for daisy-chaining the harness. Then, with the bus unpowered, measure about 60 Ω between CANH and CANL across the whole bus.
- [ ] Left/right direction convention (moved from Phase 1, user 2026-11-03): the motors on the two sides are mirrored, so "positive duty = forward" can hold on one side only. Decide where the per-side sign lives (node setting in NVS, or the gateway's skid-steer mixing) and check each wheel's direction once mounted
- [ ] Four wheel nodes plus the gateway on a bench harness, all on one firmware image with node identity in NVS
- [ ] Gateway heartbeat action (moved from Phase 2, user 2026-12-10): the gateway notices a silent wheel (status older than N ms), ends any drive, reports the wheel as lost and stops the other wheels, which is part of this phase's exit ("losing any single node stops the whole car")
- [ ] Live gateway monitor (user request 2026-12-09): an interactive tool like `live.py`, on the gateway's port, with one panel per wheel (speed vs setpoint, mode and faults, status age, frame rate, counter gaps) and a bus-wide top bar (state, bus errors, monitor drops). Decide first how the data fits the 115200-baud console (about 400 monitor lines/s, and 4 wheels at 50 Hz both ways is about that much): a per-wheel summary line from the gateway at ~10 Hz (preferred), a faster UART, or `WHEEL` polling only. Move the screen pieces shared with `live.py` (plot, console, input line) into a shared module first, no copied code
- **Learning:** protocol design, failure detection. **Exit:** skid-steer commands drive all four wheels correctly, and losing any single node stops the whole car.
- **Status:** pending

### Phase 4: Clock sync + coordinated actions
- [ ] Choose a sync algorithm (candidate: PTP-style two-step SYNC + FOLLOW_UP)
- [ ] Scheduled "execute at time T" actions: synchronized blinkers, coordinated start/stop
- **Learning:** distributed clock sync. **Exit:** blinker edges on all four corners line up within a measured bound on the logic analyzer.
- **Status:** pending

### Phase 5: Power system + chassis integration
- [ ] Motors are already mounted (Phase 0 F.6, done before Phase 3); this phase does the electrical integration
- [ ] Phase 0 E.3 and E.4 (moved 2026-10-17): check each MP1584 buck output before anything connects to it (method in `phase-0-foundations.md`); check and charge the 18650 cells. The buck rule applies earlier if any bench setup uses a buck first
- [ ] Move from bench breadboards to soldered wiring: each side pod (option D) on a perfboard, the C3 in female headers (socketed), plug-in connectors (JST-type) between modules, heat shrink and tie-downs at every joint; motor power on heavier wire with soldered or screw-terminal joints (may be replaced by carrier PCBs, open option: `option-wheel-node-pcb.md`; perfboard order on hold until decided)
- [ ] Battery chain: 2S holder with PCM → fuse → switch → 5 V buck logic rail and motor rail, with bulk and motor caps
- [ ] Measure stall and start current
- [ ] Energy returned to the motor rail (noted 2026-11-01, Phase 1 D.4 added fast decay): in fast decay the motor current flows back into the supply during every PWM off-time, and any decay mode does the same when a spinning motor is reversed or braked hard. On the bench PSU at no load it is a few tens of mA for microseconds. On the battery the cells normally absorb it, but if the PCM, fuse or switch opens while the motors turn, it can only charge the bulk caps and VM rises. Check before driving on the battery: VM stays below the DRV8833's 10.8 V maximum (2S full = 8.4 V, 2.4 V margin) during reversals and with the switch opened mid-run (logic analyzer can't see it: use the meter's peak/min-max or a scope if available), and size the bulk caps for it. The car uses slow decay (decided 2026-11-01 from D.4.5), so the per-pulse return is small; reversals, hard braking and an opened switch remain
- [ ] Battery voltage through a divider into one node's ADC; low-battery shutdown on top of the PCM hardware cutoff
- **Learning:** power and battery safety. **Exit:** the car drives on the floor on battery power (UART-tethered), the fuse holds on starts, and the car stops itself below a set voltage threshold.
- **Status:** pending

### Phase 6: Wireless control
- [ ] Same text protocol over a TCP socket on the ESP32-CAM's WiFi
- [ ] The operator-link watchdog stops the car on disconnect
- **Exit:** the car drives untethered, and killing the laptop connection stops it within a defined timeout.
- **Status:** pending

### Phase 7: Video data plane
- [ ] Camera streaming alongside the gateway duties
- [ ] Isolate the control plane: task priorities and core pinning on the dual-core ESP32
- **Learning:** control/data plane separation. **Exit:** with streaming active, control latency and fail-safe timing still meet the Phase 2/6 bounds.
- **Status:** pending

Order note: Phases 4 and 5 can swap. Driving on the floor sooner is more motivating; syncing first keeps everything on the bench longer.

Future (not committed): image processing, an Android app, a Raspberry Pi CAN sniffer, custom PCBs. A carrier PCB for the wheel nodes is an open option, discussed 2026-11-14, not decided: [`option-wheel-node-pcb.md`](option-wheel-node-pcb.md) (if adopted, it replaces the Phase 5 perfboards and may move to Phase 3).

## Key Questions
1. How is node identity assigned: NVS written at provisioning, or strap pins? (Phase 3)
2. ~~Which CAN bitrate?~~ Resolved: 500 kbit/s (Phase 2 step B, 2026-11-04).
3. Which clock-sync algorithm? (Phase 4)
4. Which node measures battery voltage? (Phase 5)
5. ~~Which ESP-IDF version to pin?~~ Resolved: v6.1 (see Decisions).
6. Where else can host tests keep docs from going stale (docs checked against code or specs, like the `tiny_proto` README vs the DBC)? Reminder from the user (2026-11-04): look for more candidates in each phase planning pass and at the end of Phase 2.

## Risks (settle in phase plans)
- **ESP32-CAM GPIO scarcity (likely, unverified):** the camera uses most pins, so TWAI probably needs pins freed from the SD-card interface. Some of those are boot-strapping pins (GPIO12, GPIO2). Verify in Phase 2.
- **Gateway overload:** camera + WiFi + CAN + UART on one ESP32. Measure in Phase 7.
- **Current budget (worse than planned):** the first two motors measure R ≈ 3.0 / 3.1 Ω (Phase 0 F.2, 2026-10-14), so stall ≈ 2.8 A per motor at 8.4 V and ≈ 11 A for 4. The listing's 0.82 A was wrong, or quoted at a lower voltage. That is far above the PCM's 3 A continuous rating and the planned 5 A fuse, and above the DRV8833's per-channel rating (about 1.5 A continuous / 2 A peak; check the datasheet for its overcurrent behavior). Phase 1 and Phase 5 must plan current limiting (e.g. a PWM duty cap, soft-start ramps, stall detection from the encoder) and revisit the fuse and PCM choice. Phase 1 part: 80 % duty cap, slew ramp and latched stall trip in item D (PR #6; bench check passed 2026-10-31, values to revisit with the D.4 data).
- **Encoder interrupt load (new 2026-10-17):** with no PCNT, every encoder edge interrupts the single C3 core (estimated 8–14 k/s at full speed). Together with CAN interrupts from Phase 2 it must leave the control loop on time. Measured in Phase 1 item D; fallback 2× decoding.
- **ESP-IDF TWAI API:** it has changed across IDF versions. Verify against the pinned version before writing code.

## Decisions Made
| Decision | Rationale |
|----------|-----------|
| ESP-IDF (C, FreeRTOS) on all nodes | Native TWAI driver and FreeRTOS tasks, the best fit for the embedded and distributed-systems learning goals |
| SN65HVD230 transceivers (3.3 V) | Already owned; connect directly to ESP32 GPIO |
| First operator interface: line-based ASCII commands over UART | A web UI is too big for a first step; text commands are easy to type and to script |
| Transport-independent command parser | The same command layer moves to a WiFi TCP socket (Phase 6) unchanged |
| ESP32-CAM is the gateway from day one (UART via its expansion board) | User choice; avoids migrating the gateway role later |
| Gateway sends setpoints; each wheel node closes its own speed loop | Keeps the control loop local and CAN traffic low; matches the ECU model |
| One firmware image for all wheel nodes; identity in NVS (assumed) | Avoids four builds; to be confirmed in Phase 3 |
| Top-level roadmap: phases 0–7 as above | Approved 2026-09-28 |
| ESP-IDF **v6.1**, allowing 6.1.x patches | Current release. The new TWAI driver (`esp_driver_twai`) has the same API in 5.5 and 6.1, so the choice was about avoiding a later 5→6 migration |
| Use the **new** TWAI driver (`esp_twai.h`/`esp_twai_onchip.h`), never the legacy `driver/twai.h` | Legacy is deprecated in 6.1, and the two must not be mixed |
| Native IDF install per machine; the component-manager `idf` constraint enforces the version at build time | Easiest flashing; version drift across machines fails fast |
| Two IDF projects plus shared `components/`, target locked via `sdkconfig.defaults` | Different chips and apps; a clean clone builds without `set-target` |
| CI: GitHub Actions, `espressif/idf:v6.1` container, build only | Free for public repos on standard runners; no artifacts, to avoid storage quota |
| Mechanical chassis prep pulled forward into Phase 0 (item F); no electronics in the chassis until Phases 1–3 settle wiring | Surfaces fit problems early, while a reorder is cheap; avoids rework of an unplanned harness (2026-10-11) |
| Phase 0 F trimmed: counts/rev, no-load speed and direction convention move to Phase 1 (measured by firmware); F.2 drops the 8.4 V and reverse runs; E.3 deferred until first buck use | Keep in Phase 0 only what protects hardware or must precede mounting; Phase 1 measuring them is a good encoder-counting exercise. Cost: no independent no-firmware reference, unless the optional hand count is done (2026-10-14) |
| Phase detail plans live in separate `phase-N-*.md` files next to `task_plan.md` | Keeps the top of `task_plan.md` (what the hooks inject) short |
| Switch to the wider 2-deck acrylic 4WD kit, flipped: motors on the underside, the whole top face for electronics (2026-10-15) | Wider, many more holes and slots, standoffs for a second deck; flipping raises ground clearance. Cost: the 2 motors mounted on the first chassis come off; F.1/F.5/F.6 restart (mechanical only) |
| Wiring: breadboards on the bench for Phases 1–4 (PSU powered); soldered perfboard per pod from Phase 5 (2026-10-15; "per node" revised to "per pod" by the layout decision below) | Breadboards suit the rewiring of the bench phases. Vibration and battery current start in Phase 5, where loose jumpers would cause intermittent faults. Motor power never goes through breadboard strips (contacts ~1 A, stall ~2.8 A). Soldered nodes keep the C3 socketed and modules on connectors so a node stays replaceable |
| Wiring layout: option D, two side pods (left FL+RL, right FR+RR) between the wheels, wired the option B way: a 4-wire bus cable (5 V, GND, CANH, CANL; JST-XH) gateway → left pod → right pod, and a motor power star from a central WAGO pair to a WAGO 221-413 on each pod (2026-10-15) | Only 2 boards, which fits the space limit; short motor cables; the same harness carries over from bench to car. Motor current stays off breadboard strips. Bus order is tentative until Phase 3. Fallback if the F.5 middle gap is too small: option C, a stripboard backplane on the upper deck. Options, cable list and wire types: `docs/design/wiring-options.html` |
| Git workflow: firmware, CI and build changes go on a branch with a PR to `main`, CI must pass, squash-merge; planning files, bench logs and docs are committed straight to `main` (2026-10-16). No branch protection for now. From 2026-10-22 the user reviews, approves and merges every PR; Claude opens PRs but never merges | PRs give a CI gate and a per-feature record where a mistake would break the build; docs-only commits gain nothing from a PR. Starts with item D, so the first PR also proves the workflow runs. User merges: they want to understand the code before it lands |
| Phase 0 open items moved to the phases that need them (2026-10-17): F.1/F.5/F.6 before Phase 3, E.1 to Phase 3, E.3/E.4 to Phase 5; Phase 0 marked complete | Phase status stays honest. The fit check stays ahead of the Phase 3 harness, which depends on wiring option D. E.1 has no seller-protection urgency (boards owned a long time) |
| Encoder sign flipped so positive duty gives positive counts and rpm (2026-11-01, user decision, Phase 1 E) | One sign convention for duty, counts and speed, so the controller and the future CAN setpoint need no sign juggling. Done in `encoder.c` (B fed as the decoder's first channel); logs from before have the opposite sign |
| PI gains in float, changed live with `SET`, shown by a separate `GAINS` command (2026-11-01, user decisions, Phase 1 E) | The C3 has no FPU but 100 float PI steps per second are negligible; decimal gains are easier to reason about. `GAINS` keeps `STATUS` at 122/128 bytes |
| Slow decay for the motor PWM (2026-11-01, user decision from Phase 1 D.4.5) | Speed is linear in duty down to 5 % (≈ 1.37 rpm/%), so the PI controller sees a nearly constant gain; fast decay does nothing below ≈ 45 % and is ≈ 3 rpm/% above it, and it returns energy to the supply on every pulse. `DECAY FAST` stays as a measurement command |
| Wheel-node encoders counted by a GPIO interrupt with 4× quadrature decoding (2026-10-17) | The ESP32-C3 has no PCNT peripheral (IDF v6.1 `soc_caps.h`). Full resolution and missed-edge detection; CPU load measured in Phase 1, fallback 2× |
| Phase 1 tooling: hardware-free logic with host unit tests in CI (CMake + Unity); telemetry as CSV over USB, plotted by `tools/plot_run.py` (2026-10-17) | Control and parser bugs found on the PC; saved runs make tunings comparable |
| Telemetry values sent as scaled integers, unit in the column name (e.g. `sine_milli` = value × 1000) (2026-10-20) | No float formatting on the node: cheaper and shorter lines at 100 Hz; the suffix tells the reader how to scale back |
| Host tests are themselves checked by hand-picked mutation tests (`test/host/mutate.py`, deliberate bugs that a test must catch), run in CI (2026-10-28) | Proves each test can fail; the first run found two test gaps. Hand-picked, not generated, so a clean run doesn't prove the tests complete |
| Each wheel-node GPIO is defined once, in `firmware/wheel_node/main/pins.h`; the reasons stay in the Phase 1 pin map (2026-10-29) | One place to change a pin; the plan keeps the why |
| `PyQt6` pinned in `tools/requirements.txt` as matplotlib's window backend; `plot_run.py` prints a clear message when no window can open (2026-10-20) | A fresh clone must open the plot without extra system packages (Fedora lacks `tkinter` by default). Cost: ~260 MB in the venv, desktop only |
| Release tags stay short from Phase 2 on: `v0.3`, `v0.4`, … (no description in the name; it goes in the tag message) (user, 2026-11-29) | IDF cuts the app version (`git describe --dirty`) to 31 characters (`esp_app_desc_t.version` is `char[32]`). With `v0.2-one-wheel-node` the `-dirty` mark is always cut off, so `STATUS` and bench logs can't tell an uncommitted build. `v0.3-NNN-gXXXXXXX-dirty` is 23 characters. The two existing tags stay; builds before the next tag still lose `-dirty` |

## Errors Encountered
| Error | Attempt | Resolution |
|-------|---------|------------|
|       |         |            |
