#!/usr/bin/env python3
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""Generate the small synthetic reference recordings of tests/data.

Usage: generate_reference_recordings.py <output directory>

Three recordings of 2 s at 1 kHz, range 2 g, in the dataset format of the ML
pipeline note (CSV with header seq,x,y,z in milli-g, and a JSON companion):

- normal:  sensor at rest, 1 g on Z plus noise;
- anomaly: the same, with a 120 Hz vibration of 50 mg added on X and Y;
- gap:     the normal recording with 10 consecutive samples missing (lost samples).

The noise uses a fixed seed: the files are identical at every run.
"""

import json
import math
import random
import sys
from pathlib import Path

RATE_HZ = 1000
DURATION_S = 2
RANGE_G = 2
GAP_START = 500
GAP_LENGTH = 10


def normal_samples(rng: random.Random) -> list[tuple[int, int, int, int]]:
    return [
        (seq, round(rng.gauss(0, 5)), round(rng.gauss(0, 5)), 1000 + round(rng.gauss(0, 5)))
        for seq in range(RATE_HZ * DURATION_S)
    ]


def with_vibration(samples: list[tuple[int, int, int, int]]) -> list[tuple[int, int, int, int]]:
    vibrated = []
    for seq, x, y, z in samples:
        v = round(50 * math.sin(2 * math.pi * 120 * seq / RATE_HZ))
        vibrated.append((seq, x + v, y + v, z))
    return vibrated


def write(directory: Path, name: str, samples, label: str, anomaly_type: str | None) -> None:
    lines = ["seq,x,y,z"] + [f"{s},{x},{y},{z}" for s, x, y, z in samples]
    (directory / f"{name}.csv").write_text("\n".join(lines) + "\n")
    metadata = {
        "schema_version": 1,
        "sensor": "synthetic",
        "serial_number": "none",
        "output_data_rate_hz": RATE_HZ,
        "range_g": RANGE_G,
        "date": "2026-11-29",
        "mounting": "none (generated)",
        "operating_conditions": {"speed_rpm": 0, "load": "none"},
        "label": label,
        "anomaly_type": anomaly_type,
    }
    (directory / f"{name}.json").write_text(json.dumps(metadata, indent=2) + "\n")


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    directory = Path(sys.argv[1])
    directory.mkdir(parents=True, exist_ok=True)

    normal = normal_samples(random.Random(2026))
    write(directory, "normal", normal, "normal", None)
    write(directory, "anomaly", with_vibration(normal), "anomaly", "vibration_120hz")
    gap = [s for s in normal if not GAP_START <= s[0] < GAP_START + GAP_LENGTH]
    write(directory, "gap", gap, "normal", None)
    return 0


if __name__ == "__main__":
    sys.exit(main())
