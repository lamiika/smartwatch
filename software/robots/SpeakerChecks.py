"""Signal measurements and operator prompts for the speaker Robot suite."""
from array import array
import math
from pathlib import Path
import re
import subprocess
import sys

from robot.api import logger
from robot.api.deco import keyword
from robot.api.exceptions import SkipExecution

ROBOT_AUTO_KEYWORDS = False
RATE = 16000


def _filter(command, data, chunk=160):
    result = subprocess.run([command, "--filter", str(chunk)], input=data.tobytes(),
                            capture_output=True, timeout=3, check=True)
    output = array("h", result.stdout)
    if len(output) != len(data):
        raise AssertionError(f"Expected {len(data)} samples, got {len(output)}")
    return output


@keyword
def measure_filter_gain(command, frequency: int):
    samples = array("h", (round(12000 * math.sin(2 * math.pi * frequency * i / RATE))
                          for i in range(RATE)))
    filtered = _filter(command, samples)
    # Discard the first 100 ms. Each test frequency has whole cycles in the remaining window.
    def energy(values):
        return sum(x * x for x in values[RATE // 10:])

    gain = 10 * math.log10(energy(filtered) / energy(samples))
    logger.info(f"{frequency} Hz gain {gain:.4f} dB", also_console=True)
    return gain


@keyword
def check_filter_steps(command):
    samples = array("h", [32767] * 800 + [-32768] * 800 + [32767] * 800 + [0] * 800)
    data = _filter(command, samples)
    if data != _filter(command, samples, 37):
        raise AssertionError("Filter output depends on buffer boundaries")
    if data[800] != -32768 or data[1600] != 32767:
        raise AssertionError("Full-scale transitions did not saturate with correct polarity")
    for end in range(800, len(data) + 1, 800):
        if any(data[end - 160:end]):
            raise AssertionError(f"Residual DC at sample {end}")


@keyword
def check_filtered_tone(path, repeats: int = 1):
    """Compare every captured sample to an independently computed double-precision biquad."""
    actual = array("h", Path(path).read_bytes())
    # One second of 1 kHz at 1/32 scale, 100 ms fades, then three drain blocks.
    k = math.tan(math.pi * 300 / RATE)
    b = 1 / (1 + math.sqrt(2) * k + k * k)
    a1 = 2 * (k * k - 1) * b
    a2 = (1 - math.sqrt(2) * k + k * k) * b
    expected = []
    x1 = x2 = y1 = y2 = 0
    for i in range(RATE + 480):
        fade = max(0, min(1600, i, RATE - 1 - i))
        x = int(round(1024 * math.sin(2 * math.pi * 1000 * i / RATE)) * fade / 1600)
        y = b * (x - 2 * x1 + x2) - a1 * y1 - a2 * y2
        expected.append(round(y))
        x2, x1, y2, y1 = x1, x, y1, y
    if len(actual) != repeats * len(expected):
        raise AssertionError(f"Got {len(actual)} samples, expected {repeats * len(expected)}")
    error = max(abs(a - b) for a, b in zip(actual, expected * repeats))
    logger.info(f"Captured {len(actual)} PCM samples, maximum difference {error} counts")
    if error > 1 or any(actual[-320:]):
        raise AssertionError("Tone, filter, fades or final silence differ from the reference")


@keyword
def check_playback_response(output, expected):
    """Distinguish a boot prompt during playback from the command returning."""
    reason = re.search(r"Reason:\s*([0-9a-fA-F]{8})", output)
    if reason and int(reason[1], 16) & 0x80:
        raise AssertionError("LOWBAT reset during playback. Check the shared BAT supply before retrying.")
    if reason or "SFBL" in output or "Speaker ready." in output:
        raise AssertionError("Board rebooted during playback. Inspect the serial log.")
    if "SPEAKER ERROR" in output or not output.endswith(expected):
        raise AssertionError(f"Playback did not complete successfully. Received {output!r}")


@keyword
def wait_for_listener():
    if not sys.stdin.isatty():
        raise SkipExecution("A listener at the board is required")
    logger.console("\nCheck the BAT supply first. Keep the speaker away from your ear.")
    logger.console("Type PLAY for one second of 1 kHz audio, or ARMED if capturing BAT+ to board GND.")
    answer = input().strip()
    if answer not in ("PLAY", "ARMED"):
        raise SkipExecution("Listener declined playback")
    return answer == "ARMED"


@keyword
def record_bat_capture():
    logger.console("\nEnter BAT idle and minimum voltages, or describe the capture if no reading was obtained.")
    observation = input().strip()
    logger.info(f"Operator BAT capture during speaker tone: {observation!r}")
    if not observation:
        raise AssertionError("Missing operator BAT observation")


@keyword
def record_listening_result():
    logger.console("\nType HEARD for one clear tone followed by silence, or describe what happened.")
    answer = input().strip()
    logger.info(f"Listener reported {answer!r}")
    if answer != "HEARD":
        raise AssertionError(f"Clear tone and return to silence unconfirmed. Received {answer!r}")


@keyword
def check_recorded_playback(path):
    """Check timed DMA output against a simulated, ordered three-note PDM capture."""
    samples = array("h", Path(path).read_bytes())
    # Cue and drain occupy 103 blocks. Speaker preparation begins 700 ms
    # after stop and takes 70 ms. The next 21 silent writes take 210 ms.
    cue = 103 * 160
    start = cue + 21 * 160
    if len(samples) != start + 3 * RATE + 480 or any(samples[cue:start]) or any(samples[-320:]):
        raise AssertionError(f"Incorrect gap, replay length or drain ({len(samples)} samples)")
    for i, hz in enumerate((500, 1000, 1500)):
        section = samples[start + i * RATE + 800:start + (i + 1) * RATE - 800]
        phase = 2 * math.pi * hz / RATE
        sine = sum(x * math.sin(phase * n) for n, x in enumerate(section))
        cosine = sum(x * math.cos(phase * n) for n, x in enumerate(section))
        amplitude = 2 * math.hypot(sine, cosine) / len(section)
        if not 1700 < amplitude < 2100:
            raise AssertionError(f"Replay second {i + 1} has {amplitude:.1f} counts at {hz} Hz")


@keyword
def wait_for_recording():
    if not sys.stdin.isatty():
        raise SkipExecution("A listener at the board is required")
    logger.console("Type RECORD to play a beep, then speak for three seconds starting half a second after it ends.")
    if input().strip() != "RECORD":
        raise SkipExecution("Recording declined")


@keyword
def record_voice_result():
    logger.console("Type HEARD if you recognized your recording after the pause, or describe the problem.")
    answer = input().strip()
    logger.info(f"Listener reported {answer!r}")
    if answer != "HEARD":
        raise AssertionError("Voice playback unconfirmed")
