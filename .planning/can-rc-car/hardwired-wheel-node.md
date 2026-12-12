# Build sheet: one hard-wired wheel node (no breadboard)

Status: **approved for building (user, 2026-12-11)**, as a hands-on break from coding. Written 2026-12-10; the user's answers are under [Open questions](#open-questions). No RC filter in this build (user, 2026-12-11: the small capacitors aren't on hand); it stays a later option, see [The encoder filter](#the-encoder-filter-a-later-option). Question 3 (motor cable) is still open.

## Why
The E.5 stress check found short spikes on the encoder lines: about 110 per 2 s at 80 % duty. In 2 of 7 flood runs they caused invalid transitions (findings, "Encoder glitches under load"). About half of the spikes line up with CAN edges and the rest are probably motor PWM. The breadboard node's long loose jumpers make both kinds of pickup easy. This node replaces the breadboard with short soldered wires and connectors. It then answers one question on the bench: **does better wiring alone remove the glitches?** If it does, the same build is the pattern for the four car nodes.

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
| DRV8833 module (spare) | 1 | motor driver, **no header** (user, 2026-12-11): each wire goes straight into its hole, one wire per hole |
| CAN adapter, SN65HVD230 (spare) | 1 | CAN transceiver |
| Motor cable from a second motor (the 6-wire cable that plugs into the motor's encoder board) | 1 | motor + encoder; see [open question 3](#open-questions) |
| JST-XH 4-pin pigtail pairs | 3 | bus, debug-encoder, debug-CAN |
| WAGO 221-415 (5-port) | 1 | ground hub |
| WAGO 221-413 (3-port) | 2 | joining the PSU leads, bench only |
| 22 AWG solid core: black, red, orange, yellow, brown, white, purple, green, blue | short pieces | links between modules |
| 20 AWG silicone stranded, red + black | ≈ 20 cm each | motor supply (VM) |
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
    end
    motor["Motor + encoder"]
    gw["Gateway<br/>orange breadboard"]
    la["Logic analyzer"]
    pc["PC, USB"]

    psu -->|"VM, 20 AWG red/black, via WAGO"| drv
    c3 -->|"AIN1, AIN2, STBY"| drv
    drv -->|"AO1, AO2 to the motor"| motor
    motor -->|"A, B to GPIO6, GPIO20, twisted with GND"| c3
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

Pins come from `firmware/wheel_node/main/pins.h`. DRV8833 pin names are from findings ("DRV8833 module") and match `docs/images/drv8833 module back.webp`. The CAN adapter's logic header is printed **3.3V, GND, RX, TX** (`docs/images/can adaptor front.webp`); the plans call RX and TX "CRX" and "CTX". Its bus side has a 2-pin header and a screw terminal, both CANH and CANL only, with no GND. Before soldering, check every label on *your* spare modules: they are read off the silkscreen, and boards from different sellers can differ.

### Logic links (22 AWG solid)

| # | From | To | Color | Length |
|---|---|---|---|---|
| L1 | C3 GPIO5 | DRV AIN1 | orange | 3–6 cm |
| L2 | C3 GPIO7 | DRV AIN2 | yellow | 3–6 cm |
| L3 | C3 GPIO10 | DRV STBY | brown | 3–6 cm |
| L4 | C3 GPIO4 (TX) | adapter CTX (printed TX) | white | 3–5 cm |
| L5 | C3 GPIO3 (RX) | adapter CRX (printed RX) | purple | 3–5 cm |
| L6 | C3 3V3 | adapter 3.3V | red | 3–5 cm |
| L7 | C3 GND | GND hub | black | ≤ 5 cm |
| L8 | DRV GND (left row, bottom pin) | GND hub | black | ≤ 6 cm |
| L9 | adapter GND | GND hub | black | ≤ 5 cm |

### Encoder (the motor cable's own wires, straight to the C3)

| # | From | To | Notes |
|---|---|---|---|
| E1 | cable green (A) | C3 **GPIO6** | the cable's own wire, or extend it with 22 AWG green |
| E2 | cable blue (B) | C3 **GPIO20** | the cable's own wire, or extend it with 22 AWG blue |
| E5 | cable inner red (V) | C3 3V3 | **never the outer red: that's motor +** |
| E6 | cable yellow (GND) | GND hub | |

(E3 and E4 are kept free for the filter capacitors, if they're added later.)

The green and blue 22 AWG wires match the cable's own colors for A and B, and the analyzer's habit (A green, B blue).

### Motor power (20 AWG and the motor cable)

| # | From | To | Notes |
|---|---|---|---|
| P1 | PSU + (via WAGO 221-413) | DRV VM | 20 AWG red |
| P2 | PSU − (via WAGO 221-413) | DRV GND (right row, next to VM) | 20 AWG black. The motor's return current comes straight back here; it never flows through the logic grounds |
| P3 | 470 µF + / − | onto the P1 red / P2 black wires, about 5 mm above the board | the holes are taken by the wires, so solder the legs onto the bare wire ends just above the board, heat-shrink over each joint; **stripe (−) to the black wire**; tape the body down |
| P4 | 100 nF | onto the same red / black wires, next to the 470 µF legs | same way |
| P5 | DRV AO1 | cable outer red (motor `+`) | **copy the bench node**: check which AO pin its motor `+` goes to and do the same, or the speed controller sees the wrong sign |
| P6 | DRV AO2 | cable black (motor `−`) | same check |
| P7 | 100 nF | across the two motor wires, just above the AO1/AO2 holes | as on the bench; legs soldered onto the wires, heat-shrink over |

### GND hub (WAGO 221-415, next to the C3)
Its five ports: L7 (C3), L8 (DRV logic GND), L9 (adapter), E6 (encoder GND), D-ENC pin 1 (debug GND). The adapter GND pin carries L9 and the bus GND.

### Connectors (JST-XH 4-pin pigtails)

| Connector | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Node end soldered to |
|---|---|---|---|---|---|
| **BUS** | 5 V: **not connected**, end insulated in heat-shrink (see below) | GND | CANH | CANL | GND: the adapter's GND header pin (the bus side has none). CANH, CANL: the adapter's 2-pin bus header, soldered; the screw terminal stays free |
| **DBG-ENC** | GND | ENC A | ENC B | GPIO1 (ISR probe) | GND hub, C3 GPIO6, C3 GPIO20, C3 GPIO1 |
| **DBG-CAN** | not connected | C3 TX | C3 RX | not connected | C3 GPIO4, C3 GPIO3. No GND needed: the analyzer's ground comes through DBG-ENC pin 1, and both connectors are used together |

- **The BUS pin order (5 V, GND, CANH, CANL) is proposed as the project standard.** The Phase 3 harness uses the same order, so any node plugs into any bus socket.
- **Why 5 V isn't connected yet:** on the bench the C3 is powered by USB. Feeding 5 V from the bus into the C3's 5 V pin at the same time could push current back into the PC's USB port, depending on how the Super Mini joins those two (not checked). The 5 V wire gets connected in Phase 5, when the battery's 5 V buck feeds the bus and USB is unplugged.
- The pigtail wire colors are fixed by the pigtails. Write down the actual colors per pin once they're soldered (a small table in the progress log), so the analyzer side can be matched later.
- **The debug taps are at the C3 pins**, so the analyzer sees what the C3 sees. Leave both debug connectors unplugged during normal runs.
- **Analyzer side:** on the mating halves, strip and tin the wire ends for the analyzer's clips. Channel map, unchanged from findings: D1 = C3 TX, D3 = ENC A, D4 = ISR probe, D5 = ENC B; D0 and D2 stay on the gateway.
- **Gateway side (bench):** the BUS pigtail's mating half. Tin its GND, CANH and CANL ends and plug them into the orange breadboard's rows where the gateway adapter's CANH, CANL and GND are. Insulate its 5 V end.

## The encoder filter: a later option
Not in this build (user, 2026-12-11: the parts aren't on hand). If the wiring alone doesn't remove the glitches, the filter is the next step:
- One resistor in series in each encoder line near the C3, and one small capacitor from each C3 encoder pin to GND (E3, E4). Together they form an RC low-pass filter with **τ = R·C ≈ 1 µs**: long enough that spikes shorter than about 1 µs don't reach the C3's switching level, short compared to the ≈ 14 µs between real edges.
- Parts that give τ = 1 µs: 1 kΩ + 1 nF (marked `102`), 100 Ω + 10 nF (`103`), or 2.2 kΩ + 470 pF (`471`). The 100 nF (`104`) and the 470 µF are far too big: with 1 kΩ, τ = 100 µs and 0.47 s, and the line would never follow the real edges.
- Adding it later is easy: each capacitor is one joint between a C3 pin and GND, and each resistor goes inline in its wire, in heat-shrink.
- One unknown: findings say the encoder outputs are "push-pull or internally pulled up". If they're pulled up through a resistor, rising edges get slower than computed. The analyzer would show it.

## Joint types
The build uses only four kinds of joint. Each build step below names the one it uses. The guides were picked from search results (2026-12-12); they have photos of each step.

General rules for every soldered joint:
- **Slide the heat-shrink on before soldering,** and keep it a few cm away from the joint while you solder, or the iron's heat shrinks it too early.
- **A good joint is shiny and smooth,** shaped like a small tent around the wire. A dull ball sitting on top means the solder didn't bond; reheat it.
- **Pull gently on each wire after it cools** (tug test). It must not move.
- Heat for a few seconds only, not more than about 10, so pads don't lift off the board.

### J1: wire through a board hole
- **Used on:** the DRV8833, which has no header (every wire on it).
- **How:** strip about 3 mm, push the bare end through the hole from the labelled side, solder on the back, trim what sticks out. One wire per hole.
- **Guides:** [iFixit: soldering best practices](https://www.ifixit.com/Guide/Soldering+Best+Practices/750) (photo per step, shows good and bad joints); [JLCPCB: how to solder wires to a circuit board](https://jlcpcb.com/blog/how-to-solder-wires-to-a-circuit-board).

### J2: wire onto a header pin
- **Used on:** the C3 and the CAN adapter, which have pins.
- **How:** tin the pin and the stripped wire end first (a thin coat of solder on each). Lay the wire against the pin close to the board and heat both together. Keep the pin's tip free so a test clip still fits. A pin can take two wires (one on each side) when the netlist needs it.
- **Guides:** [The New Stack: the art of soldering](https://thenewstack.io/off-the-shelf-hacker-the-art-of-soldering/) (exactly this, with header pins); [NYU ITP soldering lab](https://itp.nyu.edu/physcomp/labs/soldering/) (insulates with hot glue; we use heat-shrink where it fits).

### J3: wire to wire (splice), with heat-shrink
- **Used on:** joining a pigtail to a wire, extending a motor-cable wire that's too short, and soldering capacitor legs onto wires (a capacitor leg counts as a thin wire).
- **How:** slide the heat-shrink on, lay the two bare ends side by side or twist them together, solder, let it cool, tug test, then slide the sleeve over so it covers the joint and some insulation on both sides, and shrink it with the heat gun.
- **Guides:** [SparkFun: how to splice wires](https://learn.sparkfun.com/tutorials/working-with-wire/how-to-splice-wires); [iFixit: how to splice wire](https://www.ifixit.com/Guide/How+to+Splice+Wire/170901); [Instructables: inline wire splicing](https://www.instructables.com/Inline-Wire-Splicing).

### J4: WAGO lever connector
- **Used on:** the GND hub (221-415) and the PSU leads on the bench (221-413). No solder.
- **How:** strip 11 mm (the gauge is printed on the connector's side), lift the lever, push the wire in fully, close the lever. To remove: lift the lever, pull the wire out.
- **Wire size:** 24–12 AWG (findings). 22 AWG solid and 20 AWG fit. If a pigtail's wire is thinner than 24 AWG, splice a short piece of 22 AWG onto it first (J3) and put that into the WAGO.
- **Guide:** [WAGO 221 handling instructions](https://wago.com/us/221-handling-instructions).

## Build order
1. **Check the spare modules.** The DRV8833 and CAN adapter labels are already checked against the photos in `docs/images/` (see [Netlist](#netlist)); confirm that your spares look the same. There is no photo of the C3 Super Mini yet: find its GPIO and 3V3/GND/5V pins on its silkscreen. A photo of both sides of it would let me check them against this sheet.
2. **Plan the motor connection.** Make sure the motor cable unplugs at the motor's encoder board, so the node can keep this cable. Decide where to cut off its Dupont ends ([open question 3](#open-questions)).
3. **Lay the three modules out** on the bench as in [Layout](#layout) and cut every wire to length before soldering anything.
4. **Logic links L1–L9 and the GND hub.**
   - C3 and adapter ends: [J2](#j2-wire-onto-a-header-pin).
   - DRV8833 ends (AIN1, AIN2, STBY, left-row GND): [J1](#j1-wire-through-a-board-hole).
   - The other end of the black GND links L7–L9, in the hub: [J4](#j4-wago-lever-connector).
5. **Encoder:** split the motor cable and twist the encoder group (A, B, GND, V).
   - E1, E2, E5 at the C3 pins: [J2](#j2-wire-onto-a-header-pin).
   - A cable wire that's too short, extended with 22 AWG of the same color: [J3](#j3-wire-to-wire-splice-with-heat-shrink).
   - E6, the yellow GND, in the hub: [J4](#j4-wago-lever-connector).
6. **Motor power (P1–P7).**
   - 20 AWG red and black into VM and its neighbouring GND hole, and the motor pair into AO1/AO2: [J1](#j1-wire-through-a-board-hole).
   - The 470 µF and 100 nF legs onto the red/black wires, and the 100 nF across the motor wires: [J3](#j3-wire-to-wire-splice-with-heat-shrink).
   - The PSU ends of the red/black wires, on the bench: [J4](#j4-wago-lever-connector).
7. **Connectors: BUS, DBG-ENC and DBG-CAN.**
   - Pigtail wires onto the C3 pins, the adapter's GND pin and its 2-pin bus header: [J2](#j2-wire-onto-a-header-pin).
   - DBG-ENC's GND into the hub: [J4](#j4-wago-lever-connector).
   - A pigtail wire that needs extending: [J3](#j3-wire-to-wire-splice-with-heat-shrink).
   - Insulate the BUS 5 V end with heat-shrink. Add a dab of hot glue where each pigtail leaves its joint (strain relief).
8. **Tape the modules down** with double-sided foam tape onto a scrap of acrylic or cardboard for the bench. The final mounting on the chassis comes with the chassis work. Foam tape peels off if a module needs rework.

## Checks before power (unpowered: USB, PSU and bus all unplugged)
Use the resistance mode; the meter has no beep. "≈ 0" means below 1 Ω (the leads read about 0.2 Ω). Probe the header pins or, on the DRV8833, the solder joints, never the wire insulation.

| # | Probe | Expected | Why |
|---|---|---|---|
| R1 | GPIO5↔AIN1, GPIO7↔AIN2, GPIO10↔STBY | ≈ 0 each | motor control links |
| R2 | GPIO4↔adapter TX, GPIO3↔adapter RX, 3V3↔adapter 3.3V | ≈ 0 each | CAN links |
| R3 | C3 GND ↔ DRV GND, adapter GND, BUS pin 2, DBG pins 1 | ≈ 0 each | one ground |
| R4 | encoder A pin at the motor connector ↔ C3 GPIO6; same for B ↔ GPIO20 | ≈ 0 each; A ↔ GPIO20 reads OL | A/B not swapped |
| R5 | C3 GPIO6 ↔ GND, GPIO20 ↔ GND | OL | nothing shorted |
| R6 | encoder V pin at the motor connector ↔ C3 3V3 | ≈ 0 | encoder supply |
| R7 | **motor `+` ↔ encoder V** (the two reds) | OL (open) | **motor voltage must never reach the encoder** |
| R8 | 3V3 ↔ VM | OL | no supply cross |
| R9 | VM ↔ GND (red probe on VM) | climbs towards OL (the 470 µF charging) | no short, cap polarity |
| R10 | AO1 ↔ AO2, motor plugged in | ≈ 3–4 Ω | motor winding through the cable |
| R11 | BUS pin 3 ↔ pin 4 (CANH↔CANL) | ≈ 120 Ω | the adapter's terminator |
| R12 | BUS pin 1 (5 V) ↔ everything | OL | unconnected, as intended |
| R13 | neighbouring pins on each header, neighbouring holes on the DRV8833 | OL | no solder bridges |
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
   - **If it fails:** the wiring alone didn't remove the glitches. The analyzer runs show which kind is left (lined up with CAN edges or with the motor PWM), and the filter is the next step.

### Pass criteria
- New node: **0 invalid in all 10 flood runs.** If nothing had changed (2 of 7 runs had invalids before), 10 clean runs in a row would happen by chance only about 3 % of the time.
- Analyzer: spikes per 2 s near 0, against about 110 on the breadboard node in the same session.
- Counts per wheel turn within ± 1 % of the breadboard node's.
- Every regression check in step 4 passes.

### Results go to
- `progress.md`: test rows and the pigtail color table;
- `findings.md`: the glitch comparison;
- `docs/requirements.md`: SAFE-03, updated from ⚠️ if it passes.

## Open questions
Answers from the user, 2026-12-11.

1. **Filter capacitors:** the 470 µF is about 470 000 times too big (τ = 0.47 s with 1 kΩ); the filter needs about 1 nF, which isn't on hand. Decided: no filter in this build; see [The encoder filter](#the-encoder-filter-a-later-option).
2. **JST-XH 4-pin pairs:** 10 on hand; this build uses 3. Answered.
3. **Motor cable: still open.** Each motor's 6-wire cable has a small plug at the motor end (into the encoder board) and 6 separate Dupont sockets at the other end, which push onto breadboard pins today. For this node, one cable gets its 6 Dupont sockets cut off and its wires soldered straight into the node. Then the only plug left is the one at the motor, which is a proper locked connector. Two things to check: (a) is there a spare cable, the one from the second motor? (b) does the cable unplug from the motor's encoder board, so one motor can be moved between the two nodes for the comparison?
4. **When:** build it now, as a hands-on break from coding (user). This doesn't change decision 1 of 2026-12-10: the breadboard node is left alone, so F still runs on it, and the comparison here feeds Phase 3.
5. **Where the motor's 100 nF goes:** decided, at the driver's AO1/AO2 pins, as on the breadboard node (P7). Background: the motor's brushes spark a little and put electrical noise on its two wires. A 100 nF cap across the two motor wires absorbs some of it. Soldering it directly onto the motor's terminals would absorb more, but modifies the motor, so it's kept as a later option if the comparison still shows motor noise.

## Plan changes
- `task_plan.md`: a pointer to this sheet as a side build next to F. Phase 5's "move to soldered wiring" points here as the pattern.
- `phase-2-can-bring-up.md`: no change; F runs on the breadboard node.
- `docs/can-rc-car-parts-list-final.md`: small ceramic caps and resistors for the filter, only if the comparison fails.
