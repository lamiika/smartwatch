"""Small FinSH transport for the CO5300 diagnostic firmware."""
import math
import re
import sys
from time import sleep

from FinshConsole import FinshConsole
from robot.api import logger
from robot.api.deco import keyword, library
from robot.api.exceptions import SkipExecution


@library(scope="SUITE")
class OledConsole(FinshConsole):
    def __init__(self, port, baud):
        super().__init__(port, baud)
        self.probe = None
        self.probe_attempted = False

    def _run(self, mode):
        self._connect()
        self.uart.write(f"oled {mode}\r".encode("ascii"))
        response = self._read_prompt(9 if mode == "probe" else 20, mode != "probe")
        logger.info(response)
        # RT-Thread can emit CR CR LF on the serial console.
        lines = [line for line in response.splitlines() if line.strip()]
        if not lines or lines[-1] != f"OLED {mode} complete, reset held":
            raise AssertionError(f"Incomplete or failed oled {mode} response\n{response}")
        if re.search(r"FAILED|TIMEOUT|MISMATCH|HAL error|assertion failed", response, re.I):
            raise AssertionError(response)
        return lines

    @keyword
    def dark_probe(self):
        # Share a single capture across the independent register and RAM checks.
        if not self.probe_attempted:
            self.probe_attempted = True
            self.probe = self._run("probe")
        if self.probe is None:
            raise AssertionError("See the first failed probe in this suite")
        return self.probe

    @keyword
    def run_visible_test(self, mode, description):
        if mode not in ("pulse", "colors", "minimal", "minimal-slow", "minimal-mode3", "single", "quad"):
            raise ValueError(mode)
        if not sys.stdin.isatty():
            raise SkipExecution("A live observer is required")
        self._connect()
        logger.console(f"\nWatch for {description}, then a blank screen.")
        if mode in ("single", "quad"):
            logger.console("Keep watching for about four seconds after the countdown as the background clears.")
        logger.console("Type START to begin the ten-second countdown.")
        if input().strip() != "START":
            raise SkipExecution("Observer declined the countdown")
        return self._run(mode)

    @keyword
    def confirm_visible_result(self, description):
        logger.console(f"Did you see {description}, then a blank screen? Type YES to pass.")
        if input().strip() != "YES":
            raise AssertionError("Observer did not confirm the expected display output")

    @keyword
    def check_pixel_samples(self, lines):
        samples = {}
        for line in lines:
            if not line.startswith("OLED RGB565="):
                continue
            row = re.fullmatch(r"OLED RGB565=([0-9a-f]{4}) single=([0-9a-f]{8}) quad=([0-9a-f]{8}) match", line)
            if not row:
                raise AssertionError(line)
            color, single, quad = row.groups()
            # Same low 24 bits as the SiFli CO5300 LCD_ReadPixel implementation.
            value = int(quad, 16) & 0xFFFFFF
            if color in samples or value != (int(single, 16) & 0xFFFFFF):
                raise AssertionError(f"Duplicate color or inconsistent pixel sample: {line}")
            if value in samples.values():
                logger.warn(f"RAM readback for {color} duplicates an earlier color. Verify visually.")
            samples[color] = value
        if list(samples) != ["f800", "07e0", "001f", "ffff", "0000"]:
            raise AssertionError(f"Missing or out-of-order RGB565 samples: {list(samples)}")
        if samples["ffff"] == samples["0000"]:
            raise AssertionError("White and black gave identical readback")

    @keyword
    def capture_with_scope(self, mode, signal, pad):
        """Each armed capture gets a fresh command, bypassing the cached dark probe."""
        if mode not in ("probe", "pulse", "te"):
            raise ValueError(mode)
        if not sys.stdin.isatty():
            raise SkipExecution("A scope operator is required")
        self._connect()
        logger.console(f"\nCH1 RESET at R57 pad 1. CH2 {signal} at {pad}. Both grounds to board GND.")
        logger.console("DC coupling, matched 10x probes, 200 ms/div, 20% pretrigger.")
        logger.console("Arm single acquisition on CH1 rising through 0.9 V.")
        if mode == "pulse":
            logger.console("START begins a ten-second countdown to a 600 ms white pulse at 15%.")
        elif mode == "te":
            logger.console("START begins a ten-second countdown before RESET rises. The display should stay dark.")
            logger.console("Zoom into the 600 ms pulse train on CH2. Measure the period between rising edges.")
        else:
            logger.console("START begins a ten-second countdown before RESET rises for the dark probe.")
        logger.console("Type START when armed, or press Enter to skip.")
        if input().strip() != "START":
            raise SkipExecution("Scope capture was not armed")
        # The pulse and TE commands already count down in firmware.
        if mode == "probe":
            for remaining in range(10, 0, -1):
                logger.console(f"Dark probe starts in {remaining}")
                sleep(1)
            logger.console("Watch the scope now. Sending the dark probe.")
        return self._run(mode)

    @keyword
    def record_te_period(self):
        """Only a measured pulse train can confirm the frame output."""
        logger.console("If RESET rose and the display stayed dark, enter the measured TE period in ms.")
        logger.console("Require at least two full periods. Enter NO for no pulses, MISS for no trigger, or describe a fault.")
        raw = input().strip()
        logger.info(f"Operator TE observation at R26 pad 1 (period in ms): {raw}")
        try:
            period = float(raw)
        except ValueError:
            raise AssertionError(f"No confirmed TE train: {raw or 'no measurement'}") from None
        if not math.isfinite(period) or not 0 < period <= 600 / 2:
            raise AssertionError(f"Invalid TE period for a 600 ms capture: {raw}")
        logger.info(f"Measured TE period {period:g} ms, equivalent to {1000 / period:.2f} Hz.")

    @keyword
    def record_scope_readings(self, signal, expected):
        """Record operator measurements in volts. No instrument link is needed."""
        logger.console(f"Enter RESET high, {signal} minimum and maximum in volts, separated by spaces.")
        logger.console("Use the interval while RESET is high. Enter MISS if the scope did not trigger.")
        while True:
            raw = input().strip()
            if raw.upper() == "MISS" or not raw:
                raise AssertionError("No usable scope capture. Check trigger and probe placement.")
            try:
                reset, low, high = map(float, raw.split())
                if all(map(math.isfinite, (reset, low, high))) and low <= high:
                    break
            except ValueError:
                pass
            logger.console("Enter three finite voltages in order, or MISS. This does not repeat the capture.")
        logger.info(f"Operator measured RESET high {reset:g} V, {signal} min {low:g} V, max {high:g} V.")
        logger.console(f"Did RESET rise cleanly from 0 to about 1.8 V and return low, with {signal} {expected}?")
        logger.console("Type YES to confirm or describe the deviation.")
        observation = input().strip()
        logger.info(f"Operator waveform check for {signal}: {observation}")
        if observation != "YES":
            raise AssertionError(f"Waveform not confirmed for {signal}: {observation}")
        # CO5300 §6.2 uses VIH >= 0.8 VDDI. Assume the nominal 1.8 V I/O supply.
        if reset < 0.8 * 1.8:
            raise AssertionError("RESET high below 1.44 V at nominal 1.8 V VDDI")
        return low, high
