"""Exercise the actual Robot suite against a simulated serial port, without USB."""
from io import StringIO
import sys
import unittest
from unittest.mock import patch

import robot

HEADER = """OLED ID=331100
OLED C4 before sleep-out=80 after=80
"""
PROBE = HEADER + """OLED display-off 0A=98 0C=55 0D=00 52=00 (want 00) 54=20 C4=80
OLED RGB565=f800 single=7fff007f quad=55ff007f match
OLED RGB565=07e0 single=7fff007f quad=7fff007f match
OLED RAMRD cannot distinguish f800 and 07e0
OLED RGB565=001f single=7f00ff7f quad=7f00ff7f match
OLED RGB565=ffff single=7fffff7f quad=7fffff7f match
OLED RGB565=0000 single=7f00007f quad=7f00007f match
OLED forced-black 0A=98 0C=55 0D=08 52=00 (want 00) 54=20 C4=80
OLED scanning 0A=9c 0C=55 0D=08 52=00 (want 00) 54=20 C4=80
OLED dim 0A=9c 0C=55 0D=08 52=26 (want 26) 54=20 C4=80
OLED color-level 0A=9c 0C=55 0D=08 52=b2 (want b2) 54=20 C4=80
OLED probe complete, reset held
"""
START = "".join(f"OLED starts in {i}\n" for i in range(10, 0, -1)) + HEADER + """OLED before-on 0A=98 0C=55 0D=00 52=00 (want 00) 54=20 C4=80
OLED display-on 0A=9c 0C=55 0D=00 52={level} (want {level}) 54=20 C4=80
"""
PULSE = START.format(level="26") + """OLED LOOK NOW - dim white for 600 ms
OLED 0D forced=10 normal=00
OLED pulse complete, reset held
"""
COLORS = START.format(level="b2") + """OLED LOOK NOW - red patch, red, green, blue, white
OLED color f800
OLED color 07e0
OLED color 001f
OLED color ffff
OLED color 0000
OLED colors complete, reset held
"""


class RobotReplay(unittest.TestCase):
    def replay(self, tag, response, answers=(), failures=0, skipped=False):
        console = StringIO()
        data = bytearray()
        delays = []
        dark_scope = tag in ("scope-enable", "scope-1v8", "scope-source")

        def respond(cmd):
            if cmd != b"\r":
                self.assertEqual(delays, [1] * 10 if dark_scope else [])
                data.extend(response.replace("\n", "\r\r\n").encode())
            data.extend(b"msh />")

        def read(size):
            chunk = data[:size]
            del data[:size]
            return bytes(chunk)

        with patch("OledConsole.sleep", side_effect=delays.append), patch("serial.Serial") as port, patch("sys.stdin.isatty", return_value=True), \
                patch("builtins.input", side_effect=answers), patch("robot.api.logger.console"):
            uart = port.return_value
            uart.write.side_effect = respond
            uart.in_waiting = 17
            uart.read.side_effect = read
            rc = robot.run("oled.robot", include=tag, stdout=console, stderr=console,
                           output="NONE", log="NONE", report="NONE")
            self.assertEqual(rc, failures, console.getvalue())
            self.assertEqual(" | SKIP |" in console.getvalue(), skipped, console.getvalue())
            mode = "probe" if dark_scope or tag == "dark" else tag
            if tag in ("scope-vbat", "scope-vdd33"):
                mode = "pulse"
            expected = [b"\r"] if skipped else [b"\r", f"oled {mode}\r".encode()]
            self.assertEqual([c.args[0] for c in uart.write.call_args_list], expected)
            self.assertEqual(delays, [1] * 10 if dark_scope and not skipped else [])
            uart.close.assert_called_once()

    def test_dark(self):
        self.replay("dark", PROBE)

    def test_corrupt_line_and_bad_register(self):
        self.replay("dark", PROBE.replace("quad=7f00ff7f", "qOLED").replace("52=b2", "52=00"), failures=2)

    def test_out_of_order_registers(self):
        rows = PROBE.splitlines(keepends=True)
        rows[-2], rows[-3] = rows[-3], rows[-2]
        self.replay("dark", "".join(rows), failures=1)

    def test_wrong_sample_even_with_match_label(self):
        self.replay("dark", PROBE.replace("quad=55ff007f", "quad=5500007f"), failures=1)

    def test_timeout_marker(self):
        self.replay("dark", PROBE.replace("complete", "TIMEOUT"), failures=4)

    def test_declined_countdown_sends_no_test(self):
        self.replay("pulse", PULSE, ["no"], skipped=True)

    def test_unseen_pulse_fails(self):
        self.replay("pulse", PULSE, ["START", "no"], failures=1)

    def test_visible_results(self):
        self.replay("pulse", PULSE, ["START", "YES"])
        self.replay("colors", COLORS, ["START", "YES"])

    def test_wrong_color_order(self):
        self.replay("colors", COLORS.replace("color f800", "color 001f"), ["START", "YES"], failures=1)

    def test_manual_scope_captures(self):
        self.replay("scope-enable", PROBE, ["START", "1.8 1.79 1.81", "YES"])
        self.replay("scope-vbat", PULSE, ["START", "3.7", "1.8 3.65 3.72", "YES"])
        self.replay("scope-vdd33", PULSE, ["START", "1.8 3.28 3.32", "YES"])

    def test_logic_supply_captures(self):
        for tag in ("scope-1v8", "scope-source"):
            self.replay(tag, PROBE, ["START", "1.8 1.79 1.81", "YES"])
            self.replay(tag, PROBE, ["START", "1.8 1.5 1.8", "300 mV dip"], failures=1)

    def test_unarmed_scope_sends_no_test(self):
        self.replay("scope-vbat", PULSE, [""], skipped=True)
        self.replay("scope-enable", PROBE, [""], skipped=True)

    def test_missing_trigger(self):
        self.replay("scope-enable", PROBE, ["START", "MISS"], failures=1)

    def test_rail_dip(self):
        self.replay("scope-vdd33", PULSE, ["START", "1.8 3.1 3.3", "YES"], failures=1)

    def test_missing_enable(self):
        self.replay("scope-enable", PROBE, ["START", "1.8 0 0", "stayed low"], failures=1)


if __name__ == "__main__":
    # oled_offline.robot feeds the actual native firmware transcript through
    # a separate Robot process so the live suite never opens a physical UART.
    tag, expected, *answers = sys.argv[1:]
    RobotReplay().replay(tag, sys.stdin.read(), answers,
                         failures=int(expected == "FAIL"), skipped=expected == "SKIP")
