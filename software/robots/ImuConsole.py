"""Robot keywords for timed LSM6DSV captures over the existing FinSH console."""
import math
import re
import sys
from statistics import mean

from FinshConsole import FinshConsole
from robot.api import logger
from robot.api.deco import keyword, library
from robot.api.exceptions import SkipExecution


ROW = re.compile(
    r"IMU t_ms=(\d+) ax_mg=(-?\d+) ay_mg=(-?\d+) az_mg=(-?\d+) "
    r"gx_mdps=(-?\d+) gy_mdps=(-?\d+) gz_mdps=(-?\d+)"
)


@library(scope="SUITE")
class ImuConsole(FinshConsole):
    @keyword
    def check_sample_rows(self, output, count: int, raw: bool = False):
        rows = []
        for line in output.splitlines():
            if raw:
                if not line.startswith("IMU RAW "):
                    raise AssertionError(f"Expected an uncorrected IMU row, received {line!r}")
                line = line.replace("IMU RAW ", "IMU ", 1)
            match = ROW.fullmatch(line)
            if not match:
                raise AssertionError(f"Unexpected IMU output {line!r}")
            rows.append(tuple(map(int, match.groups())))
        if len(rows) != count:
            raise AssertionError(f"Expected {count} samples, received {len(rows)}")
        # Board ticks are unsigned 32-bit milliseconds and may wrap mid-stream.
        intervals = [(b[0] - a[0]) % (1 << 32) for a, b in zip(rows, rows[1:])]
        if intervals:
            logger.info(f"Sample intervals in ms {intervals}")
            if not (min(intervals) >= 75 and max(intervals) <= 125 and 95 <= mean(intervals) <= 105):
                raise AssertionError(f"Expected 10 Hz sampling, intervals in ms {intervals}")
        return rows

    @keyword
    def check_stationary_samples(self, rows):
        accel = [math.hypot(*row[1:4]) for row in rows]
        gyro = [math.hypot(*row[4:]) for row in rows]
        summary = (f"{len(rows)} samples, acceleration {min(accel):.0f}–{max(accel):.0f} mg, "
                   f"peak angular speed {max(gyro):.0f} mdps")
        logger.info(summary, also_console=True)
        if min(accel) < 800 or max(accel) > 1200 or max(gyro) > 10000:
            raise AssertionError(f"Outside stationary limits. {summary}")

    @keyword
    def capture_guided_flip(self):
        if not sys.stdin.isatty():
            raise SkipExecution("A board operator is required")
        self._connect()
        logger.console("\nHold the board flat and still. You will have ten seconds to turn "
                       "it upside down, then hold still until capture ends. Type START to begin.")
        if input().strip() != "START":
            raise SkipExecution("Operator declined the motion capture")
        count = 0

        def prompt(line):
            nonlocal count
            if ROW.fullmatch(line):
                count += 1
                if count == 20:
                    logger.console("Flip the board 180 degrees now. You have ten seconds.")
                elif count == 120:
                    logger.console("Keep the board still in the new orientation.")

        # Each FinSH command is limited to 100 rows and restarts the IMU.
        first = self.run_shell_command("imu stream 100", timeout=15, on_line=prompt)
        second = self.run_shell_command("imu stream 100", timeout=15, on_line=prompt)
        logger.console("Capture complete. Describe the movement or any difficulty.")
        observation = input().strip()
        logger.info(f"Operator observation: {observation}")
        return first, second

    @keyword
    def check_flip_response(self, first, second):
        gap = (second[0][0] - first[-1][0]) % (1 << 32)
        logger.info(f"Interval across the two stream commands was {gap} ms")
        if not 0 < gap <= 1000:
            raise AssertionError(f"Unexpected interval between motion streams: {gap} ms")
        rows = first + second
        start, finish = rows[:15], rows[-15:]
        self.check_stationary_samples(start)
        self.check_stationary_samples(finish)
        gravity = [mean(row[i] for row in start) for i in (1, 2, 3)]
        axis = max(range(3), key=lambda i: abs(gravity[i]))
        final = mean(row[axis + 1] for row in finish)
        peak = max(math.hypot(*row[4:]) for row in rows[20:-15])
        summary = (f"Gravity on {'XYZ'[axis]} changed from {gravity[axis]:.0f} to {final:.0f} mg, "
                   f"peak angular speed {peak:.0f} mdps")
        logger.info(summary, also_console=True)
        if gravity[axis] * final >= 0 or min(abs(gravity[axis]), abs(final)) < 500 or peak < 20000:
            raise AssertionError(f"Expected a flip with a gyro response. {summary}")
