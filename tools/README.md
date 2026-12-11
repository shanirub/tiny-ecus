# Bench tools

Python programs that talk to a node's console over USB: the wheel node's, and with `send_cmd.py --board cam` the gateway's. Only one program can hold the port at a time.

| Tool | What it is for |
|---|---|
| `live.py` | at the bench: live plot and status, and a command line; runs until you quit it |
| `send_cmd.py` | scripted: send commands, print each reply, exit |
| `plot_run.py` | scripted: record telemetry for a fixed time, save a CSV and a PNG under `logs/` |
| `canwatch.py` | scripted: follow the CAN bus through the gateway for a fixed time, decode the frames with the DBC, print a summary, save a CSV and a PNG under `logs/` |
| `nodelink.py` | shared by the four: opening the port, sending, splitting the input into lines, telemetry rows and the gateway's `CANMON` frames |
| `pi_figure.py` | no port: redraws the README's PI figure (`docs/images/pi-speed-control.png`) from the two runs kept in `docs/data/` |

`send_cmd.py`, `plot_run.py` and `canwatch.py` always end by themselves, so scripts (and Claude) use them. `live.py` is interactive and never ends by itself.

## Setup

Once, about 450 MB, most of it PyQt6, which `plot_run.py` needs to open a plot window:

```sh
python3 -m venv tools/.venv
tools/.venv/bin/pip install -r tools/requirements.txt
```

## live.py

```sh
tools/.venv/bin/python tools/live.py              # --port /dev/ttyACM1 for another port
```

![live.py during a SPEED 50 5 run](../docs/images/tools-live-tui.png)

*A `SPEED 50 5` run on the bench node (2026-11-03): the step up, the hold, and the coast-down after the run's time ran out. The thin setpoint line shows where the speed differs from it, at the step and at the end.*

On start it sends `TELEM ON`. The screen, from the top:

- **Top bar:** port, firmware version, telemetry rate (100 rows/s while it streams), link state.
- **Status line:** the newest telemetry row with units: mode (`idle`, `DUTY run`, `SPEED run`), setpoint, speed, duty, counts. Then `drops` and the encoder's `invalid` count, read from `STATUS` and `ENC`, which the tool sends every 2 s without showing their replies. A stall turns the line red until it is cleared.
- **Speed plot:** the last 10 s; speed as the thick line, the setpoint as the thin one. The setpoint shows wherever the speed differs from it.
- **Duty plot:** the same 10 s, in %.
- **CAN line:** the node's CAN state (green active, yellow warning or passive, red bus-off), TEC/REC, setpoints received and frames sent per second, sends rejected per second, free TX slots, bus-offs and slots reclaimed after them, and who runs the wheel (`can`, `local` for a console run, `none`). From hidden `CAN` and `CANDIAG` polls every 0.5 s; the rates are the change in the counters between two polls. See `CANDIAG` in [`COMMANDS.md`](../firmware/wheel_node/COMMANDS.md). Firmware without these commands shows "no CAN command" and isn't polled again.
- **CAN plot:** the same 10 s, frames per second: sent (thick) and setpoints received (thin). Both sit at 50 with the gateway running; a bus-off shows as a drop to 0 and the recovery about 1 s later. It keeps running with telemetry off. Half a second is its finest step; single frames are the logic analyzer's job.

![live.py CAN panel during an RX-wire pull](../docs/images/tools-live-can.png)

*The CAN panel while the wheel's CAN RX wire was pulled for about 3 s (2026-12-09). Top: bus-off, nothing sent or received, every send rejected. Bottom, 6 s later: back to 50 frames/s each way; each of the 4 bus-offs during the pull had its TX slot reclaimed.*

- **Console:** every command sent and every line that isn't telemetry (replies, ESP-IDF log lines), with the PC's time.
- **Input line:** any node command; Enter sends it. `HELP` lists the commands.

| Key | Does |
|---|---|
| Esc | sends `STOP`, whatever is typed in the input line |
| Ctrl+Q (or Ctrl+C) | sends `STOP` and `TELEM OFF`, then quits and releases the port |
| Up / Down | command history |
| Ctrl+L | clears the console |
| F1 | key help in the console |

If the port goes away (cable pulled, board reset), the top bar shows "link lost" and the tool reopens the port by itself when it's back. After a reconnect it sends only the hidden `STATUS`/`ENC` polls, nothing that changes the node. A node that was reset has telemetry off, so send `TELEM ON`. Unlike the scripts, the tool doesn't send `STOP` on a stall: the driver is already off and latched, and you clear it yourself with Esc.

The hidden polls' replies stay out of the console; the same command typed by you shows its reply.

Columns the tool doesn't know (from newer firmware) appear in the status line as `name=value`.

## send_cmd.py

```sh
tools/.venv/bin/python tools/send_cmd.py STATUS "HELP TELEM"
```

Sends each command and prints its one-line reply (`OK ...` or `ERR ...`). Exits 1 if any reply was `ERR` or missing, and 2 if the node doesn't take a command within 1 s (its firmware has no console, e.g. `can_probe`); it then stops instead of waiting. For the gateway add `--board cam` (port `/dev/ttyUSB0`):

```sh
tools/.venv/bin/python tools/send_cmd.py --board cam STATUS CAN
```

## plot_run.py

```sh
tools/.venv/bin/python tools/plot_run.py --seconds 5 --label test --cmd "SPEED 60 3"
```

Switches telemetry on, records it for a fixed time, then saves a CSV and a PNG under `logs/` and opens a plot window. `--cmd "..."` sends extra commands at the start; `--no-show` skips the window.

## canwatch.py

```sh
tools/.venv/bin/python tools/canwatch.py --seconds 8 --label drive --cmd "DRIVE 50 5" --no-show
```

Talks to the gateway (`/dev/ttyUSB0`). Sends `CANMON ON` and the `--cmd` commands, records the monitor's lines for a fixed time, sends `CANMON OFF`, then `WHEEL` and `CAN` for the end state. The gateway prints the frames it receives as `C,` lines and the setpoints it sends as `CT,` lines (a CAN controller doesn't receive its own frames), so both directions are in one capture. Each frame is decoded with `components/tiny_proto/tiny_proto.dbc`.

It prints:

- per stream (direction and ID): frame count, rate, mean and longest period, and frames missing by the counter;
- how far the wheel's `setpoint_seen` trails the last setpoint sent (0 or 1 is normal);
- a timeline: setpoint changes, the wheel's mode and fault changes, and the gateway's log lines (for example `wheel stalled: drive ended`).

The CSV has one row per frame with a column per DBC signal (`SETPOINT_0.target_rpm`, `STATUS_0.rpm`, ...); the PNG shows the setpoint sent against the wheel's rpm, the duty below, and faults as dots. The gateway drops monitor lines it can't print in time (about 400 lines/s at 115200 baud) and the tool says how many; counter gaps then come from that, not from the bus. Above that rate use the logic analyzer.

## The port

All three open the port in a way that doesn't reset the C3: DTR high, RTS low (see `open_port()` in `nodelink.py`). `idf.py monitor` does reset it, which is useful to see the boot log, but it never ends by itself.

The gateway's ESP32-CAM-MB resets the ESP32 whenever RTS is on, and Linux turns RTS and DTR on at every open, except when the port's speed setting is B0. So `open_port(port, "cam")` leaves the port at B0 (the CH340 keeps sending at 115200). Setting this up resets the gateway once. It's needed again whenever something else has changed the port's speed: after plugging the board in, after a flash (esptool), or after any other program opened the port at a real baud rate. Later opens don't reset it.

## Tests

```sh
tools/.venv/bin/pip install -r tools/requirements-test.txt
tools/.venv/bin/python -m pytest tools/tests
```

They run without a board. `tests/conftest.py` has a fake port that the tests push node output into and read the tool's commands from; `live.py` runs headless (Textual's test mode). CI runs them in the `tools-tests` job, installing only `requirements-test.txt`.
