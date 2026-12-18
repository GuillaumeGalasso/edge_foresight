#!/usr/bin/env python3
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Lets the board run, then sends shell commands and records the console.

Everything the board prints goes to the log file; the screen shows only the
replies to the commands (lines that are not records or logs). Runs on the host,
like scripts/flash.sh; standard library only, nothing to install (macOS, Linux).
Start it, then press RESET to record the boot as well. At the end, it counts the
lines where a record does not start the line (exit status 1 if any).

Usage: python3 -I scripts/board_probe.py <port> [seconds] [log file] [command...]
  port      e.g. /dev/cu.usbmodem1234 (ls /dev/cu.usbmodem*)
  seconds   run time before the commands, default 60
  log file  default board.log
  command   shell commands, sent in order, 2 s apart; default:
            "kernel thread stacks" "kernel thread list"
"""

import os
import re
import select
import sys
import termios
import time
import tty

DEFAULT_COMMANDS = ["kernel thread stacks", "kernel thread list"]
RECORD_PREFIXES = ("detection ", "health ", "[")
BAUD = termios.B115200
PROMPTS_RE = re.compile(r"^(?:ef> )+")


def open_port(name: str) -> int:
    """Opens @p name at 115200 bauds, 8N1, raw (no echo, no line editing)."""
    fd = os.open(name, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    tty.setraw(fd)
    attrs = termios.tcgetattr(fd)
    attrs[4] = BAUD  # input speed
    attrs[5] = BAUD  # output speed
    attrs[2] |= termios.CLOCAL | termios.CREAD
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIOFLUSH)
    return fd


class LineReader:
    """Reads the port for a while, writes every complete line to the log."""

    def __init__(self, fd: int, log) -> None:
        self.fd = fd
        self.log = log
        self.pending = b""

    def read_for(self, seconds: float) -> list[str]:
        lines: list[str] = []
        end = time.monotonic() + seconds
        while (remaining := end - time.monotonic()) > 0:
            ready, _, _ = select.select([self.fd], [], [], min(remaining, 0.2))
            if not ready:
                continue
            self.pending += os.read(self.fd, 4096)
            *complete, self.pending = self.pending.split(b"\n")
            for raw in complete:
                line = raw.decode("utf-8", errors="replace").rstrip("\r")
                self.log.write(line + "\n")
                lines.append(line)
            self.log.flush()
        return lines


def cut_lines(log_name: str) -> list[str]:
    """Lines of the log where a record does not start the line (after the prompts): a record
    printed in the middle of another line, or another line glued to it (ADR-0009)."""
    found = []
    with open(log_name, encoding="utf-8") as log:
        for raw in log:
            line = raw.rstrip("\n")
            text = PROMPTS_RE.sub("", line)
            for marker in ("detection end_us=", "health uptime_us="):
                if marker in text and not text.startswith(marker):
                    found.append(line)
                    break
    return found


def main() -> int:
    if len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help"):
        print(__doc__.strip())
        return 0
    if len(sys.argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    port_name = sys.argv[1]
    seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 60.0
    log_name = sys.argv[3] if len(sys.argv) > 3 else "board.log"
    commands = sys.argv[4:] or DEFAULT_COMMANDS

    fd = open_port(port_name)
    try:
        with open(log_name, "w", encoding="utf-8") as log:
            reader = LineReader(fd, log)
            print(f"Recording {port_name} to {log_name} for {seconds:.0f} s...")
            reader.read_for(seconds)
            for command in commands:
                print(f"\n==> {command}")
                os.write(fd, (command + "\r").encode())
                for line in reader.read_for(2.0):
                    text = line.removeprefix("ef> ")
                    if text and not text.startswith(RECORD_PREFIXES) and text != command:
                        print(text)
    finally:
        os.close(fd)
    print(f"\nFull console in {log_name}")
    cut = cut_lines(log_name)
    print(f"Cut lines: {len(cut)}")
    for line in cut[:5]:
        print(f"  {line}")
    return 0 if not cut else 1


if __name__ == "__main__":
    sys.exit(main())
