# Gateway firmware

The ESP32-CAM that talks to the wheel nodes over CAN and takes commands from a PC. In Phase 2 it drives one wheel: it sends the wheel's speed setpoint every 20 ms and reads the wheel's status frame back. WiFi and video come later.

| File | What it does |
|---|---|
| `main/main.c` | boot: console on UART0, CAN link, the red LED (GPIO33) as a heartbeat |
| `main/can_link.c` | the CAN side: `tiny_can` on TX GPIO14 / RX GPIO13 at 500 kbit/s, the 20 ms setpoint stream (`DRIVE`), decoding the wheel's status frame, ending a drive on a stall, and the `CANMON` frame monitor |
| `main/commands.c` | the serial commands below, run by `tiny_console`, one `OK`/`ERR` reply per line |

The frames (setpoint `0x100`, status `0x180`) are defined once in `components/tiny_proto/tiny_proto.dbc`; their layout is in the [`tiny_proto` README](../../components/tiny_proto/README.md). The wheel side is in [`../wheel_node/COMMANDS.md`](../wheel_node/COMMANDS.md).

## Sending commands

The console is UART0 at 115200 baud through the ESP32-CAM-MB's USB adapter, `/dev/ttyUSB0`:

```sh
tools/.venv/bin/python tools/send_cmd.py --board cam STATUS WHEEL
```

Use the tools, not a plain serial terminal: on this board, opening the port the usual way resets the ESP32 or leaves it in download mode. The tools open it without touching the reset lines (`tools/nodelink.py`, findings 2026-11-08). Commands are one line, upper or lower case, and each gets one reply line, `OK …` or `ERR …`:

```
>>> HELP
<<< OK HELP STATUS CAN DRIVE STOP WHEEL CANMON
>>> DRIVE 200
<<< ERR usage: DRIVE <-100..100> [1..30 s]
```

Every example here was sent to the bench gateway on 2026-12-09 and copied as it came back.

## The commands

### DRIVE and STOP: run the wheel

`DRIVE <-100..100> [seconds]: stream a wheel speed setpoint (rpm) every 20 ms, default 5 s, max 30, then 0; a new DRIVE replaces the old`

`STOP: end a DRIVE: setpoint 0 at once (stops CAN runs; a run started on the wheel's console ignores CAN)`

```
>>> DRIVE 50 30
<<< OK drive=50 rpm for 30 s
>>> STOP
<<< OK setpoint 0
```

The gateway always sends a setpoint, 50 times a second: 0 while no `DRIVE` runs. The wheel runs a speed-controlled run at the setpoint for as long as the frames keep coming; if they stop for 100 ms it stops by itself and waits for a 0 before it accepts a non-zero setpoint again. A `DRIVE` ends when its time is up, on `STOP`, or when the wheel reports a stall; then the gateway sends 0 again. How the wheel treats setpoints (its fail-safe, and why a run started on its own console has priority) is in [`COMMANDS.md`](../wheel_node/COMMANDS.md#safety-limits).

### WHEEL: what the wheel reports

`WHEEL: the wheel's last status frame: mode, rpm, duty %, faults, its age; setpoint counters seen/sent; drive (rpm) and how it ended`

```
>>> WHEEL
<<< OK mode=idle rpm=0.0 duty=0 stall=0 timeout=0 age_ms=1 sp_seen=220 sp_sent=220 drive=0 drive_end=none
```

| Field | Meaning |
|---|---|
| `mode` | the wheel's mode: `idle`, `run` or `fault` |
| `rpm`, `duty` | its measured speed and its duty, % |
| `stall`, `timeout` | its fault flags: stall trip, setpoint timeout |
| `age_ms` | how long ago the status frame arrived; it comes every 20 ms, so a growing value means the wheel is silent |
| `sp_seen`, `sp_sent` | the counter of the last setpoint the wheel says it received, and of the last one sent (0..255); equal or 1 apart is normal |
| `drive` | the setpoint being sent now, rpm |
| `drive_end` | how the last `DRIVE` ended: `none` (no drive yet), `running`, `time`, `stop`, `stall` (the gateway ended it on the wheel's stall flag) |

Before the first status frame the reply is `status=none drive=… drive_end=…`.

### STATUS

`STATUS: uptime, firmware version, free heap, CAN state, ms since the last wheel status frame, setpoint being sent (rpm), monitor state, least free console stack (bytes)`

```
>>> STATUS
<<< OK up_ms=1750289 ver=v0.2-one-wheel-node-24-g9d507b4 heap=277232 can=active status_age_ms=0 drive=0 canmon=off console_stack_free=2940
```

### CAN: the gateway on the bus

`CAN: CAN state, TEC/REC, frames sent/failed/rejected, received/dropped, bus errors, bus-off count`

```
>>> CAN
<<< OK state=active tec=0 rec=0 tx_ok=86374 tx_failed=8 tx_rejected=1132 rx=86293 rx_dropped=0 bus_errors=5766 bus_off=8
```

The states and counters are explained in the [`tiny_can` README](../../components/tiny_can/README.md#error-states-and-bus-off-recovery) and, field by field, under `CANDIAG` in the wheel's [`COMMANDS.md`](../wheel_node/COMMANDS.md). `tx_failed`, `tx_rejected`, `bus_errors` and `bus_off` above are from a session of CAN wire pulls on the wheel; on an undisturbed bus they stay put.

### CANMON: the frames on the bus

`CANMON ON|OFF: print frames as C,<ms>,<id>,<len>,<data hex> (received) and CT,... (sent); reply counts lines dropped`

```
>>> CANMON ON
<<< OK canmon on dropped=0
C,1789629,180,7,00000000006186
CT,1789633,100,3,000087
C,1789649,180,7,00000000006287
CT,1789653,100,3,000088
>>> CANMON OFF
<<< OK canmon off dropped=0
```

`C,` is a frame received (here the wheel's status, `0x180`), `CT,` one the gateway sent (its setpoint, `0x100`); the time is the gateway's ms since boot. At 115200 baud the port carries about 400 such lines a second; above that the gateway drops lines rather than slow down, and `dropped` counts them. `tools/canwatch.py` turns a capture into a decoded summary, a CSV and a plot (see [`tools/README.md`](../../tools/README.md)).
