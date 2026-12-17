import time
import serial
from robot.api.deco import keyword


class FinSHSerial:
    ROBOT_LIBRARY_SCOPE = "SUITE"

    PROMPT = b"msh />"

    def __init__(self):
        self.ser = None

    @keyword
    def connect_finsh(self, port, baudrate=1000000, timeout=5):
        self.ser = serial.Serial(
            port=port,
            baudrate=int(baudrate),
            timeout=0.05,
            write_timeout=2,
        )

        self._synchronize(float(timeout))

    def _read_until(self, marker, timeout):
        deadline = time.monotonic() + timeout
        data = bytearray()

        while time.monotonic() < deadline:
            chunk = self.ser.read(self.ser.in_waiting or 1)

            if chunk:
                data.extend(chunk)

                if marker in data:
                    return bytes(data)

        raise TimeoutError(
            f"Timed out waiting for {marker!r}.\n"
            f"Received: {data.decode('utf-8', errors='replace')}"
        )

    def _synchronize(self, timeout):
        self.ser.reset_input_buffer()

        # Request a fresh prompt.
        self.ser.write(b"\r")
        self.ser.flush()

        self._read_until(self.PROMPT, timeout)

        # Allow any remaining UART bytes to arrive.
        time.sleep(0.1)

        self.ser.reset_input_buffer()

    @keyword
    def send_finsh_command(self, command, timeout=5):
        if self.ser is None or not self.ser.is_open:
            raise RuntimeError("FinSH serial port is not connected")

        timeout = float(timeout)

        # Synchronize with the shell before sending a command.
        self._synchronize(timeout)

        # Send the command.
        self.ser.write(command.encode("utf-8") + b"\r")
        self.ser.flush()

        # FinSH does not echo the command, so wait for the prompt.
        response = self._read_until(self.PROMPT, timeout)

        output = response.decode("utf-8", errors="replace")

        if "command not found" in output.lower():
            raise AssertionError(
                f"FinSH command not found: {command}\n{output}"
            )

        return output

    @keyword
    def disconnect_finsh(self):
        if self.ser and self.ser.is_open:
            self.ser.close()
