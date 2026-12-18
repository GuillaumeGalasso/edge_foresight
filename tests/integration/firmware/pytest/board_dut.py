# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""pytest plugin: the `dut` fixture of the integration tests on the board.

On native_sim, Twister gives the tests a `dut` that runs the firmware. On the board,
scripts/hw-test.sh loads this plugin instead (pytest -p board_dut): `dut` talks to the board
through scripts/board_bridge.py, which relays the serial console of the board to a local
socket. The test functions are the same: they only use readlines_until() and write().

Each test function opens its own connection and asks for a reset: the firmware starts from the
beginning, as on native_sim. After the test, the fixture reads the stack peaks of the threads
(`kernel thread stacks`), for the margin check of scripts/hw_report.py.

Environment (set by scripts/hw-test.sh):
  EF_DUT_ADDRESS  host:port of the bridge
  EF_HW_OUT       folder of the results: console of each test, stacks.jsonl
"""

import json
import os
import re
import socket
import time
from pathlib import Path

import pytest

# Line of `kernel thread stacks`, after the prompts of the shell.
STACK_RE = re.compile(
    r"0x[0-9a-f]+ (?P<thread>.+?)\s+\(real size\s+(?P<size>\d+)\):\s+unused\s+\d+\s+"
    r"usage\s+(?P<used>\d+) /\s*\d+"
)
# Last thread of the reply to `kernel thread stacks` (the interrupt stack), and the longest
# wait for it: the records keep coming, the console is never quiet.
STACKS_LAST_RE = re.compile(r"IRQ \d+\s+\(real size")
STACKS_TIMEOUT_S = 5.0


class BoardDut:
    """Console of the board, line by line, through the bridge."""

    def __init__(self, address: str, log_path: Path) -> None:
        host, port = address.rsplit(":", 1)
        self._sock = socket.create_connection((host, int(port)), timeout=30)
        self._sock.sendall(b"RESET\n")
        self._pending = b""
        self._lines: list[str] = []
        self._log = log_path.open("w", encoding="utf-8")

    def _read_some(self, timeout: float) -> bool:
        """Reads what the bridge sends within @p timeout; False when nothing came."""
        self._sock.settimeout(max(timeout, 0.01))
        try:
            data = self._sock.recv(4096)
        except socket.timeout:
            return False
        if not data:
            raise AssertionError("the bridge closed the connection to the board")
        self._pending += data
        *complete, self._pending = self._pending.split(b"\n")
        for raw in complete:
            line = raw.decode("utf-8", errors="replace").rstrip("\r")
            self._log.write(line + "\n")
            self._lines.append(line)
        self._log.flush()
        return True

    def readlines_until(
        self, regex: str, timeout: float = 30, print_output: bool = True
    ) -> list[str]:
        """Lines up to the first one where @p regex is found, that one included; fails after
        @p timeout seconds. Same contract as the Twister device adapter."""
        del print_output  # the console of each test is kept in its log file
        pattern = re.compile(regex)
        end = time.monotonic() + timeout
        while True:
            for index, line in enumerate(self._lines):
                if pattern.search(line):
                    found, self._lines = self._lines[: index + 1], self._lines[index + 1 :]
                    return found
            remaining = end - time.monotonic()
            if remaining <= 0:
                raise AssertionError(f"no line matching {regex!r} within {timeout} s")
            self._read_some(min(remaining, 0.5))

    def write(self, data: bytes) -> None:
        self._sock.sendall(data)

    def stack_peaks(self) -> dict[str, tuple[int, int]]:
        """Thread name to (peak used, size) in bytes, since the reset of this test."""
        self._lines.clear()
        self.write(b"kernel thread stacks\n")
        try:
            reply = self.readlines_until(regex=STACKS_LAST_RE.pattern, timeout=STACKS_TIMEOUT_S)
        except AssertionError:
            reply = self._lines
        peaks = {}
        for line in reply:
            match = STACK_RE.search(line)
            if match:
                peaks[match["thread"].strip()] = (int(match["used"]), int(match["size"]))
        return peaks

    def close(self) -> None:
        self._sock.close()
        self._log.close()


@pytest.fixture
def dut(request):
    out = Path(os.environ["EF_HW_OUT"])
    out.mkdir(parents=True, exist_ok=True)
    name = re.sub(r"[^A-Za-z0-9_.-]", "_", request.node.name)
    board = BoardDut(os.environ["EF_DUT_ADDRESS"], out / f"{name}.log")
    try:
        yield board
        peaks = board.stack_peaks()
        with (out / "stacks.jsonl").open("a", encoding="utf-8") as f:
            f.write(json.dumps({"test": request.node.nodeid, "peaks": peaks}) + "\n")
    finally:
        board.close()
