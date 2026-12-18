# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Integration tests of the device firmware on native_sim.

Each test runs the firmware built by its scenario (testcase.yaml) from the
start, and checks its console output: the detection and health records
printed by the console transport, and the log lines.

The diagnostic shell is the output of the log (ADR-0009): the records and the
log lines reach the console through it, whole, and it redraws its prompt
("ef> ") around each of them, so one or more prompts may start a line. Lines are
read through clean(), and the regular expressions given to readlines_until()
accept the prompts (P).

Simulated time runs faster than real time (test.conf): a test reads lines until
what it waits for. To check that nothing more comes, it waits for a mark in
simulated time, the next health record, never for a delay in real time: on a
slow machine, a real delay would let the firmware run less, and the check
would pass without proving anything.
"""

import os
import re
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from twister_harness import DeviceAdapter

# Window of 1024 samples every 512 at 1 kHz: first window ends at 1.024 s.
WINDOW_END_FIRST_US = 1_024_000
# Delay of the start of the acquisition after the boot, which shifts the time of every record:
# none on native_sim; on the board, a little, set by scripts/hw-test.sh. The steps between
# records stay exact.
START_OFFSET_MAX_US = int(os.environ.get("EF_START_OFFSET_MAX_US", "0"))
WINDOW_HOP_US = 512_000
SAMPLE_PERIOD_US = 1_000
# Pinned in test.conf (CONFIG_EF_HEALTH_PERIOD_S=10): a new default in app/Kconfig changes
# nothing here.
HEALTH_PERIOD_US = 10_000_000
# Duration of the endurance test, in simulated time.
ENDURANCE_US = 600 * 1_000_000
# Tolerance on the period of the health thread: a few ticks of the RTOS.
HEALTH_PERIOD_TOLERANCE_US = 100_000

GOLDEN_DIR = Path(__file__).parent.parent / "golden"

# Prompt of the diagnostic shell (CONFIG_SHELL_PROMPT_UART in app/prj.conf), possibly at the
# start of a line, before a record that came while the shell waited for a command.
# Terminal control sequences too (ESC [ ... letter), should the shell ever redraw its prompt.
PROMPT_RE = re.compile(r"^(?:ef> |\x1b\[[0-9;]*[A-Za-z])+")
# Start of a line, in a regular expression given to readlines_until(): after the prompts.
P = r"^(?:ef> |\x1b\[[0-9;]*[A-Za-z])*"
VERSION_RE = re.compile(r"Edge Foresight (?P<version>\S+) ")

DETECTION_RE = re.compile(
    r"^detection end_us=(?P<end_us>\d+) decision=(?P<decision>\w+) "
    r"score_milli=(?P<score_milli>\d+) detector=(?P<detector>\w+) model=(?P<model>[\d.]+)$"
)
HEALTH_RE = re.compile(r"^health (?P<fields>.*)$")
LOG_RE = re.compile(r"<(?P<level>inf|wrn|err|dbg)> (?P<text>.*)$")
DROPPED_RE = re.compile(r"--- \d+ messages dropped ---")


def clean(line: str) -> str:
    """@p line without its line end and without the prompts that start it."""
    return PROMPT_RE.sub("", line.strip())


@dataclass
class Detection:
    end_us: int
    decision: str
    score_milli: int
    detector: str
    model: str


def parse_detections(lines: list[str]) -> list[Detection]:
    """Detection records among @p lines, in order."""
    found = []
    for line in lines:
        match = DETECTION_RE.match(clean(line))
        if match:
            found.append(
                Detection(
                    end_us=int(match["end_us"]),
                    decision=match["decision"],
                    score_milli=int(match["score_milli"]),
                    detector=match["detector"],
                    model=match["model"],
                )
            )
    return found


def parse_health(lines: list[str]) -> list[dict[str, str]]:
    """Health records among @p lines, in order, as field name to value."""
    found = []
    for line in lines:
        match = HEALTH_RE.match(clean(line))
        if match:
            found.append(dict(field.split("=", 1) for field in match["fields"].split()))
    return found


def logs(lines: list[str], level: str) -> list[str]:
    """Texts of the log lines of @p level ("inf", "wrn", "err")."""
    texts = []
    for line in lines:
        match = LOG_RE.search(line)
        if match and match["level"] == level:
            texts.append(match["text"])
    return texts


def read_detections(dut: DeviceAdapter, count: int) -> tuple[list[str], list[Detection]]:
    """Reads until @p count detection records; returns all the lines read and the records."""
    lines = dut.readlines_until(
        regex=P + "detection ", timeout=30, print_output=False
    )
    while len(parse_detections(lines)) < count:
        lines += dut.readlines_until(regex=P + "detection ", timeout=30, print_output=False)
    return lines, parse_detections(lines)


def read_health(dut: DeviceAdapter, count: int) -> tuple[list[str], list[dict[str, str]]]:
    """Reads until @p count health records; returns all the lines read and the records."""
    lines: list[str] = []
    while len(parse_health(lines)) < count:
        lines += dut.readlines_until(regex=P + "health ", timeout=30, print_output=False)
    return lines, parse_health(lines)


def read_health_until(
    dut: DeviceAdapter, condition: Callable[[dict[str, str]], bool]
) -> tuple[list[str], list[dict[str, str]]]:
    """Reads health records until one meets @p condition; returns all the lines read and the
    records, the one that meets it last."""
    lines: list[str] = []
    while not any(condition(record) for record in parse_health(lines)):
        lines += dut.readlines_until(regex=P + "health ", timeout=30, print_output=False)
    return lines, parse_health(lines)


def read_until_next_health(dut: DeviceAdapter) -> list[str]:
    """Reads until the next health record: a mark in simulated time, one health period later
    at most. Returns the lines read, the record included."""
    return dut.readlines_until(regex=P + "health ", timeout=30, print_output=False)


def command(dut: DeviceAdapter, text: str, reply: str) -> tuple[list[str], str]:
    """Sends the shell command @p text, reads until the line that starts with @p reply (a
    regular expression); returns the lines read and that reply, clean."""
    dut.write(f"{text}\n".encode())
    lines = dut.readlines_until(regex=P + reply, timeout=30, print_output=False)
    return lines, clean(lines[-1])


def firmware_version(lines: list[str]) -> str:
    """Version printed at boot, among @p lines."""
    for line in lines:
        match = VERSION_RE.search(line)
        if match:
            return match["version"]
    raise AssertionError("no boot line with the version")


def start_offset_us(first_end_us: int, expected_us: int) -> int:
    """Delay of the first window, @p first_end_us, after its nominal end @p expected_us;
    checked against START_OFFSET_MAX_US."""
    offset = first_end_us - expected_us
    assert 0 <= offset <= START_OFFSET_MAX_US, (
        f"first window ends at {first_end_us} us, expected {expected_us} us "
        f"(+{START_OFFSET_MAX_US} us at most)"
    )
    return offset


def assert_window_ends(ends: list[int], expected: list[int]) -> None:
    """@p ends are @p expected, shifted by the same start offset."""
    assert len(ends) == len(expected), f"windows {ends}, expected {expected}"
    if ends:
        offset = start_offset_us(ends[0], expected[0])
        assert ends == [end + offset for end in expected], "a window is missing, repeated or late"


def without_offset(lines: list[str]) -> list[str]:
    """Detection lines with the start offset removed from their time, to compare with golden/."""
    if not lines:
        return []
    found = [DETECTION_RE.match(line) for line in lines]
    offset = start_offset_us(int(found[0]["end_us"]), WINDOW_END_FIRST_US)
    return [
        line.replace(f"end_us={m['end_us']} ", f"end_us={int(m['end_us']) - offset} ", 1)
        for line, m in zip(lines, found)
    ]


def golden_lines(name: str) -> list[str]:
    """Reference lines of golden/<name>.txt."""
    return (GOLDEN_DIR / f"{name}.txt").read_text().splitlines()


def detection_lines(lines: list[str]) -> list[str]:
    return [clean(line) for line in lines if DETECTION_RE.match(clean(line))]


def assert_no_warning_nor_error(lines: list[str]) -> None:
    problems = logs(lines, "wrn") + logs(lines, "err")
    assert not problems, f"unexpected warnings or errors: {problems}"
    assert_no_console_drop(lines)


def assert_no_console_drop(lines: list[str]) -> None:
    """No "--- N messages dropped ---" line: the log, or the shell queue behind it, lost
    nothing. The shell counts its own drops apart from log_messages_dropped."""
    drops = [clean(line) for line in lines if DROPPED_RE.search(line)]
    assert not drops, f"console output dropped: {drops}"


def assert_whole_records(lines: list[str]) -> None:
    """Every line that holds a record is exactly one whole record: none cut, none glued to
    another line."""
    for line in lines:
        text = clean(line)
        if "detection " in text:
            assert DETECTION_RE.match(text), f"detection record not whole: {text!r}"
        if "health " in text:
            assert HEALTH_RE.match(text) and text.endswith(" model=0.0.0"), (
                f"health record not whole: {text!r}"
            )


def as_int(record: dict[str, str], field: str) -> int:
    return int(record[field])


# ---- Normal recording ------------------------------------------------------------------


def test_normal_recording_gives_normal_detections(dut: DeviceAdapter):
    """Start-up, then one normal detection per window step, none missing or late.

    @relation(SW-APP-001, scope=function)
    @relation(SW-APP-007, scope=function)
    @relation(SW-ACQ-004, scope=function)
    @relation(SW-ACQ-007, scope=function)
    @relation(SW-DET-002, scope=function)
    @relation(SW-RES-002, scope=function)
    """
    lines, detections = read_detections(dut, 20)

    assert "app: Initializing -> Running: startup succeeded" in " ".join(logs(lines, "inf"))
    ends = [d.end_us for d in detections[:20]]
    assert_window_ends(ends, [WINDOW_END_FIRST_US + i * WINDOW_HOP_US for i in range(20)])
    for detection in detections:
        assert detection.decision == "normal"
        assert detection.score_milli < 1000, "score above the threshold"
        assert detection.detector == "reference"
        assert detection.model == "0.0.0"
    assert_no_warning_nor_error(lines)


def test_normal_recording_gives_the_reference_records(dut: DeviceAdapter):
    """The replay is deterministic: the first 20 detection records, scores included, are
    those of golden/normal.txt. Any change of the processing shows here, even if every
    decision stays normal.

    @relation(SW-DET-002, scope=function)
    @relation(SW-RES-001, scope=function)
    """
    lines, _ = read_detections(dut, 20)

    assert without_offset(detection_lines(lines)[:20]) == golden_lines("normal")


def test_normal_recording_gives_a_healthy_record(dut: DeviceAdapter):
    """Periodic health record, counters consistent with the sensor rate, no error.

    @relation(SW-HLTH-001, scope=function)
    @relation(SW-HLTH-003, scope=function)
    @relation(SW-HLTH-004, scope=function)
    """
    lines, records = read_health(dut, 3)
    detections = parse_detections(lines)

    uptimes = [as_int(record, "uptime_us") for record in records[:3]]
    assert uptimes[0] <= HEALTH_PERIOD_US + HEALTH_PERIOD_TOLERANCE_US, "first record late"
    for earlier, later in zip(uptimes, uptimes[1:]):
        assert abs((later - earlier) - HEALTH_PERIOD_US) <= HEALTH_PERIOD_TOLERANCE_US, (
            "period not kept"
        )

    for record in records[:3]:
        uptime_us = as_int(record, "uptime_us")
        assert record["state"] == "running"

        samples = as_int(record, "samples_acquired")
        assert abs(samples - uptime_us // SAMPLE_PERIOD_US) <= 20, "samples behind the sensor"
        if samples >= 1024:
            expected_windows = (samples - 1024) // 512 + 1
            assert abs(as_int(record, "windows_processed") - expected_windows) <= 1
        assert as_int(record, "detections_published") == as_int(record, "windows_processed")

        for field in (
            "samples_lost",
            "log_messages_dropped",
            "publications_dropped",
            "errors_sensor",
            "errors_acquisition",
            "errors_detector",
            "errors_transport",
            "errors_log",
        ):
            assert as_int(record, field) == 0, f"{field} is not 0"
        assert record["model"] == "0.0.0"

    assert len(detections) >= as_int(records[0], "detections_published")
    assert_no_warning_nor_error(lines)


# ---- Anomaly recording -----------------------------------------------------------------


def test_anomaly_recording_gives_anomalies(dut: DeviceAdapter):
    """Vibration above the threshold: every window flagged, with a stable score.

    @relation(SW-DET-002, scope=function)
    @relation(SW-RES-001, scope=function)
    """
    lines, detections = read_detections(dut, 10)

    for detection in detections:
        assert detection.decision == "anomaly"
        # 120 Hz vibration of about 35.7 mg RMS on Y, threshold 20 mg: score about 1.787.
        assert 1_770 <= detection.score_milli <= 1_800, f"score {detection.score_milli}"
    assert_no_warning_nor_error(lines)
    assert without_offset(detection_lines(lines)[:10]) == golden_lines("anomaly"), (
        "records differ from golden/"
    )


# ---- Gap in the numbering --------------------------------------------------------------


def test_gap_moves_the_windows_and_is_counted(dut: DeviceAdapter):
    """10 samples missing (500 to 509): the first window ends 10 periods later.

    @relation(SW-ACQ-002, scope=function)
    @relation(SW-ACQ-007, scope=function)
    """
    lines, detections = read_detections(dut, 3)

    first_us = WINDOW_END_FIRST_US + 10 * SAMPLE_PERIOD_US
    assert_window_ends([d.end_us for d in detections[:2]], [first_us, first_us + WINDOW_HOP_US])
    for detection in detections:
        assert detection.decision == "normal"
    assert not logs(lines, "err")


# ---- Sensor falling silent: end of the recording ---------------------------------------


def test_sensor_falling_silent_enters_fault(dut: DeviceAdapter):
    """The recording stops after 2 s: silence, then Fault, and no record after.

    @relation(SW-ACQ-006, scope=function)
    @relation(SW-APP-004, scope=function)
    """
    lines = dut.readlines_until(regex=r"-> Fault: sensor silent", timeout=30, print_output=False)
    detections = parse_detections(lines)

    # 2000 samples: two complete windows only (ending at 1024 and 1536).
    assert_window_ends([d.end_us for d in detections], [1_024_000, 1_536_000])
    assert "acquisition: New silence period started" in " ".join(logs(lines, "wrn"))
    assert "app: Running -> Fault: sensor silent" in " ".join(logs(lines, "err"))

    # Up to the next health record (simulated time): nothing more is processed.
    later = read_until_next_health(dut)
    assert not parse_detections(later), "detection after the fault"
    assert parse_health(later)[-1]["state"] == "fault"


def test_fault_is_reported_in_the_health_record(dut: DeviceAdapter):
    """The health record shows Fault and counts the silence.

    @relation(SW-HLTH-001, scope=function)
    @relation(SW-HLTH-003, scope=function)
    """
    # The first record comes at start-up, before the silence: the one after the Fault counts.
    _, records = read_health_until(dut, lambda record: record["state"] == "fault")

    record = records[-1]
    assert record["state"] == "fault"
    assert as_int(record, "samples_acquired") == 2000
    assert as_int(record, "windows_processed") == 2
    assert as_int(record, "errors_sensor") == 1, "one silence, no read error"


# ---- Sensor absent ---------------------------------------------------------------------


def test_absent_sensor_enters_fault_at_start_up(dut: DeviceAdapter):
    """The sensor does not start: Fault with its cause, no processing, and the health
    record reports the fault.

    @relation(SW-APP-003, scope=function)
    @relation(SW-HLTH-003, scope=function)
    """
    lines = dut.readlines_until(
        regex=r"-> Fault: sensor start failed", timeout=30, print_output=False
    )
    # The health record still comes, and reports the fault: a mark in simulated time.
    lines += read_until_next_health(dut)

    assert "app: Initializing -> Fault: sensor start failed" in " ".join(logs(lines, "err"))
    assert "start failed" in " ".join(logs(lines, "err"))
    assert not parse_detections(lines), "detection without a sensor"
    record = parse_health(lines)[-1]
    assert record["state"] == "fault"
    assert as_int(record, "samples_acquired") == 0


# ---- Sensor stops responding -----------------------------------------------------------


def test_read_errors_then_silence_enter_fault(dut: DeviceAdapter):
    """Reads fail after 1500 samples: read error, then silence, then Fault.

    @relation(SW-ACQ-006, scope=function)
    @relation(SW-APP-004, scope=function)
    """
    lines = dut.readlines_until(regex=r"-> Fault: sensor silent", timeout=30, print_output=False)
    detections = parse_detections(lines)

    # 1500 samples: one complete window only (ending at 1024).
    assert_window_ends([d.end_us for d in detections], [1_024_000])
    errors = " ".join(logs(lines, "err"))
    assert "acquisition: Sensor read IoError" in errors
    assert "app: Running -> Fault: sensor silent" in errors


# ---- Endurance ---------------------------------------------------------------------------


def test_ten_minutes_without_loss_nor_drift(dut: DeviceAdapter):
    """Ten minutes of operation (simulated, seconds of real time): no sample lost, no record
    dropped, no error, and the counters exactly those of a 1 kHz sensor.

    @relation(SW-APP-007, scope=function)
    @relation(SW-HLTH-001, scope=function)
    """
    # Anchored on the uptime, not on a count of records: the first record comes at start-up,
    # and each period may last a tick longer (k_msleep() waits at least the period).
    lines, records = read_health_until(
        dut, lambda record: as_int(record, "uptime_us") >= ENDURANCE_US
    )
    last = records[-1]

    uptime_us = as_int(last, "uptime_us")
    samples = as_int(last, "samples_acquired")
    assert abs(samples - uptime_us // SAMPLE_PERIOD_US) <= 20, "acquisition behind the sensor"
    assert abs(as_int(last, "windows_processed") - ((samples - 1024) // 512 + 1)) <= 1
    assert as_int(last, "detections_published") == as_int(last, "windows_processed")
    for field in ("samples_lost", "publications_dropped", "log_messages_dropped"):
        assert as_int(last, field) == 0, f"{field} is not 0"
    for field in ("errors_sensor", "errors_acquisition", "errors_detector"):
        assert as_int(last, field) == 0, f"{field} is not 0"
    assert all(record["state"] == "running" for record in records)

    # Every detection record printed, none missing nor repeated, all normal.
    ends = [d.end_us for d in parse_detections(lines)]
    assert_window_ends(ends, [WINDOW_END_FIRST_US + i * WINDOW_HOP_US for i in range(len(ends))])
    assert all(d.decision == "normal" for d in parse_detections(lines))
    assert_no_console_drop(lines)
    assert_whole_records(lines)


# ---- Diagnostic commands ---------------------------------------------------------------


def test_status_counters_and_refused_recovery_while_running(dut: DeviceAdapter):
    """While running: `ef status` gives the version of the boot line, the state, its cause
    and the uptime; `ef counters` gives a health record at this instant; `ef recover` is
    refused outside Fault.

    @relation(SW-DIAG-001, scope=function)
    @relation(SW-DIAG-002, scope=function)
    @relation(SW-DIAG-003, scope=function)
    """
    boot, _ = read_detections(dut, 1)
    version = firmware_version(boot)

    _, status = command(dut, "ef status", "status ")
    match = re.fullmatch(
        r'status version=(?P<version>\S+) state=running cause="startup succeeded" '
        r"uptime_us=(?P<uptime_us>\d+)",
        status,
    )
    assert match, f"unexpected status line: {status}"
    assert match["version"] == version
    assert int(match["uptime_us"]) >= WINDOW_END_FIRST_US

    _, counters = command(dut, "ef counters", "health ")
    record = parse_health([counters])[0]
    assert record["state"] == "running"
    assert as_int(record, "samples_acquired") > 0
    assert as_int(record, "samples_lost") == 0

    _, refused = command(dut, "ef recover", "recover ")
    assert refused == "recover refused state=running"


def test_absent_sensor_status_and_recovery_that_fails(dut: DeviceAdapter):
    """Sensor absent at start-up: the shell stays available (SW-APP-003); `ef status` gives
    Fault and its cause; `ef recover` runs the start-up again, which fails again.

    @relation(SW-APP-003, scope=function)
    @relation(SW-DIAG-001, scope=function)
    @relation(SW-DIAG-003, scope=function)
    """
    dut.readlines_until(regex=r"-> Fault: sensor start failed", timeout=30, print_output=False)

    _, status = command(dut, "ef status", "status ")
    assert re.fullmatch(
        r'status version=\S+ state=fault cause="sensor start failed" uptime_us=\d+', status
    ), f"unexpected status line: {status}"

    _, recovered = command(dut, "ef recover", "recover ")
    assert recovered == 'recover state=fault cause="sensor start failed"'


def test_recovery_after_the_end_of_the_recording_replays_it_again(dut: DeviceAdapter):
    """End of the recording: Fault. `ef recover` restarts the start-up sequence; the replay
    starts again from its first sample: detections again, then Fault again at its end.

    @relation(SW-APP-005, scope=function)
    @relation(SW-DIAG-003, scope=function)
    """
    dut.readlines_until(regex=r"-> Fault: sensor silent", timeout=30, print_output=False)

    _, recovered = command(dut, "ef recover", "recover ")
    assert recovered == 'recover state=running cause="startup succeeded"'

    lines = dut.readlines_until(regex=r"-> Fault: sensor silent", timeout=30, print_output=False)
    detections = parse_detections(lines)
    # The recording again: 2 s of samples, so the same two windows (their times are those of
    # the clock, later than the first replay).
    assert len(detections) == 2, f"expected 2 detections after the recovery, got {detections}"
    assert all(d.decision == "normal" for d in detections)


def test_shell_replies_and_records_stay_whole_lines(dut: DeviceAdapter):
    """Shell commands while the records keep coming: every reply, record and log line reaches
    the console whole, none cut by another, nothing dropped (ADR-0009).

    On native_sim, a line is never cut whatever the configuration (no thread switch in the
    middle of a write of the host): the cut lines show on the board only, where
    scripts/board_probe.py counts them. Here, the test guards the path through the shell:
    its queue drops nothing under commands, and the replies stay whole.

    @relation(SW-DIAG-002, scope=function)
    @relation(SW-TCON-001, scope=function)
    """
    lines, _ = read_detections(dut, 1)

    for _ in range(20):
        read, counters = command(dut, "ef counters", "health ")
        lines += read
        assert parse_health([counters]), f"reply not whole: {counters!r}"
        read, status = command(dut, "ef status", "status ")
        lines += read
        assert re.fullmatch(r'status version=\S+ state=running cause="[^"]+" uptime_us=\d+', status), (
            f"reply not whole: {status!r}"
        )
    lines += read_until_next_health(dut)

    assert len(parse_detections(lines)) >= 2, "records stopped during the commands"
    assert_whole_records(lines)
    assert_no_warning_nor_error(lines)
