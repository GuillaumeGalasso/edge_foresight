# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Summary of a Twister run in Markdown, from its twister.json: one line per scenario, the
failed test cases, and the totals. The CI writes it to the job summary; locally it prints.

Usage: python3 -I scripts/twister_summary.py <twister.json>
"""

import json
import sys
from collections import Counter

PASSED = {"passed"}
SKIPPED = {"skipped", "filtered", "not run"}


def main(path: str) -> int:
    with open(path, encoding="utf-8") as f:
        suites = json.load(f)["testsuites"]

    lines = ["| Scenario | Status | Test cases | Run (s) |", "|---|---|---|---|"]
    cases = Counter()
    failed: list[str] = []
    for suite in sorted(suites, key=lambda s: s["name"]):
        counts = Counter(case["status"] for case in suite.get("testcases", []))
        cases.update(counts)
        passed = sum(n for status, n in counts.items() if status in PASSED)
        total = sum(counts.values())
        lines.append(
            f"| `{suite['name']}` | {suite['status']} | {passed}/{total} "
            f"| {suite.get('execution_time', '-')} |"
        )
        failed += [
            case["identifier"]
            for case in suite.get("testcases", [])
            if case["status"] not in PASSED | SKIPPED
        ]

    passed = sum(n for status, n in cases.items() if status in PASSED)
    run = sum(n for status, n in cases.items() if status not in SKIPPED)
    print(f"**{passed}/{run} test cases passed** in {len(suites)} scenarios\n")
    print("\n".join(lines))
    if failed:
        print("\n**Failed:**\n")
        print("\n".join(f"- `{name}`" for name in failed))
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        sys.exit(2)
    sys.exit(main(sys.argv[1]))
