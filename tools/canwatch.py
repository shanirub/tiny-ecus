#!/usr/bin/env python3
"""Follow the CAN bus through the gateway for a fixed time: decode, summarise, plot.

Sends CANMON ON plus the given gateway commands, records the monitor's frame
lines ("C," received, "CT," sent by the gateway) for a fixed number of
seconds, sends CANMON OFF, then asks WHEEL and CAN for the end state. The
frames are decoded with the DBC (components/tiny_proto/tiny_proto.dbc, the one
source of the frame layout) and saved as a CSV (and a PNG) under logs/. The
capture always ends on its own: there is no open-ended monitor.

Example:
    tools/.venv/bin/python tools/canwatch.py --seconds 8 --label drive --cmd "DRIVE 50 5" --no-show
"""

import argparse
import csv
import datetime
import pathlib
import re
import sys
import time
from typing import NamedTuple

import cantools

from nodelink import DEFAULT_PORTS, CanFrame, LineReader, open_port, parse_canmon, send

MAX_SECONDS = 60
REPO = pathlib.Path(__file__).resolve().parent.parent
DBC = REPO / "components" / "tiny_proto" / "tiny_proto.dbc"
END_COMMANDS = ("WHEEL", "CAN")
# An ESP-IDF log line: level, ms since boot (the same clock as the frames' ms), text.
LOG_LINE = re.compile(r"^([EWI]) \((\d+)\) (.*)$")
DROPPED = re.compile(r"^OK canmon (?:on|off) dropped=(\d+)$")


class Capture(NamedTuple):
    frames: list[CanFrame]
    lines: list[str]  # everything else: replies, log lines
    dropped: int | None  # monitor lines the gateway dropped during the capture, if it said


class Decoded(NamedTuple):
    frame: CanFrame
    name: str | None  # message name from the DBC; None for an unknown ID or bad data
    signals: dict[str, float]


def capture(s, commands: list[str], seconds: float) -> Capture:
    frames: list[CanFrame] = []
    lines: list[str] = []
    reader = LineReader()

    def read_for(duration: float) -> None:
        end = time.monotonic() + duration
        while time.monotonic() < end:
            for line in reader.feed(s.read(4096)):
                if (f := parse_canmon(line)) is not None:
                    frames.append(f)
                elif line:
                    lines.append(line)

    s.reset_input_buffer()
    send(s, "CANMON ON")
    for cmd in commands:
        send(s, cmd)
    try:
        read_for(seconds)
    finally:
        send(s, "CANMON OFF")
    read_for(0.3)  # the monitor's last lines and the reply
    for cmd in END_COMMANDS:
        send(s, cmd)
    read_for(0.3)

    counts = [int(m.group(1)) for line in lines if (m := DROPPED.match(line))]
    dropped = counts[-1] - counts[0] if len(counts) >= 2 else None
    return Capture(frames, lines, dropped)


def decode(db, frame: CanFrame) -> Decoded:
    try:
        msg = db.get_message_by_frame_id(frame.id)
        signals = msg.decode(frame.data, decode_choices=False)
    except (KeyError, ValueError, cantools.database.errors.DecodeError):
        return Decoded(frame, None, {})
    return Decoded(frame, msg.name, dict(signals))


def _stream_key(d: Decoded) -> tuple[bool, int]:
    return d.frame.sent, d.frame.id


def summarize(decoded: list[Decoded], log_lines: list[str] = ()) -> list[str]:
    """Human-readable lines: per stream (direction + ID) the count, rate,
    period and counter gaps; how far the wheel's setpoint_seen trails the
    setpoints sent; and a timeline of what changed."""
    if not decoded:
        return ["no frames"]
    t0 = min(d.frame.ms for d in decoded)
    out = []

    streams: dict[tuple[bool, int], list[Decoded]] = {}
    for d in decoded:
        streams.setdefault(_stream_key(d), []).append(d)
    for (sent, can_id), ds in sorted(streams.items(), key=lambda kv: (kv[0][1], kv[0][0])):
        name = ds[0].name or "unknown"
        line = f"{'sent' if sent else 'recv'} {can_id:03X} {name}: {len(ds)} frames"
        ms = [d.frame.ms for d in ds]
        if len(ds) >= 2:
            periods = [b - a for a, b in zip(ms, ms[1:])]
            span = (ms[-1] - ms[0]) / 1000
            rate = (len(ds) - 1) / span if span > 0 else 0.0
            line += f", {rate:.1f}/s, period mean {sum(periods) / len(periods):.1f} ms max {max(periods)} ms"
        counters = [int(d.signals["counter"]) for d in ds if "counter" in d.signals]
        if len(counters) >= 2:
            missing = sum((b - a - 1) % 256 for a, b in zip(counters, counters[1:]))
            line += f", counter gaps: {missing} frames missing"
        out.append(line)

    # setpoint_seen against the setpoint counter sent last before each status
    # frame: 0 or 1 is normal (the status frame may leave just before the
    # setpoint arrives). Needs the gateway's CT lines.
    sent_sp = [d for d in decoded if d.frame.sent and d.name == "SETPOINT_0"]
    status = [d for d in decoded if not d.frame.sent and d.name == "STATUS_0"]
    if sent_sp and status:
        lags = []
        i = -1
        for st in status:
            while i + 1 < len(sent_sp) and sent_sp[i + 1].frame.ms <= st.frame.ms:
                i += 1
            if i >= 0:
                lags.append((int(sent_sp[i].signals["counter"]) - int(st.signals["setpoint_seen"])) % 256)
        if lags:
            hist = {lag: lags.count(lag) for lag in sorted(set(lags))}
            out.append("setpoint_seen behind the last sent: "
                       + ", ".join(f"{lag}: {n}x" for lag, n in hist.items()))

    events = []
    prev = None
    for d in sent_sp:
        rpm = d.signals["target_rpm"]
        if rpm != prev:
            events.append((d.frame.ms, f"setpoint {rpm:g} rpm"))
            prev = rpm
    modes = {0: "idle", 1: "run", 2: "fault"}
    prev = None
    for d in status:
        s = d.signals
        state = (int(s["mode"]), int(s["fault_stall"]), int(s["fault_timeout"]))
        if state != prev:
            events.append((d.frame.ms, f"wheel {modes.get(state[0], state[0])}"
                           f" stall={state[1]} timeout={state[2]} rpm={s['rpm']:g}"))
            prev = state
    for line in log_lines:
        if m := LOG_LINE.match(line):
            events.append((int(m.group(2)), f"log {m.group(1)}: {m.group(3)}"))
    if events:
        out.append("timeline (s from the first frame):")
        out += [f"  {(ms - t0) / 1000:7.3f}  {text}" for ms, text in sorted(events, key=lambda e: e[0])]
    return out


def columns(db) -> list[str]:
    return [f"{m.name}.{sig.name}" for m in db.messages for sig in m.signals]


def save_csv(path: pathlib.Path, db, decoded: list[Decoded]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    cols = columns(db)
    with path.open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["gw_ms", "dir", "id", "msg", "data"] + cols)
        for d in decoded:
            values = {f"{d.name}.{k}": v for k, v in d.signals.items()}
            w.writerow([d.frame.ms, "tx" if d.frame.sent else "rx", f"{d.frame.id:03X}", d.name or "",
                        d.frame.data.hex().upper()] + [values.get(c, "") for c in cols])


def plot(path_png: pathlib.Path, title: str, decoded: list[Decoded], show: bool) -> bool:
    """Speed (setpoint sent, rpm measured) and duty against time, faults
    marked. False if there was nothing to plot."""
    status = [d for d in decoded if not d.frame.sent and d.name == "STATUS_0"]
    sent_sp = [d for d in decoded if d.frame.sent and d.name == "SETPOINT_0"]
    if not status and not sent_sp:
        return False
    import matplotlib
    if not show:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    t0 = min(d.frame.ms for d in decoded)

    def t(ds):
        return [(d.frame.ms - t0) / 1000 for d in ds]

    fig, (ax_rpm, ax_duty) = plt.subplots(2, 1, sharex=True, figsize=(10, 6))
    if sent_sp:
        ax_rpm.step(t(sent_sp), [d.signals["target_rpm"] for d in sent_sp], where="post",
                    linewidth=1, label="setpoint sent")
    if status:
        ax_rpm.plot(t(status), [d.signals["rpm"] for d in status], linewidth=1.5, label="wheel rpm")
        ax_duty.plot(t(status), [d.signals["duty"] for d in status], linewidth=1)
        for name, color in (("fault_stall", "red"), ("fault_timeout", "orange")):
            on = [x for x, d in zip(t(status), status) if d.signals[name]]
            if on:
                ax_rpm.scatter(on, [0] * len(on), color=color, s=8, label=name, zorder=3)
    ax_rpm.set_ylabel("rpm")
    ax_rpm.legend(loc="upper right")
    ax_duty.set_ylabel("duty [%]")
    ax_duty.set_xlabel("time [s]")
    for ax in (ax_rpm, ax_duty):
        ax.grid(True, alpha=0.3)
    fig.suptitle(title)
    fig.tight_layout()
    fig.savefig(path_png, dpi=120)
    if show:
        plt.show()
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", default=DEFAULT_PORTS["cam"])
    ap.add_argument("--seconds", type=float, default=5.0, help=f"capture length (max {MAX_SECONDS})")
    ap.add_argument("--cmd", action="append", default=[],
                    help="gateway command to send after CANMON ON (repeatable), e.g. \"DRIVE 50 5\"")
    ap.add_argument("--label", default="", help="added to the file name")
    ap.add_argument("--out", type=pathlib.Path, default=REPO / "logs")
    ap.add_argument("--no-show", action="store_true", help="save the PNG without opening a window")
    args = ap.parse_args()

    if not 0 < args.seconds <= MAX_SECONDS:
        ap.error(f"--seconds must be in (0, {MAX_SECONDS}]")

    db = cantools.database.load_file(str(DBC))
    with open_port(args.port, "cam") as s:
        cap = capture(s, args.cmd, args.seconds)

    for line in cap.lines:
        print(f"  {line}")
    if not cap.frames:
        print("no frames received (is the gateway running its CAN firmware?)", file=sys.stderr)
        return 1
    decoded = [decode(db, f) for f in cap.frames]
    for line in summarize(decoded, cap.lines):
        print(line)
    if cap.dropped:
        print(f"the gateway dropped {cap.dropped} monitor lines: counter gaps above may be from that, not the bus")

    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    name = f"{stamp}-can-{args.label}" if args.label else f"{stamp}-can"
    csv_path = args.out / f"{name}.csv"
    save_csv(csv_path, db, decoded)
    title = name + (f"  ({'; '.join(args.cmd)})" if args.cmd else "")
    plotted = plot(csv_path.with_suffix(".png"), title, decoded, show=not args.no_show)
    print(f"saved {csv_path}" + (" and .png" if plotted else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
