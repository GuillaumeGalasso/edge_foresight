#!/usr/bin/env python3
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Check that the core includes only port headers, its own headers and an
approved list of standard library headers (SW-PORT-003).

Usage: check_core_includes.py <repository root>
Exit status: 0 if every include is allowed, 1 otherwise.

@relation(SW-PORT-003, scope=file)
"""

import re
import sys
from pathlib import Path

# Standard headers the core may include: no allocation, no I/O, no OS.
APPROVED_STD_HEADERS = {
    "algorithm",
    "array",
    "atomic",
    "bit",
    "chrono",
    "cmath",
    "cstddef",
    "cstdint",
    "cstdio",
    "limits",
    "optional",
    "span",
    "string_view",
    "type_traits",
    "utility",
}

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]')


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    root = Path(sys.argv[1])
    core = root / "src" / "core"
    project_headers = {p.name for p in (root / "src" / "ports").glob("*.hpp")}
    project_headers |= {p.name for p in core.rglob("*.hpp")}

    violations = []
    for source in sorted(core.rglob("*")):
        if source.suffix not in {".cpp", ".hpp"}:
            continue
        for number, line in enumerate(source.read_text().splitlines(), start=1):
            match = INCLUDE.match(line)
            if not match:
                continue
            kind, header = match.groups()
            if kind == "<":
                allowed = header in APPROVED_STD_HEADERS
                written = f"<{header}>"
            else:
                allowed = Path(header).name in project_headers
                written = f'"{header}"'
            if not allowed:
                violations.append(f"{source.relative_to(root)}:{number}: #include {written}")

    if violations:
        print("Core isolation: includes not allowed (SW-PORT-003):", file=sys.stderr)
        for violation in violations:
            print(f"  {violation}", file=sys.stderr)
        return 1
    print("Core isolation: all includes allowed")
    return 0


if __name__ == "__main__":
    sys.exit(main())