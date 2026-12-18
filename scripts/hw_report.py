# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Result of a run of the tests on the board (scripts/hw-test.sh): columns for a terminal, or
Markdown (--markdown) for summary.md.

Reads the results folder: the JUnit report of each scenario (<scenario>/junit.xml), the stack
peaks read after each test (<scenario>/stacks.jsonl) and the console of the board
(console.log). Fails when a test failed, when a stack peak goes over the limit, or when a
record does not start its line (a line cut by another, ADR-0009).

Usage: python3 -I scripts/hw_report.py [--markdown] <results folder> [stack limit in %, default 75]
"""

import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

DEFAULT_STACK_LIMIT_PCT = 75
PROMPTS_RE = re.compile(r"^(?:ef> )+")
RECORD_MARKERS = ("detection end_us=", "health uptime_us=")


def test_results(results: Path) -> tuple[list[list[str]], int, int]:
    """Rows of the table of the scenarios, passed and run test cases."""
    rows, passed, run = [], 0, 0
    for junit in sorted(results.glob("*/junit.xml")):
        suite = ET.parse(junit).getroot()
        suite = suite if suite.tag == "testsuite" else suite.find("testsuite")
        tests = int(suite.get("tests", 0))
        bad = sum(int(suite.get(k, 0)) for k in ("failures", "errors"))
        skipped = int(suite.get("skipped", 0))
        passed += tests - bad - skipped
        run += tests - skipped
        status = "passed" if bad == 0 else "failed"
        rows.append([junit.parent.name, status, f"{tests - bad - skipped}/{tests - skipped}"])
    return rows, passed, run


def table(header: list[str], rows: list[list[str]], markdown: bool) -> str:
    """@p rows under @p header: a Markdown table, or columns aligned for a terminal."""
    if markdown:
        lines = ["| " + " | ".join(header) + " |", "|" + "---|" * len(header)]
        lines += ["| " + " | ".join(row) + " |" for row in rows]
        return "\n".join(lines)
    widths = [max(len(str(c)) for c in col) for col in zip(header, *rows)]
    lines = ["  ".join(c.ljust(w) for c, w in zip(header, widths)).rstrip()]
    lines.append("  ".join("-" * w for w in widths))
    lines += ["  ".join(c.ljust(w) for c, w in zip(row, widths)).rstrip() for row in rows]
    return "\n".join(lines)


def stack_peaks(results: Path) -> dict[str, tuple[int, int, str]]:
    """Thread to (highest peak, size, test where it was reached), over every test."""
    peaks: dict[str, tuple[int, int, str]] = {}
    for stacks in sorted(results.glob("*/stacks.jsonl")):
        for line in stacks.read_text(encoding="utf-8").splitlines():
            entry = json.loads(line)
            for thread, (used, size) in entry["peaks"].items():
                if thread not in peaks or used > peaks[thread][0]:
                    peaks[thread] = (used, size, entry["test"])
    return peaks


def cut_lines(console: Path) -> list[str]:
    """Lines where a record does not start the line, after the prompts."""
    found = []
    if not console.is_file():
        return found
    for line in console.read_text(encoding="utf-8", errors="replace").splitlines():
        text = PROMPTS_RE.sub("", line.rstrip("\r"))
        if any(m in text and not text.startswith(m) for m in RECORD_MARKERS):
            found.append(line)
    return found


def main(results: Path, limit_pct: int, markdown: bool) -> int:
    bold = (lambda t: f"**{t}**") if markdown else (lambda t: t)
    reasons: list[str] = []
    rows, passed, run = test_results(results)
    if run == 0 or passed != run:
        reasons.append(f"{run - passed} of {run} test cases failed")
    print(bold(f"{passed}/{run} test cases passed on the board") + "\n")
    print(table(["Scenario", "Status", "Test cases"], rows, markdown))

    peaks = stack_peaks(results)
    print("\n" + bold(f"Stack peaks (limit {limit_pct} % of the size)") + "\n")
    rows = []
    for thread, (used, size, test) in sorted(peaks.items()):
        pct = 100 * used / size
        over = pct > limit_pct
        if over:
            reasons.append(f"stack margin: {thread} {pct:.0f} % > {limit_pct} %")
        rows.append([thread, str(used), str(size), f"{pct:.0f} %" + (" over" if over else ""),
                     test.split("::")[-1]])
    if peaks:
        print(table(["Thread", "Peak", "Size", "Use", "Reached in"], rows, markdown))
    else:
        reasons.append("no stack measurement")
        print("No stack measurement.")

    cut = cut_lines(results / "console.log")
    if cut:
        reasons.append(f"{len(cut)} cut lines")
    print("\n" + bold(f"Cut lines: {len(cut)}"))
    for line in cut[:5]:
        print(f"- {line}")
    if reasons:
        print("\n" + bold("Failed: " + "; ".join(reasons)))
    return 1 if reasons else 0


if __name__ == "__main__":
    args = sys.argv[1:]
    markdown = "--markdown" in args
    args = [a for a in args if a != "--markdown"]
    if len(args) not in (1, 2):
        print(__doc__.strip(), file=sys.stderr)
        sys.exit(2)
    sys.exit(main(Path(args[0]), int(args[1]) if len(args) == 2 else DEFAULT_STACK_LIMIT_PCT, markdown))
