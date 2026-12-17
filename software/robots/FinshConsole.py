"""Shared FinSH UART transport for Robot Framework board diagnostics."""
import time

import serial
from robot.api import logger
from robot.api.deco import keyword, library


@library(scope="SUITE")
class FinshConsole:
    def __init__(self, port, baud):
        self.port = port
        self.baud = int(baud)
        self.uart = None

    @keyword
    def close_console(self):
        if self.uart:
            self.uart.close()
            self.uart = None

    def _read_prompt(self, timeout, visible=False, on_line=None):
        deadline = time.monotonic() + timeout
        data = bytearray()
        line_start = 0
        while time.monotonic() < deadline:
            chunk = self.uart.read(self.uart.in_waiting or 1)
            if not chunk:
                continue
            data.extend(chunk)
            if visible:
                logger.console(chunk.decode("ascii", "replace"), newline=False)
            if on_line:
                while (end := data.find(b"\n", line_start)) != -1:
                    on_line(data[line_start:end].decode("ascii", "replace").strip())
                    line_start = end + 1
            if data.rstrip().endswith(b"msh />"):
                return data.decode("ascii", "replace").rstrip()[:-6].strip()
        raise AssertionError(f"Timed out waiting for FinSH prompt. Received {bytes(data)!r}")

    def _connect(self):
        if self.uart is None:
            self.uart = serial.Serial(self.port, self.baud, timeout=0.1,
                                      write_timeout=1, exclusive=True)
            self.uart.reset_input_buffer()
            self.uart.write(b"\r")
            self._read_prompt(3)

    @keyword
    def run_shell_command(self, command, timeout=8, on_line=None):
        self._connect()
        self.uart.write((command + "\r").encode("ascii"))
        response = self._read_prompt(timeout, on_line=on_line)
        logger.info(response)
        lines = response.splitlines()
        if lines and lines[0].strip() == command:
            lines = lines[1:]
        return "\n".join(line for line in lines if line.strip())
