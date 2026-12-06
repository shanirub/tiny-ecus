"""canwatch.py against synthetic CANMON lines: decoding with the DBC, the
summary, the CSV and the capture sequence."""

import csv

import pytest

import canwatch
from nodelink import CanFrame, parse_canmon

DB = canwatch.cantools.database.load_file(str(canwatch.DBC))
SP = DB.get_message_by_name("SETPOINT_0")
ST = DB.get_message_by_name("STATUS_0")


def setpoint(ms, rpm, counter):
    return CanFrame(ms, SP.frame_id, SP.encode({"target_rpm": rpm, "counter": counter}), sent=True)


def status(ms, rpm=0.0, mode=0, stall=0, timeout=0, counter=0, seen=0):
    data = ST.encode({"rpm": rpm, "duty": 0, "mode": mode, "fault_stall": stall,
                      "fault_timeout": timeout, "counter": counter, "setpoint_seen": seen})
    return CanFrame(ms, ST.frame_id, data)


def test_sent_frames_parse_with_the_flag():
    assert parse_canmon("CT,10,100,3,F40100") == CanFrame(10, 0x100, bytes.fromhex("F40100"), True)
    assert parse_canmon("C,10,100,3,F40100").sent is False


def test_decode_known_and_unknown():
    d = canwatch.decode(DB, setpoint(0, 50.0, 7))
    assert d.name == "SETPOINT_0"
    assert d.signals == {"target_rpm": 50.0, "counter": 7}
    assert canwatch.decode(DB, CanFrame(0, 0x123, b"\x01")).name is None
    assert canwatch.decode(DB, CanFrame(0, ST.frame_id, b"\x01")).name is None  # too short


def stall_run():
    """DRIVE 50: setpoints every 20 ms (one lost, counter 3), the wheel runs,
    stalls at 60 ms, the gateway drops to 0, the wheel re-arms."""
    frames = []
    for i in range(8):
        if i != 3:
            frames.append(setpoint(1000 + 20 * i, 50.0 if i < 4 else 0.0, i))
        mode, stall = (1, 0) if i < 3 else ((2, 1) if i < 5 else (0, 0))
        frames.append(status(1005 + 20 * i, rpm=40.0 if i < 3 else 0.0, mode=mode, stall=stall,
                             counter=i, seen=i))
    return [canwatch.decode(DB, f) for f in frames]


def test_summary_rates_gaps_lag_and_timeline():
    lines = canwatch.summarize(stall_run(), ["W (1066) can_link: wheel stalled: drive ended", "OK canmon on dropped=0"])
    text = "\n".join(lines)
    assert "sent 100 SETPOINT_0: 7 frames" in text
    assert "counter gaps: 1 frames missing" in text
    assert "recv 180 STATUS_0: 8 frames" in text
    assert "counter gaps: 0 frames missing" in text
    # Status 3 (1065) comes after sent counter 2 (1040), and reports seen=3.
    assert "setpoint_seen behind the last sent:" in text
    assert "0.000  setpoint 50 rpm" in text
    assert "0.065  wheel fault stall=1 timeout=0 rpm=0" in text
    assert "0.066  log W: can_link: wheel stalled: drive ended" in text
    assert "0.080  setpoint 0 rpm" in text
    assert "0.105  wheel idle stall=0 timeout=0 rpm=0" in text


def test_summary_without_frames():
    assert canwatch.summarize([]) == ["no frames"]


def test_csv_has_a_column_per_signal(tmp_path):
    path = tmp_path / "x.csv"
    canwatch.save_csv(path, DB, stall_run()[:2])
    rows = list(csv.DictReader(path.open()))
    assert rows[0]["dir"] == "tx" and rows[0]["SETPOINT_0.target_rpm"] == "50.0"
    assert rows[1]["dir"] == "rx" and rows[1]["STATUS_0.mode"] == "1" and rows[1]["SETPOINT_0.counter"] == ""


def test_capture_sends_monitor_commands_and_counts_drops(node, monkeypatch):
    port = node.open("cam")
    port.reset_input_buffer = lambda: None
    port.push("OK canmon on dropped=4\nOK drive=50 rpm for 5 s\nCT,10,100,3,F40100\nC,15,180,7,F4011E0100A500\n"
              "OK canmon off dropped=6\n")
    cap = canwatch.capture(port, ["DRIVE 50 5"], 0.1)
    assert port.sent() == ["CANMON ON", "DRIVE 50 5", "CANMON OFF", "WHEEL", "CAN"]
    assert [f.sent for f in cap.frames] == [True, False]
    assert cap.dropped == 2
    assert "OK drive=50 rpm for 5 s" in cap.lines
