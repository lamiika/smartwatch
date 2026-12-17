"""Bake the measured LSM6DSV correction into the firmware at build time."""
import json
import math
import re
import sys
from pathlib import Path


def generate(record, output):
    session = record.parent.name
    data = json.loads(record.read_text())
    if (not re.fullmatch(r"[0-9]{8}T[0-9]{12}Z", session) or
            data["sensor"] != "LSM6DSV" or data["axes"] != "XYZ" or data["reference_mg"] != 1000):
        raise ValueError(f"Unexpected IMU calibration record {record}")

    def vector(key, low, high):
        values = data[key]
        if len(values) != 3 or not all(math.isfinite(x) and low <= x <= high for x in values):
            raise ValueError(f"Invalid {key} in {record}")
        return values

    bias = vector("accel_bias_mg", -60, 60)
    gain = vector("accel_gain", 0.95, 1.05)
    gyro = vector("gyro_bias_mdps", -5000, 5000)
    # Precompute the intercept so raw * slope + intercept fits in int64_t.
    # The firmware performs a single rounding of each corrected result.
    scale = 1_000_000_000
    lines = [
        "/* Generated from the board's dated calibration.json. */",
        "#pragma once",
        "#include <stdint.h>",
        f'#define IMU_CALIBRATION_ID "{session}"',
        f"#define IMU_CAL_SCALE {scale}LL",
    ]
    for name, values in [
        ("accel_gain", gain),
        ("accel_intercept_mg", [-b*g for b, g in zip(bias, gain)]),
        ("gyro_bias_mdps", gyro),
    ]:
        constants = ", ".join(f"{round(x * scale)}LL" for x in values)
        lines.append(f"static const int64_t imu_{name}[3] = {{{constants}}};")
    output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    generate(Path(sys.argv[1]), Path(sys.argv[2]))
