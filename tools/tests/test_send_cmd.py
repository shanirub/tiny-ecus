import serial

import send_cmd
from conftest import FakePort


class _DeafPort(FakePort):
    """A node that never reads its console: every write times out."""

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def reset_input_buffer(self):
        pass

    def reset_output_buffer(self):
        self.output_discarded = True

    def write(self, data):
        raise serial.SerialTimeoutException("Write timeout")


def test_write_timeout_ends_with_status_2(monkeypatch, capsys):
    port = _DeafPort()
    monkeypatch.setattr(send_cmd, "open_port", lambda name, board: port)
    monkeypatch.setattr("sys.argv", ["send_cmd.py", "STATUS", "CAN"])
    assert send_cmd.main() == 2
    out = capsys.readouterr().out
    assert "write timed out" in out
    assert "CAN" not in out  # stopped at the first command
    assert port.output_discarded  # or close() would wait for the stuck bytes
    assert port.closed
