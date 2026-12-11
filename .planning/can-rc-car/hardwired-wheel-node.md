# Build sheet: one hard-wired wheel node (no breadboard)

Status: **approved for building (user, 2026-12-11)**, as a hands-on break from coding. Written 2026-12-10; the user's answers are under [Open questions](#open-questions). Questions 1 (filter capacitors) and 3 (motor cable) are still open, and neither blocks starting.

## Why
The E.5 stress check found short spikes on the encoder lines: about 110 per 2 s at 80 % duty. In 2 of 7 flood runs they caused invalid transitions (findings, "Encoder glitches under load"). About half of the spikes line up with CAN edges and the rest are probably motor PWM. The breadboard node's long loose jumpers make both kinds of pickup easy. This node replaces the breadboard with short soldered wires, connectors and an RC filter. It then answers one question on the bench: **does better wiring remove the glitches?** If it does, the same build is the pattern for the four car nodes.

The breadboard node stays exactly as it is (user, 2026-12-10). It is the reference: both nodes run the same tests with the same motor.

## Glossary
- **Harness / point-to-point wiring:** modules joined directly by wires and connectors, with no board.
- **Pigtail:** a short cable with a connector already crimped on one end. Ours are JST-XH, 4-pin, in male/female pairs.
- **Netlist:** the list of every connection, written as "this pin ↔ that pin".
- **WAGO 221:** a lever connector that clamps several wires together without solder.
- **Heat-shrink:** a plastic sleeve that shrinks around a solder joint when heated. It insulates the joint and stiffens it.
- **Strain relief:** anything that keeps a wire from bending right at its solder joint, which is where solid wire breaks.
- **RC low-pass filter:** a series resistor R and a capacitor C to GND. It passes slow changes (real encoder edges) and smooths out fast ones (spikes). Its time constant **τ = R·C** is roughly how long it takes to follow a step.
- **Bulk capacitor:** a large capacitor (here 470 µF) on the motor supply. It supplies the motor's current spikes so the supply voltage doesn't dip.
- **Debug connector:** a connector that stays on the node only so the logic analyzer can plug in.
- **Star ground:** all grounds meet at one point. Then the motor's return current doesn't flow through the wires the logic uses as its 0 V reference.

## What you need (all owned, except where marked)

| Item | Qty | Use |
|---|---|---|
| ESP32-C3 Super Mini (spare, headers on) | 1 | the node's MCU |
| DRV8833 module (spare) | 1 | motor driver; solder its header first if it has none |
| CAN adapter, SN65HVD230 (spare) | 1 | CAN transceiver |
| Motor cable from a second motor (the 6-wire cable that plugs into the motor's encoder board) | 1 | motor + encoder; see [open question 3](#open-questions) |
| JST-XH 4-pin pigtail pairs | 3 | bus, debug-encoder, debug-CAN |
| WAGO 221-415 (5-port) | 1 | ground hub |
| WAGO 221-413 (3-port) | 2 | joining the PSU leads, bench only |
| 22 AWG solid core: black, red, orange, yellow, brown, white, purple, green, blue | short pieces | links between modules |
| 20 AWG silicone stranded, red + black | ≈ 20 cm each | motor supply (VM) |
| 1 kΩ resistor | 2 | encoder filter |
| Small ceramic capacitor: 1 nF (`102`), or 10 nF (`103`) / 470 pF (`471`) with a matching resistor | 2 | encoder filter, fitted last; **not known to be owned**, see [open question 1](#open-questions) |
| 470 µF 50 V electrolytic | 1 | bulk cap at the driver |
| 100 nF ceramic (marked `104`) | 2 | at the driver's VM, and across the motor outputs |
| Heat-shrink, heat gun, soldering iron, double-sided foam tape | | |

## The node at a glance

```mermaid
flowchart LR
    psu["Bench PSU<br/>7.4 V, 1.5 A limit"]
    subgraph node ["Hard-wired wheel node"]
        direction LR
        can["CAN adapter<br/>SN65HVD230"]
        c3["ESP32-C3<br/>Super Mini"]
        drv["DRV8833<br/>module"]
        hub(["GND hub<br/>WAGO 221-415"])
        rc["2 × RC filter<br/>1 kΩ + 1 nF"]
    end
    motor["Motor + encoder"]
    gw["Gateway<br/>orange breadboard"]
    la["Logic analyzer"]
    pc["PC, USB"]

    psu -->|"VM, 20 AWG red/black, via WAGO"| drv
    c3 -->|"AIN1, AIN2, STBY"| drv
    drv -->|"AO1, AO2 to the motor"| motor
    motor -->|"A, B, twisted with GND"| rc
    rc -->|"GPIO6, GPIO20"| c3
    c3 -->|"TX GPIO4, RX GPIO3, 3V3"| can
    can -->|"bus pigtail: 5 V, GND, CANH, CANL"| gw
    c3 -.->|"debug pigtails"| la
    pc -->|"USB: power + console"| c3
    c3 --- hub
    drv --- hub
    can --- hub
```

## Layout
Put the three modules in a row with the C3 in the middle, since it talks to both:

```
  bus pigtail ──[ CAN adapter ]──[ C3 Super Mini ]──[ DRV8833 ]── VM pigtail (20 AWG)
                                  USB faces out        logic row │ power row
  debug pigtails ──────────────────┘                    (left)   │ (right: VM, GND, AO1, AO2)
                                                                 └── motor pair to the motor
  encoder group (A, B, GND, V) runs along the LOGIC side to the C3; the motor pair stays on the POWER side
```

- The motor cable splits at the driver end. Its red outer (`+`) and black (`−`) wires go to AO1/AO2 on the driver's power row. The other four (yellow GND, green A, blue B, inner red V) run along the opposite edge to the C3. Twist those four loosely together, about one twist per 2 cm, so GND runs right next to A and B.
- The bus and debug pigtails leave from the C3/adapter end, away from the motor pair.
- Keep the C3's USB port and its BOOT/RESET buttons uncovered.
- Wire lengths below are targets. Shorter is better wherever the modules allow.

## Netlist

Pins come from `firmware/wheel_node/main/pins.h`. DRV8833 pin names are from findings ("DRV8833 module"). Before soldering, check every label on *your* spare modules: they are read off the silkscreen, and boards from different sellers can differ.

### Logic links (22 AWG solid)

| # | From | To | Color | Length |
|---|---|---|---|---|
| L1 | C3 GPIO5 | DRV AIN1 | orange | 3–6 cm |
| L2 | C3 GPIO7 | DRV AIN2 | yellow | 3–6 cm |
| L3 | C3 GPIO10 | DRV STBY | brown | 3–6 cm |
| L4 | C3 GPIO4 (TX) | adapter CTX | white | 3–5 cm |
| L5 | C3 GPIO3 (RX) | adapter CRX | purple | 3–5 cm |
| L6 | C3 3V3 | adapter VCC (3V3) | red | 3–5 cm |
| L7 | C3 GND | GND hub | black | ≤ 5 cm |
| L8 | DRV GND (left row, bottom pin) | GND hub | black | ≤ 6 cm |
| L9 | adapter GND | GND hub | black | ≤ 5 cm |

### Encoder (the motor cable's own wires, then the filter)

| # | From | Through | To | Notes |
|---|---|---|---|---|
| E1 | cable green (A) | 1 kΩ inline, in heat-shrink, ≤ 3 cm from the C3 | 22 AWG green → C3 **GPIO6** | |
| E2 | cable blue (B) | 1 kΩ inline, in heat-shrink, ≤ 3 cm from the C3 | 22 AWG blue → C3 **GPIO20** | |
| E3 | 1 nF | | between C3 GPIO6 and C3 GND | solder at the pins themselves; if the pins are on opposite edges, extend one leg with a short wire in heat-shrink |
| E4 | 1 nF | | between C3 GPIO20 and C3 GND | same |
| E5 | cable inner red (V) | | C3 3V3 | **never the outer red: that's motor +** |
| E6 | cable yellow (GND) | | GND hub | |

The green and blue 22 AWG wires match the cable's own colors for A and B, and the analyzer's habit (A green, B blue).

### Motor power (20 AWG and the motor cable)

| # | From | To | Notes |
|---|---|---|---|
| P1 | PSU + (via WAGO 221-413) | DRV VM | 20 AWG red |
| P2 | PSU − (via WAGO 221-413) | DRV GND (right row, next to VM) | 20 AWG black. The motor's return current comes straight back here; it never flows through the logic grounds |
| P3 | 470 µF + / − | DRV VM / that same GND pin | legs as short as possible; **stripe (−) to GND**; tape the body down |
| P4 | 100 nF | DRV VM ↔ the same GND pin | next to the 470 µF |
| P5 | DRV AO1 | cable outer red (motor `+`) | **copy the bench node**: check which AO pin its motor `+` goes to and do the same, or the speed controller sees the wrong sign |
| P6 | DRV AO2 | cable black (motor `−`) | same check |
| P7 | 100 nF | DRV AO1 ↔ AO2 | as on the bench |

### GND hub (WAGO 221-415, next to the C3)
Its five ports: L7 (C3), L8 (DRV logic GND), L9 (adapter), E6 (encoder GND), D-ENC pin 1 (debug GND). The C3 GND pin itself carries L7 plus the two 1 nF legs. The adapter GND pin carries L9, the bus GND and the debug-CAN GND.

### Connectors (JST-XH 4-pin pigtails)

| Connector | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Node end soldered to |
|---|---|---|---|---|---|
| **BUS** | 5 V: **not connected**, end insulated in heat-shrink (see below) | GND | CANH | CANL | adapter GND, CANH, CANL (its 2-pin bus header) |
| **DBG-ENC** | GND | ENC A | ENC B | GPIO1 (ISR probe) | GND hub, C3 GPIO6, C3 GPIO20, C3 GPIO1 |
| **DBG-CAN** | GND | C3 TX | C3 RX | not connected | adapter GND, C3 GPIO4, C3 GPIO3 |

- **The BUS pin order (5 V, GND, CANH, CANL) is proposed as the project standard.** The Phase 3 harness uses the same order, so any node plugs into any bus socket.
- **Why 5 V isn't connected yet:** on the bench the C3 is powered by USB. Feeding 5 V from the bus into the C3's 5 V pin at the same time could push current back into the PC's USB port, depending on how the Super Mini joins those two (not checked). The 5 V wire gets connected in Phase 5, when the battery's 5 V buck feeds the bus and USB is unplugged.
- The pigtail wire colors are fixed by the pigtails. Write down the actual colors per pin once they're soldered (a small table in the progress log), so the analyzer side can be matched later.
- **The debug taps are at the C3 pins, after the filter**, so the analyzer sees what the C3 sees. Leave both debug connectors unplugged during normal runs.
- **Analyzer side:** on the mating halves, strip and tin the wire ends for the analyzer's clips. Channel map, unchanged from findings: D1 = C3 TX, D3 = ENC A, D4 = ISR probe, D5 = ENC B; D0 and D2 stay on the gateway.
- **Gateway side (bench):** the BUS pigtail's mating half. Tin its GND, CANH and CANL ends and plug them into the orange breadboard's rows where the gateway adapter's CANH, CANL and GND are. Insulate its 5 V end.

## The encoder filter: why 1 kΩ + 1 nF
- τ = 1 kΩ × 1 nF = 1 µs.
- **Spikes:** the measured spikes are under 1 µs. A full 0 → 3.3 V spike lasting t µs only reaches 3.3 × (1 − e^(−t)) volts. The C3 reads "high" above about 2.5 V (from memory of the datasheet, not re-checked), which takes about 1.4 µs. So spikes under about 1 µs no longer register, and spikes of the opposite polarity behave the same way.
- **Real edges** get about 0.7 µs of delay to the switching point, the same on A and B, so the A/B order is kept. The closest real A↔B spacing measured is 4.4 µs (findings), 4× τ or more.
- **Load:** a push-pull output sees at most 3.3 mA while charging 1 nF through 1 kΩ, which is fine. findings only say "push-pull or internally pulled up". If the encoder pulls its outputs up through a resistor instead, rising edges get slower than computed here; the analyzer check after fitting the caps shows this. The C3's internal pull-up stays on (`encoder.c`); with 1 kΩ in series it changes nothing.
- These are starting values. The bench runs check them: the counts per turn must match the breadboard node, and the analyzer shows the rounded edges.

## Build order
1. **Check the spare modules.** Find the C3's GPIO and 3V3/GND/5V pins, the DRV8833's pins and the adapter's pins on their silkscreens. A photo of each side helps me check them against this sheet.
2. **Plan the motor connection.** Make sure the motor cable unplugs at the motor's encoder board, so the node can keep this cable. Decide where to cut off its Dupont ends ([open question 3](#open-questions)).
3. **Lay the three modules out** on the bench as in [Layout](#layout) and cut every wire to length before soldering anything.
4. **Solder the logic links L1–L9 and the GND hub.** Slide heat-shrink on before each joint. Solder near the base of each header pin so the tips stay free for clips.
5. **Encoder:** split the motor cable and twist the encoder group. Fit the inline 1 kΩ resistors (E1, E2, E5, E6). Leave the two caps at the C3 pins (E3, E4) for later: they are soldered between a header pin and GND, easy to add after the first comparison, and only if the right value is on hand.
6. **Motor power:** VM and GND (20 AWG), the 470 µF + 100 nF at the driver, the motor pair and the 100 nF across AO1/AO2 (P1–P7).
7. **Connectors:** BUS, DBG-ENC and DBG-CAN. Insulate the BUS 5 V end. Add heat-shrink plus a dab of hot glue where each pigtail leaves a joint (strain relief).
8. **Tape the modules down** with double-sided foam tape onto a scrap of acrylic or cardboard for the bench. The final mounting on the chassis comes with the chassis work. Foam tape peels off if a module needs rework.

## Checks before power (unpowered: USB, PSU and bus all unplugged)
Use the resistance mode; the meter has no beep. "≈ 0" means below 1 Ω (the leads read about 0.2 Ω). Probe the header pins, not the wire insulation.

| # | Probe | Expected | Why |
|---|---|---|---|
| R1 | GPIO5↔AIN1, GPIO7↔AIN2, GPIO10↔STBY | ≈ 0 each | motor control links |
| R2 | GPIO4↔CTX, GPIO3↔CRX, 3V3↔adapter VCC | ≈ 0 each | CAN links |
| R3 | C3 GND ↔ DRV GND, adapter GND, BUS pin 2, DBG pins 1 | ≈ 0 each | one ground |
| R4 | encoder A pin at the motor connector ↔ C3 GPIO6; same for B ↔ GPIO20 | ≈ 1 kΩ (2 kΩ range) | resistor in place, A/B not swapped |
| R5 | C3 GPIO6 ↔ GND, GPIO20 ↔ GND | not ≈ 0; OL without the caps, high or slowly climbing with them | nothing shorted |
| R6 | encoder V pin at the motor connector ↔ C3 3V3 | ≈ 0 | encoder supply |
| R7 | **motor `+` ↔ encoder V** (the two reds) | OL (open) | **motor voltage must never reach the encoder** |
| R8 | 3V3 ↔ VM | OL | no supply cross |
| R9 | VM ↔ GND (red probe on VM) | climbs towards OL (the 470 µF charging) | no short, cap polarity |
| R10 | AO1 ↔ AO2, motor plugged in | ≈ 3–4 Ω | motor winding through the cable |
| R11 | BUS pin 3 ↔ pin 4 (CANH↔CANL) | ≈ 120 Ω | the adapter's terminator |
| R12 | BUS pin 1 (5 V) ↔ everything | OL | unconnected, as intended |
| R13 | neighbouring pins on each module header | OL | no solder bridges |
| R14 | look: the 470 µF stripe sits on GND | | polarity |

## Bench bring-up and tests
**Rules for the whole test session:**
- Only one wheel node on the bus at a time. Both would send status frame `0x180`, and two transmitters sending the same ID with different data cause bus errors. Three 120 Ω terminators would also leave only 40 Ω on the bus. To swap nodes, pull the breadboard node's CANH, CANL and GND jumpers at the orange breadboard and plug in the new node's BUS connector.
- Only one C3 on USB at a time, so the tools find the node at `/dev/ttyACM0` as usual.
- I ask before every step that moves the motor: PSU on, wheel free.

**Steps:**
1. **USB only** (no PSU, no bus):
   - Flash the same `wheel_node` build as the breadboard node.
   - Check `STATUS`.
   - Turn the wheel slowly by hand with `ENC` running: the position changes, invalid stays 0, and the same hand direction gives the same sign as on the breadboard node.
   - Measure 3V3 at the adapter and at the encoder V wire: ≈ 3.29 V.
2. **Bus plugged in** (breadboard node off the bus):
   - `CAN` on the node shows active, TEC/REC 0.
   - The gateway's `WHEEL` shows a small `age_ms`.
   - `CANDIAG` shows 5 free slots.
3. **First motor run** (ask first; PSU 7.4 V, 1.5 A limit):
   - `DUTY 20 2`: rpm must come out positive. `DUTY -20 2`: negative.
   - If the sign is wrong, STOP and recheck P5/P6 before any `SPEED` command. With a wrong sign the speed controller pushes the wrong way and drives to the duty cap; the cap and the stall trip limit it, but don't count on them.
4. **Regression,** as on 2026-12-09:
   - one open-loop point;
   - `SPEED ±60`;
   - `STOP` mid-run;
   - the stall trip (your hand on the wheel);
   - `DRIVE 50` from the gateway;
   - one bus-loss pull.
5. **The glitch comparison (the point of this build):**
   - **Setup, same for both nodes:** the same motor, the same PSU settings, the E.5 stress build on the node, and `can_probe` flooding on the gateway board.
   - **Runs per node:**
     - 2 × `DUTY 80 10` without the flood, then 10 × with the flood, recording `ENC` invalid after each;
     - then 2 flood runs with the analyzer on DBG-ENC (or the clips, on the breadboard node), counting spikes per 2 s.
   - **Wiring first, then filter:** the first comparison runs without the caps (resistors in, caps not soldered). If it already passes, the wiring alone removed the glitches. If not, fit the caps and run the comparison again.

### Pass criteria
- New node: **0 invalid in all 10 flood runs.** If nothing had changed (2 of 7 runs had invalids before), 10 clean runs in a row would happen by chance only about 3 % of the time.
- Analyzer: spikes per 2 s near 0, against about 110 on the breadboard node in the same session.
- Counts per wheel turn within ± 1 % of the breadboard node's (the filter doesn't eat real edges).
- Every regression check in step 4 passes.

### Results go to
- `progress.md`: test rows and the pigtail color table;
- `findings.md`: the glitch comparison;
- `docs/requirements.md`: SAFE-03, updated from ⚠️ if it passes.

## Open questions
Answers from the user, 2026-12-11.

1. **Filter capacitors: still open.** The filter needs a small capacitor, about 1 nF. The 470 µF caps are about 470 000 times bigger: with 1 kΩ, τ = 0.47 s, so the line would never get from low to high between two real edges, which come every 14 µs or so. The 100 nF (`104`) are still 100× too big. Candidates are small ceramic discs marked `102` (1 nF, with 1 kΩ), `103` (10 nF, with 100 Ω) or `471` (470 pF, with 2.2 kΩ). They aren't on the parts list, so they're probably not owned. Not blocking: the node is built and tested without them first (build step 5).
2. **JST-XH 4-pin pairs:** 10 on hand; this build uses 3. Answered.
3. **Motor cable: still open.** Each motor's 6-wire cable has a small plug at the motor end (into the encoder board) and 6 separate Dupont sockets at the other end, which push onto breadboard pins today. For this node, one cable gets its 6 Dupont sockets cut off and its wires soldered straight into the node. Then the only plug left is the one at the motor, which is a proper locked connector. Two things to check: (a) is there a spare cable, the one from the second motor? (b) does the cable unplug from the motor's encoder board, so one motor can be moved between the two nodes for the comparison?
4. **When:** build it now, as a hands-on break from coding (user). This doesn't change decision 1 of 2026-12-10: the breadboard node is left alone, so F still runs on it, and the comparison here feeds Phase 3.
5. **Where the motor's 100 nF goes:** decided, at the driver's AO1/AO2 pins, as on the breadboard node (P7). Background: the motor's brushes spark a little and put electrical noise on its two wires. A 100 nF cap across the two motor wires absorbs some of it. Soldering it directly onto the motor's terminals would absorb more, but modifies the motor, so it's kept as a later option if the comparison still shows motor noise.

## Plan changes
- `task_plan.md`: a pointer to this sheet as a side build next to F. Phase 5's "move to soldered wiring" points here as the pattern.
- `phase-2-can-bring-up.md`: no change; F runs on the breadboard node.
- `docs/can-rc-car-parts-list-final.md`: small ceramic caps for the filter, if the comparison without them still fails and none are on hand.
