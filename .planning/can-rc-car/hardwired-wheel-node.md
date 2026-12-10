# Build sheet: one hard-wired wheel node (no breadboard)

Status: **draft for the user's review** (written 2026-12-10). Nothing gets built until the user approves it and answers the [open questions](#open-questions).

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

## What you need (all owned)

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
| 1 nF ceramic capacitor (marked `102`) | 2 | encoder filter; see [open question 1](#open-questions) |
| 470 µF 50 V electrolytic | 1 | bulk cap at the driver |
| 100 nF ceramic (marked `104`) | 2 | at the driver's VM, and across the motor outputs |
| Heat-shrink, heat gun, soldering iron, double-sided foam tape | | |

## The node at a glance

```mermaid
flowchart LR
    PSU["Bench PSU<br/>7.4 V, 1.5 A limit"]
    subgraph NODE["Hard-wired wheel node"]
        direction LR
        CAN["CAN adapter<br/>SN65HVD230"]
        C3["ESP32-C3<br/>Super Mini"]
        DRV["DRV8833<br/>module"]
        HUB(("GND hub<br/>WAGO 221-415"))
        RC["2 x RC filter<br/>1 kΩ + 1 nF"]
    end
    MOTOR["Motor + encoder"]
    GW["Gateway<br/>orange breadboard"]
    LA["Logic analyzer"]
    PC["PC, USB"]

    PSU -- "VM, 20 AWG red/black, via WAGO" --> DRV
    C3 -- "AIN1, AIN2, STBY" --> DRV
    DRV -- "AO1, AO2 (motor + / -)" --> MOTOR
    MOTOR -- "A, B, twisted with GND" --> RC
    RC -- "GPIO6, GPIO20" --> C3
    C3 -- "TX GPIO4, RX GPIO3, 3V3" --> CAN
    CAN -- "bus pigtail: 5 V, GND, CANH, CANL" --> GW
    C3 -. "debug pigtails" .-> LA
    PC -- "USB: power + console" --> C3
    C3 --- HUB
    DRV --- HUB
    CAN --- HUB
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
- **Load:** the encoder's push-pull outputs see at most 3.3 mA while charging 1 nF through 1 kΩ, which is fine. The C3's internal pull-up stays on (`encoder.c`); with 1 kΩ in series it changes nothing.
- These are starting values. The bench runs check them: the counts per turn must match the breadboard node, and the analyzer shows the rounded edges.

## Build order
1. **Check the spare modules.** Find the C3's GPIO and 3V3/GND/5V pins, the DRV8833's pins and the adapter's pins on their silkscreens. A photo of each side helps me check them against this sheet.
2. **Plan the motor connection.** Make sure the motor cable unplugs at the motor's encoder board, so the node can keep this cable. Decide where to cut off its Dupont ends ([open question 3](#open-questions)).
3. **Lay the three modules out** on the bench as in [Layout](#layout) and cut every wire to length before soldering anything.
4. **Solder the logic links L1–L9 and the GND hub.** Slide heat-shrink on before each joint. Solder near the base of each header pin so the tips stay free for clips.
5. **Encoder:** split the motor cable and twist the encoder group. Fit the inline 1 kΩ resistors, then the two 1 nF caps at the C3 pins (E1–E6).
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
| R5 | C3 GPIO6 ↔ GND, GPIO20 ↔ GND | not ≈ 0; high or slowly climbing | cap present, not shorted |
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
   - **Optional, to separate wiring from filter:** run the new node once before fitting the 1 nF caps (resistors in, caps not yet soldered), then again with them.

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
1. **1 nF capacitors (`102`): do you have them?** If not, these give the same τ: 100 Ω + 10 nF (`103`), or 2.2 kΩ + 470 pF (`471`). 100 nF (`104`) is far too big: τ = 100 µs would swallow real edges.
2. **How many 4-pin JST-XH pairs are left?** This needs 3. With only 2, drop DBG-CAN: the C3's frames can also be seen at the gateway on D2.
3. **Motor cable:** I'd cut the Dupont ends off one cable and solder it into the node. The 6-pin plug at the motor's encoder board then becomes the motor connector, and the cable stays with the node. Is that OK, and which motor's cable? It has to unplug at the motor (please check). Dupont ends pushed onto bare pins would be loose contacts again, which is the problem we're removing.
4. **Is this a Phase 2 item before F?** Then F runs on this node, which reverses decision 1 of 2026-12-10 (F on the current wiring).
5. **Where the 100 nF across the motor goes:** at the driver (P7, as on the bench) or soldered right at the motor's terminals, where brush noise starts. The motor end is better for noise but modifies the motor; I'd keep it at the driver for this build unless the comparison still shows motor-noise spikes.

## If adopted: plan changes
- `task_plan.md`: a Phase 2 item "hard-wired wheel node" before F, linking here. Phase 5's "move to soldered wiring" points here as the pattern.
- `phase-2-can-bring-up.md`: F runs on this node, and step 10 is then a real SAFE-03 check.
- `docs/can-rc-car-parts-list-final.md`: nothing to buy, unless question 1 or 2 says otherwise.
