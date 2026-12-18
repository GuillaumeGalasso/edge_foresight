#!/usr/bin/env python3
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Relays the serial console of the board to a local socket, for the tests on the board.

Runs on the host (scripts/hw-test.sh), standard library only. Listens on 127.0.0.1 only, one
client at a time. A client sends one first line:
  RESET   the bridge resets the board (reset command), then sends its console from the boot;
  ATTACH  the bridge sends the console from now on.
Then the bridge relays both ways: the console of the board to the client, and what the client
writes to the board (line ends turned into carriage returns, as typed in a terminal). Every
byte the board prints goes to the log file, whoever is connected.

Usage: python3 -I scripts/board_bridge.py <serial port> <port file> <log file> <reset command>...
  port file  the bridge writes the port it listens on there, once ready
"""

import os
import select
import socket
import subprocess
import sys
import termios
import tty

BAUD = termios.B115200
BOOT_MARK = b"*** Booting Zephyr"


def open_serial(name: str) -> int:
    """Opens @p name at 115200 bauds, 8N1, raw."""
    fd = os.open(name, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    tty.setraw(fd)
    attrs = termios.tcgetattr(fd)
    attrs[4] = BAUD
    attrs[5] = BAUD
    attrs[2] |= termios.CLOCAL | termios.CREAD
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIOFLUSH)
    return fd


def read_serial(fd: int, log) -> bytes:
    """What the board printed, without the NUL bytes a reset can produce; logged."""
    try:
        data = os.read(fd, 4096).replace(b"\0", b"")
    except BlockingIOError:
        return b""
    log.write(data)
    log.flush()
    return data


def reset(fd: int, log, command: list[str]) -> bytes:
    """Resets the board; returns its console from the boot line (empty if the boot comes
    after the command). The console is read while the command runs: the boot can come before
    the command returns."""
    log.write(b"\n--- bridge: reset ---\n")
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    captured = b""
    while process.poll() is None:
        ready, _, _ = select.select([fd], [], [], 0.05)
        if ready:
            captured += read_serial(fd, log)
    output = process.stdout.read() if process.stdout else b""
    if process.returncode != 0:
        log.write(b"--- bridge: reset failed ---\n" + output)
        raise RuntimeError(f"reset command failed: {' '.join(command)}")
    start = captured.rfind(BOOT_MARK)
    return captured[start:] if start >= 0 else b""


def serve(client: socket.socket, fd: int, log, reset_command: list[str]) -> None:
    """Relays between @p client and the board until the client leaves."""
    first = b""
    while not first.endswith(b"\n"):
        chunk = client.recv(64)
        if not chunk:
            return
        first += chunk
    request, _, rest = first.partition(b"\n")
    if request.strip() == b"RESET":
        client.sendall(reset(fd, log, reset_command))
    elif request.strip() != b"ATTACH":
        return
    if rest:
        os.write(fd, rest.replace(b"\n", b"\r"))
    while True:
        ready, _, _ = select.select([fd, client], [], [], 1.0)
        if fd in ready:
            data = read_serial(fd, log)
            if data:
                client.sendall(data)
        if client in ready:
            data = client.recv(4096)
            if not data:
                return
            os.write(fd, data.replace(b"\n", b"\r"))


def main() -> int:
    if len(sys.argv) < 5:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    serial_name, port_file, log_name = sys.argv[1:4]
    reset_command = sys.argv[4:]
    fd = open_serial(serial_name)
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", 0))
    server.listen(1)
    with open(port_file, "w", encoding="utf-8") as f:
        f.write(f"{server.getsockname()[1]}\n")
    with open(log_name, "ab") as log:
        while True:
            # Between clients, the console still goes to the log.
            ready, _, _ = select.select([server, fd], [], [], 1.0)
            if fd in ready:
                read_serial(fd, log)
            if server in ready:
                client, _ = server.accept()
                with client:
                    try:
                        serve(client, fd, log, reset_command)
                    except (ConnectionError, RuntimeError) as error:
                        log.write(f"\n--- bridge: {error} ---\n".encode())


if __name__ == "__main__":
    sys.exit(main())
