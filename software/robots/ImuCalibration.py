"""Static six-position calibration of the LSM6DSV FinSH output, in sensor axes."""
import csv
import json
import math
import os
import re
import struct
import sys
from datetime import datetime, timezone
from pathlib import Path
from statistics import mean, pstdev

from robot.api import logger
from robot.api.deco import keyword, library
from robot.api.exceptions import SkipExecution

FACES = ("+Z", "-Z", "+X", "-X", "+Y", "-Y")
FIT_COUNT = 40  # Reserve the last ten samples of each pose for validation.


def averages(rows):
    return [mean(col) for col in list(zip(*rows))[1:]]


def classify(rows):
    if len(rows) != 50:
        raise AssertionError("Each pose needs 50 samples")
    vector = averages(rows)
    accel = vector[:3]
    axis = max(range(3), key=lambda i: abs(accel[i]))
    if not 900 <= math.hypot(*accel) <= 1100:
        raise AssertionError("Expected about 1 g. Check the support and IMU settings.")
    if math.hypot(*(v for i, v in enumerate(accel) if i != axis)) > 250:
        raise AssertionError("Too far off axis. Square the board against the support.")
    spread = [pstdev(col) for col in list(zip(*rows))[1:]]
    if (max(spread[:3]) > 6 or max(spread[3:]) > 500 or
            max(math.hypot(*r[4:]) for r in rows) > 5000):
        raise AssertionError("Motion detected. Rest the board on a firm support and release it.")
    return ("+" if accel[axis] > 0 else "-") + "XYZ"[axis]


def fit_acceleration(vectors):
    # Gravity has unit length in g. Fit sum(q_i*x_i² + l_i*x_i) = 1 to
    # the six means. This uses all components even if a face is slightly tilted.
    matrix = []
    for vector in vectors:
        xyz = [v / 1000 for v in vector[:3]]
        matrix.append([v*v for v in xyz] + xyz + [1.0])
    for i in range(6):
        pivot = max(range(i, 6), key=lambda j: abs(matrix[j][i]))
        matrix[i], matrix[pivot] = matrix[pivot], matrix[i]
        divisor = matrix[i][i]
        if abs(divisor) < 1e-8:
            raise AssertionError("Insufficient independent gravity directions")
        matrix[i] = [v / divisor for v in matrix[i]]
        for j in range(6):
            if j != i:
                factor = matrix[j][i]
                matrix[j] = [a - factor*b for a, b in zip(matrix[j], matrix[i])]
    q, linear = [r[-1] for r in matrix[:3]], [r[-1] for r in matrix[3:]]
    if min(q) <= 0:
        raise AssertionError("Invalid gravity fit")
    center = [-b / (2*a) for a, b in zip(q, linear)]
    radius2 = 1 + sum(a*c*c for a, c in zip(q, center))
    return [1000*c for c in center], [math.sqrt(a / radius2) for a in q]


@library(scope="SUITE")
class ImuCalibration:
    @keyword
    def prepare_recorded_streams(self, record, output_dir):
        """Reconstruct possible register values for each archived, rounded raw row."""
        with (Path(record) / "samples.csv").open(newline="") as source:
            samples = list(csv.DictReader(source))
        if len(samples) != 300:
            raise AssertionError(f"Expected the 300 accepted samples, found {len(samples)}")
        blocks = []
        fields = ("ax_mg", "ay_mg", "az_mg", "gx_mdps", "gy_mdps", "gz_mdps")
        for start in range(0, len(samples), 100):
            block = samples[start:start + 100]
            binary = Path(output_dir) / f"imu-{start}.bin"
            original = [tuple(int(r[key]) for key in fields) for r in block]
            with binary.open("wb") as stream:
                for row in original:
                    gyro = [round(v / 8.75) for v in row[3:]]
                    accel = [round(v / 0.061) for v in row[:3]]
                    stream.write(struct.pack("<6h", *gyro, *accel))
            blocks.append((str(binary), original))
        return blocks

    @keyword
    def check_firmware_correction(self, record, raw, corrected):
        """Compare paired firmware output with the full-precision six-position fit."""
        fit = json.loads((Path(record) / "calibration.json").read_text())
        if not raw or len(raw) != len(corrected):
            raise AssertionError("Raw and corrected samples must be paired")
        for before, after in zip(raw, corrected):
            accel = [(x-b)*g for x, b, g in zip(before[1:4], fit["accel_bias_mg"], fit["accel_gain"])]
            gyro = [x-b for x, b in zip(before[4:], fit["gyro_bias_mdps"])]
            expected = tuple(math.trunc(x + math.copysign(0.5, x)) for x in accel + gyro)
            if after != (before[0], *expected):
                raise AssertionError(f"Raw {before}, expected {expected} at the same time, got {after}")

    @keyword
    def open_calibration_session(self, output_dir):
        if not sys.stdin.isatty():
            raise SkipExecution("A board operator is required")
        resume = os.getenv("CALIBRATION_SESSION")
        if resume:
            return self.resume_calibration(output_dir, resume)
        folder = Path(output_dir) / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
        folder.mkdir(parents=True)
        logger.info(f"Calibration files in {folder}", also_console=True)
        return folder, {}

    @keyword
    def resume_calibration(self, output_dir, session):
        if not re.fullmatch(r"[0-9]{8}T[0-9]{12}Z", session):
            raise AssertionError("Expected a calibration session timestamp")
        folder = Path(output_dir) / session
        if (folder / "calibration.json").exists():
            raise AssertionError("Calibration already completed")
        poses = {}
        for face in FACES:
            path = folder / f"{face}.json"
            if not path.is_file():
                continue
            rows = json.loads(path.read_text())
            if any(len(row) != 7 for row in rows) or classify(rows) != face:
                raise AssertionError(f"Incorrect saved pose in {path}")
            poses[face] = rows
        if not poses:
            raise AssertionError("No saved positions in that session")
        logger.info(f"Resuming {session} with {list(poses)}", also_console=True)
        return folder, poses

    @keyword
    def wait_for_pose(self, poses):
        missing = " ".join(face for face in FACES if face not in poses)
        logger.console(f"\nMissing {missing}. Rest on a new face or edge. "
                       "Type READY for a five-second capture, or STOP to finish early.")
        while True:
            answer = input().strip().upper()
            if answer == "READY":
                return
            if answer == "STOP":
                raise SkipExecution("Operator stopped before all six positions were recorded")
            logger.console("Type READY or STOP.")

    @keyword
    def record_pose(self, poses, rows, folder=None):
        face = classify(rows)
        if face in poses:
            raise AssertionError(f"{face} already captured. Choose another orientation.")
        if folder is not None:
            (folder / f"{face}.json").write_text(json.dumps(rows, indent=1) + "\n")
        poses[face] = rows
        logger.info(f"Accepted {face} ({len(poses)}/6). Mean [mg, mdps] {averages(rows)}",
                    also_console=True)

    @keyword
    def fit_calibration(self, poses):
        if set(poses) != set(FACES):
            raise AssertionError("Need both signs of X, Y and Z")
        vectors = [averages(poses[face][:FIT_COUNT]) for face in FACES]
        bias, gain = fit_acceleration(vectors)
        gyro = [mean(axis) for axis in zip(*(v[3:] for v in vectors))]
        if any(abs(v) > 60 for v in bias) or any(abs(g-1) > 0.05 for g in gain):
            raise AssertionError(f"Implausible accelerometer fit: {bias} mg, gains {gain}")
        return dict(sensor="LSM6DSV", axes="XYZ", accel_bias_mg=bias, accel_gain=gain,
                    gyro_bias_mdps=gyro, reference_mg=1000, fit_samples_per_pose=FIT_COUNT)

    @keyword
    def validate_calibration(self, poses, fit):
        results = {}
        for face, rows in poses.items():
            raw = averages(rows[FIT_COUNT:])
            accel = [(x-b)*g for x, b, g in zip(raw[:3], fit["accel_bias_mg"], fit["accel_gain"])]
            gyro = [x-b for x, b in zip(raw[3:], fit["gyro_bias_mdps"])]
            error = math.hypot(*accel) - 1000
            results[face] = dict(accel_norm_error_mg=error, gyro_mdps=gyro)
            if abs(error) > 10 or math.hypot(*gyro) > 1000:
                raise AssertionError(f"{face} held-out readings failed: {results[face]}")
        return results

    @keyword
    def save_calibration(self, folder, fit, validation):
        path = folder / "calibration.json"
        path.write_text(json.dumps(dict(**fit, validation=validation), indent=2) + "\n")
        logger.info(f"Saved {path}\n{fit}\nHeld-out validation {validation}", also_console=True)
