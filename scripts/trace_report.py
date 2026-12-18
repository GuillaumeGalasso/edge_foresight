# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Requirement coverage and test results, for the traceability report (scripts/trace.sh).

Reads the software requirements of docs/reqs/software/ and the @relation markers of the
tests (tests/, and the check scripts scripts/check-*); a requirement is tested when one of
them carries its marker. Writes two badge files in the
format of the shields.io endpoint (requirements.json, tests.json), and prints a Markdown
summary: the CI writes it to the job summary; locally it prints.

Usage: python3 -I scripts/trace_report.py <repo dir> <badge dir> [<twister.json>]
"""

import json
import re
import sys
from collections import Counter
from pathlib import Path

UID_RE = re.compile(r"^UID: (?P<uid>\S+)$", re.MULTILINE)
STATUS_RE = re.compile(r"^STATUS: (?P<status>\S+)$", re.MULTILINE)
TITLE_RE = re.compile(r"^TITLE: (?P<title>.+)$", re.MULTILINE)
RELATION_RE = re.compile(r"@relation\((?P<uids>[^)]*?),\s*scope=")
DONE = {"Implemented", "Verified"}
PASSED = {"passed"}
SKIPPED = {"skipped", "filtered", "not run"}
SOURCE_SUFFIXES = {".c", ".cpp", ".h", ".hpp", ".py"}


def requirements(repo: Path) -> list[tuple[str, str, str]]:
    """(UID, status, title) of every software requirement, in file order."""
    found = []
    for sdoc in sorted((repo / "docs/reqs/software").glob("*.sdoc")):
        for block in sdoc.read_text(encoding="utf-8").split("[REQUIREMENT]")[1:]:
            uid, status, title = UID_RE.search(block), STATUS_RE.search(block), TITLE_RE.search(block)
            if uid and status and title:
                found.append((uid["uid"], status["status"], title["title"]))
    return found


def tested_uids(repo: Path) -> set[str]:
    """UIDs named by an @relation marker in a test or a check script."""
    uids: set[str] = set()
    paths = [p for p in (repo / "tests").rglob("*") if p.suffix in SOURCE_SUFFIXES]
    paths += sorted((repo / "scripts").glob("check-*"))
    for path in paths:
        if path.is_file():
            for match in RELATION_RE.finditer(path.read_text(encoding="utf-8", errors="replace")):
                uids.update(uid.strip() for uid in match["uids"].split(","))
    return uids


def test_results(twister_json: Path) -> tuple[int, int]:
    """(passed, run) test cases of a Twister run."""
    cases: Counter = Counter()
    for suite in json.loads(twister_json.read_text(encoding="utf-8"))["testsuites"]:
        cases.update(case["status"] for case in suite.get("testcases", []))
    passed = sum(n for status, n in cases.items() if status in PASSED)
    run = sum(n for status, n in cases.items() if status not in SKIPPED)
    return passed, run


def badge(path: Path, label: str, message: str, ok: bool) -> None:
    path.write_text(
        json.dumps(
            {
                "schemaVersion": 1,
                "label": label,
                "message": message,
                "color": "brightgreen" if ok else "orange",
            }
        )
        + "\n",
        encoding="utf-8",
    )


def main(repo: Path, badge_dir: Path, twister_json: Path | None) -> int:
    badge_dir.mkdir(parents=True, exist_ok=True)
    reqs = requirements(repo)
    tested = tested_uids(repo)
    done = [r for r in reqs if r[1] in DONE]
    done_tested = [r for r in done if r[0] in tested]
    untested = [r for r in done if r[0] not in tested]

    badge(
        badge_dir / "requirements.json",
        "requirements tested",
        f"{len(done_tested)}/{len(done)}",
        not untested,
    )
    print(
        f"**{len(done_tested)}/{len(done)} implemented software requirements tested** "
        f"({len(reqs)} in all: "
        + ", ".join(f"{n} {s}" for s, n in sorted(Counter(r[1] for r in reqs).items()))
        + ")\n"
    )
    if untested:
        print("Implemented, no test marker:\n")
        print("\n".join(f"- `{uid}` {title}" for uid, _, title in untested))
        print()

    if twister_json is not None:
        passed, run = test_results(twister_json)
        badge(badge_dir / "tests.json", "tests", f"{passed}/{run} passed", passed == run > 0)
        print(f"**{passed}/{run} test cases passed** (simulation)")
    return 0


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        print(__doc__.strip(), file=sys.stderr)
        sys.exit(2)
    sys.exit(
        main(
            Path(sys.argv[1]),
            Path(sys.argv[2]),
            Path(sys.argv[3]) if len(sys.argv) == 4 else None,
        )
    )
