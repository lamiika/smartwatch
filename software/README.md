# README summary for software documentation

## Platform

* MCU: Sifli SF32LB525 UC6

## I2C Devices

* PPG MAX30101EFD+T
* Barometer BMP581
* Magnetometer BMM350
* IMU LSM6DSV

## UART Devices

* GNSS MAX-M10M-20B, PA28 RX, PA26 TX

## Other Devices

* Timepulse, pin PA27

## Install SDK

The SDK installation commands are described within the `Makefile`. Simply run the command `make` on a Debian based distribution for installation.

More about the installation process can be found from [here](https://docs.sifli.com/projects/sdk/latest/en/sf32lb52x/quickstart/install/script/unix.html).

The "getting started" documentation can be found from [here](https://github.com/OpenSiFli/SiFli-SDK/blob/main/README_EN.md).

## Build commands

Note that you'll have to be within the `project` directory to use these commands.

The flash script will be generated with `project/<board>/uart_download.sh` file.
The flash script uses the `sftool` for firmware uploads.

### Build firmware

```bash
scons --board=sf32lb52-custom -j8

```

### Configure menuconfig

```bash
scons --board=sf32lb52-custom --menuconfig
```

Use `/` inside the editor for searching keywords.

### Build local binary (Windows only)

```bash
scons --board=pc -j8
```

## Speaker diagnostic

From `dev-board/software`, run `make podman-main-build` and
`make podman-main-speaker-check` for the full application. FinSH provides
`speaker status`, `speaker dac`, and `speaker tone`. Audio starts only on request.
The [speaker instructions](docs/speaker.md) cover the main and isolated builds,
the 300 Hz output filter and the guided Robot listening test.

## IMU bring-up plan

### Hardware results

The IMU profile exposes `imu probe` through the existing RT-Thread FinSH
console. Each call reads one byte from U2 on `i2c1`. There are no sensor
configuration writes, bus scans or shift-register changes during the probe.
On 2026-12-15 the board passed both live Robot Framework cases after flashing
the IMU profile. FinSH `help` listed `imu`, and two consecutive reads returned
`0x70` with prompt recovery.

On 2026-12-17 the six-axis build passed all 16 offline Robot checks. After
flashing, both live identity checks and the stationary sampling test passed.
FinSH returned one reading, 50 streamed rows, then another single reading.
The stream ran from `t_ms=45433` to `50333`, with all 49 intervals at
100 ms. Acceleration magnitude ranged from 997 to 1,012 mg and peak angular
speed was 599 mdps. The board returned to the prompt after each command.

The first guided flip on 2026-12-17 captured all 100 rows at 100 ms
intervals. The operator reported flipping the board and holding it still.
Z acceleration reversed sign and the gyro registered rotation. The test
failed the final stillness check with a peak of 55.692 °/s in the last
1.5 seconds, above the 10 °/s limit. The revised test gives the operator
ten seconds to turn the board and additional time for it to settle.

**The second guided flip passed on 2026-12-17.** The operator reported
turning the board over and holding it as still as possible with shaky hands.
Robot captured two 100-row streams. All intervals within each stream were
100 ms, with 162 ms between the last row of the first command and the
first row of the second. Mean Z acceleration reversed from +1,003 mg to
−1,000 mg. Angular speed peaked at 199.236 °/s during the turn. The first
and last 15 samples peaked at 0.544 and 1.226 °/s respectively, both below
the unchanged 10 °/s limit. This verifies gravity reversal, rotation
response and settling for this flip.

**Six-position calibration passed on 2026-12-17.** Robot accepted 300
readings on this board, using 240 to fit the coefficients and reserving
60 for validation. Across the six held-out pose means, the largest
acceleration magnitude error was 0.297 mg and the largest residual
angular speed was 0.265 °/s. See [the calibration record](#six-position-calibration).

**Calibrated firmware verification.** The IMU image passed 21 offline Robot
checks. Replaying all 300 archived samples through the C driver reproduced
the raw readings and the expected integer corrections on all six axes.
The clean and incremental builds generated identical calibration constants.

[Display hardware tests](docs/display_bringup.md) remain paused.

Run from `dev-board/software` using the existing Podman image. As with the
OLED build, use a scratch copy if the SDK contains local board edits.

| Command | Purpose |
| --- | --- |
| `make podman-imu-build` | Build [imu.conf](src/rtt/project/imu.conf) in `src/rtt/build_imu/`, separate from the display project. |
| `make podman-imu-check` | Run offline [Robot tests](robots/imu.robot) against the generated profile, link map, binaries and the actual C command compiled with a simulated I²C bus. |
| `make podman-imu-flash` | **Only after flash approval**, download the matching IMU image, bootloader and flash table from `src/rtt/build_imu/build_sf32lb52-custom_hcpu/`. The original `podman-flash` uses the other project. |
| `make podman-imu-probe` | With Minicom closed, let Robot check `help`, two fresh successful probes and prompt recovery. No flashing. |
| `make podman-imu-samples` | With the board still, check identity, corrected samples, raw streaming and the archived correction on a paired reading. |
| `make podman-imu-motion` | With an operator present, capture two 100-row streams and check gravity reversal, rotation and settling. |
| `make podman-imu-calibrate` | Capture six stationary orientations to estimate accelerometer bias and gain and gyro zero-rate bias in sensor axes. |
| `make podman-minicom` | Open the shell manually on UART1 at the Makefile rate of 1,000,000 baud. |

The MCP2221 enumerated as `/dev/ttyACM1` for the verified run. Pass
`SERIAL_PORT=/dev/ttyACM1` to the flash, probe, samples and console targets.
Use the current device path if it changes after reconnecting. To see the
readings manually, open `make podman-minicom SERIAL_PORT=/dev/ttyACM1`
and enter the commands at the `msh />` prompt.

#### Observed shell output before applying calibration

```text
msh />imu probe
IMU OK i2c1 0x6a WHO_AM_I=0x70
msh />imu read
IMU t_ms=45265 ax_mg=70 ay_mg=-49 az_mg=1001 gx_mdps=-53 gy_mdps=114 gz_mdps=-140
msh />
```

A missing bus, a failed read and an unexpected ID have distinct errors.
Stop on any of them. Record the full response in the Robot report before
investigating. Reports go to `robots/logs/imu-offline/` and
`robots/logs/imu-live/`.

### Implementation and references

- The isolated build keeps the UART1 console pacing from `main.c`, enables
  I²C1 and omits the other application drivers. PA0 holds the display in reset
  and PA9 stays untouched. `make podman-build` retains the OLED overlay.
- The [pin guide](docs/pin_guide.md) identifies PA29 SCL and PA30 SDA. JP7
  bypasses unpopulated U20, so R11 and R12 are independent of Q1. INT1
  (PA39) is unused. The normal application also validates U2 through
  [the same driver](src/rtt/src/drv_imu.c) when building its cached
  `sensors_status` mask.
- The fitted part is LSM6DSV. CS is high and SA0 is grounded. See the
  [datasheet](docs/datasheets/lsm6dsv.pdf) pp. 20 and 61 and
  [AN5922](docs/datasheets/DM00945663.pdf) §5.7 p. 62. The probe allows for
  the 30 ms boot window on rapid power cycles. The SiFli BSP sets the I²C
  transfer timeout at initialization.
- [ST's polling example](https://github.com/STMicroelectronics/STMems_Standard_C_drivers/blob/master/lsm6dsv_STdC/examples/lsm6dsv_read_data_polling.c)
  checks identity before configuring the sensor. The
  [ST register driver](https://github.com/STMicroelectronics/lsm6dsv-pid)
  reads `WHO_AM_I` at `0x0F` and expects `0x70`. SiFli's `rt_i2c_mem_read`
  takes the **7-bit address 0x6A** and an 8-bit register address. The HAL
  supplies the direction bit. ST's `0xD5` is the on-wire read address.

### Six-axis readings in FinSH

| Shell command | Behavior |
| --- | --- |
| `imu probe` | Read and validate U2's identity without changing sensor configuration. |
| `imu cal` | Show the calibration session compiled into the image and the default output mode. No I²C access. |
| `imu read` | Print one corrected reading, then power down both channels. |
| `imu stream 50` | Print 50 corrected readings over about five seconds. Accepts a decimal count from 1 to 100. |
| `imu read raw` or `imu stream 50 raw` | Return the original uncorrected mg and mdps values, labeled `IMU RAW`. |
| `imu read both` | Print the raw row followed by the corrected row from the same burst, with matching timestamps. |

Each row gives the board timestamp `t_ms` in milliseconds, acceleration
`ax_mg`, `ay_mg`, `az_mg` in thousandths of g and angular rates `gx_mdps`,
`gy_mdps`, `gz_mdps` in thousandths of a degree per second. The timestamp
wraps at 2³² ms. Values use U2's axes without remapping. The standard
`IMU t_ms=...` rows already include calibration. Use `IMU RAW` rows for
external calibration or comparisons.

The [driver](src/rtt/src/drv_imu.c) checks the ID and configures the IMU
once per sampling command. Both channels run at 60 Hz. The shell reads at
10 Hz, accounting for UART transmission time. Invalid arguments return
usage before any I²C access. After configuration begins, the command always
attempts to power down both channels and verifies the register values.
An `IMU ERROR` terminates the operation. A failed shutdown means the sensor
may still be active. The normal application's RT-Thread sensor callbacks
remain stubs.

### Six-position calibration

The [coefficients and validation results](docs/imu/20261217T104717203102Z/calibration.json)
and [raw and corrected samples](docs/imu/20261217T104717203102Z/samples.csv)
belong to U2 on the board tested on 2026-12-17, with ±2 g and ±250 °/s
ranges. USB disconnected between some poses and Robot resumed from saved
captures. The board clock restarted, so use `t_ms` within each pose.

| Sensor axis | Accelerometer bias (mg) | Gain multiplier | Gyro zero-rate bias (mdps) |
| --- | ---: | ---: | ---: |
| X | +0.350 | 1.001446 | −49.313 |
| Y | +9.983 | 0.998928 | +72.371 |
| Z | +4.245 | 0.997595 | −147.829 |

#### Rebuilding and recovering this board's calibration

The normal hardware and IMU builds use the dated JSON selected in
[SConscript](src/rtt/src/SConscript). The [generator](src/rtt/src/generate_imu_calibration.py)
creates `imu_board_calibration.h` in the build output. The constants are
part of the application image and survive resets. A clean build recreates
them without Robot logs or another six-position capture. After flashing,
`imu cal` should return `IMU calibration=20261217T104717203102Z default=corrected`.
The hardware ID alone cannot distinguish another board with the same IMU.
Use that board's own record before deploying to it.

The full-precision record and samples are in local Git commit `761b7e9`.
If the directory is lost, recover it from `dev-board/software` with
`git restore --source=761b7e9 -- docs/imu/20261217T104717203102Z`.
Keep future sessions in separate directories. Recording a new calibration
does not replace this selection.

#### Measuring another calibration

Run `make podman-imu-calibrate SERIAL_PORT=/dev/ttyACM1` with Minicom closed.
Rest the board on nonconductive supports, keeping pressure off the display
and connectors. Leave slack in the USB cable. Use each broad face and each
of the four edges in turn. A square block can support the board vertically.
For each position, let go, wait for the board to settle and type `READY`.
Keep it stationary for five seconds. Robot identifies the dominant signed
axis, so order is optional. Retry rejected poses or enter `STOP` to end early.

If USB disconnects, check the current port under `/dev/serial/by-id/`.
Restart the same target with the updated `SERIAL_PORT` and append
`CALIBRATION_SESSION=<timestamp>` using the directory name printed when
the session began. Only resume with the same physical board and setup.
Robot rechecks the ID and reloads the accepted poses before prompting.

[The calibration keywords](robots/ImuCalibration.py) use `imu stream 50 raw`
and reject rows without the raw marker. They save 50 timestamped
rows per accepted pose in a new UTC directory under
`robots/logs/imu-calibrate/`. The fit uses the first 40 readings per pose.
It scales the three acceleration components so that the corrected vector
has magnitude 1,000 mg in all six mean orientations, allowing small tilts.
The gyro bias is the mean stationary rate for each axis. The final ten
readings in each pose are held out. Their corrected mean must be within
10 mg of 1 g in magnitude and within 1 °/s of zero angular speed.
These are project checks for repeatability at the capture temperature.

On success, `calibration.json` contains arrays in X, Y, Z order. The
firmware applies `(raw_mg - accel_bias_mg) * accel_gain` and
`raw_mdps - gyro_bias_mdps` once per axis to the same integer units used
for fitting. It rounds corrected results to the nearest integer, with ties
away from zero. The sensor's own offset correction stays disabled.
See [AN5922 §§4.5–4.6](docs/datasheets/DM00945663.pdf) and the
[LSM6DSV mechanical characteristics](docs/datasheets/lsm6dsv.pdf) p. 11.
Static gravity cannot establish gyro gain. Cross-axis alignment and
temperature compensation are outside this fit.

### First sample and timing

Use the [LSM6DSV datasheet](docs/datasheets/lsm6dsv.pdf) pp. 11, 62–69 and
74–78, and [ST AN5922](docs/datasheets/DM00945663.pdf) pp. 27, 33, 37–40 and 62.
Both sampling commands use the same startup sequence.

1. After a successful ID check, establish power-down on both channels and
   configure block data update and address auto-increment in `CTRL3`. Select
   ±2 g in `CTRL8` and explicitly set `CTRL6.FS_G` to `0001` for ±250 °/s.
   The gyro reset default is ±125 °/s. Keep accelerometer LPF2 and high-pass
   filtering and gyro LPF1 disabled. Select high-performance mode at 60 Hz
   on both channels (`CTRL1` and `CTRL2`, ODR field `0101`). Read back the
   relevant fields before accepting data.
2. Allow 70 ms for gyro startup. Discard three successive fresh gyro samples
   and at least the first accelerometer sample per AN5922 tables 19, 23 and
   24. Poll both data-ready bits in `STATUS_REG` (`0x1E`) with a
   100 ms polling deadline per sample, including during warm-up. The BSP's
   per-transfer timeout applies separately. Drain any pending data before
   counting new samples. Repeat warm-up only when restarting the sensors.
3. Read exactly 12 bytes from `0x22` through `0x2D` in one burst. Decode
   signed 16-bit little-endian gyro XYZ followed by accelerometer XYZ.
   Block data update protects each byte pair. It does not guarantee simultaneous
   sampling of all six axes. Timestamp the read and scale by 8.75 mdps/count
   and 0.061 mg/count respectively using rounded integer arithmetic.

### Robot Framework checks for sampling

After an approved flash, close Minicom and use the same `SERIAL_PORT` for
each Make target. Keep the board still for `make podman-imu-samples`.
The separate `make podman-imu-motion` target waits for the operator to type
`START`. Hold the board flat. At the prompt after 20 samples, take up to
ten seconds to turn it upside down. Hold it still until capture ends, about
20 seconds after starting. Robot checks the cadence separately for each
100-row stream. It logs the restart interval between commands and rejects
overlapping timestamps or a gap longer than one second.
Record what happened at the final prompt. Robot saves the raw responses
and timestamps under `robots/logs/imu-samples/` and `robots/logs/imu-motion/`.

The following are bring-up tolerances. The stationary test accepts
800–1,200 mg total acceleration and up to 10,000 mdps total angular speed.
Stream intervals must be 75–125 ms with a 95–105 ms mean. The flip check
requires opposite signs on the initial dominant axis with at least 500 mg
at each end, a peak of at least 20,000 mdps during motion and stationary
readings in the first and last 15 samples.

| Stage | Pass condition |
| --- | --- |
| Offline build and driver | The IMU profile includes FinSH, UART1 and I²C1. With simulated I²C, a wrong ID prevents writes. Short reads, stalled data-ready flags and invalid counts return errors. No IMU command changes the shift register. |
| Offline conversion | Feed the actual decoder the synthetic bytes `FC FF 00 00 04 00 E8 03 18 FC 80 3E`. Expect raw gyro `(-35, 0, 35)` mdps and raw acceleration `(61, -61, 976)` mg. |
| Firmware calibration | Replay the saved six positions in raw and corrected modes. Check each corrected axis against the archived fit and verify the image contains the selected session ID. |
| First board session | After approval to flash, close Minicom and let Robot own the Makefile serial port. Check `help`, two fresh successful `imu probe` calls and prompt recovery. Stop here on an unexpected ID. |
| Stationary board | Check `imu read` and `imu stream 50` for six fields, increasing timestamps, exactly 50 stream rows, return to `msh />` and a successful follow-up read. Expect acceleration magnitude near 1,000 mg and angular rate near zero. |
| Guided motion | Wait for the operator to start a capture, then prompt a flip and rotation. Verify the dominant gravity component changes sign, the gyro responds during rotation and readings settle again. Save raw lines, timing and operator observations in the Robot report. |

## CO5300 display test

**Light emission is still unverified.** The last live white pulse produced no
visible light. The first `minimal` run stopped before the pulse because
brightness read back as zero. Rebuild and flash the revised diagnostic with
approval before running the three minimal tests below.
Shineworld confirmed that 1.8 V is sufficient for VCI_EN on pin 2. Keep the
wiring unchanged. See the [display handoff](docs/display_bringup.md).

The custom board selects the 466 × 466 CO5300 in `Kconfig.board`. The board
configuration disables the SDK's built-in panel preset. Run
`make podman-oled-config` after a build to verify the generated `rtconfig.h`
without connecting hardware.

Run `make podman-build` from `dev-board/software`. The custom HCPU project
builds the display test and generates `uart_download.sh` in
`src/rtt/project/build_sf32lb52-custom_hcpu/`. The board needs to be connected
for UART download and visual verification.

The diagnostic keeps the panel in reset at boot. Run `make podman-minicom`
from `dev-board/software` to reach the RT-Thread shell at 1,000,000 baud.
The same command can be run again without rebooting.

| Shell command | Expected behavior |
| --- | --- |
| `oled probe` | Keeps the screen dark. Compares single-line reference writes with full quad frames, then checks the power, format, display mode, brightness, control and SPI registers under forced black. |
| `oled pulse` | Counts down ten seconds, then requests one 600 ms white pulse at 15% brightness using the CO5300's built-in all-pixels-on mode. |
| `oled colors` | Counts down ten seconds, then draws a small red patch followed by full-screen red, green, blue and white at 70%. Each is held for 350 ms before the next image. The final frame is black. |

Wait for the observer to confirm readiness before starting a visible test.
The pulse bypasses pixel memory. If it is visible but the colors are missing,
inspect the pixel transfers. If both are dark, check the panel power and
initialization. A serial completion message alone cannot confirm light output.

The dark probe compares the low 24 bits of a four-byte center sample, following
the SDK's CO5300 pixel reader. Red and green gave the same sample on this board.
Confirm color order visually. During scanning, `0A=9c`, `0C=55`, `54=20`
and `C4=80` were observed, with `0D=08` for forced black and `52=26` or
`52=b2` for 15% or 70% respectively.

The original pulse and color commands use the SiFli LCDC HAL to write an
initial black image, enable scanning and then set brightness. They use
12 MHz writes, 2 MHz reads and no TE synchronization. PA0 drives reset, PA1 drives `VCI_EN`,
and the bypassed PA9 stays untouched. Normal shutdown sets brightness to
zero, sends display-off and sleep-in, waits 120 ms and holds reset low.
An RT-Thread hard timer asserts reset after 1.8 seconds for white pulse
and TE tests or 6 seconds for the other tests if tick interrupts are running. The deadline
starts after the countdown. HAL assertions also assert reset.

### Robot Framework display tests

Run from `dev-board/software` with the diagnostic firmware already on the board.
Close any other serial console first. These targets use the existing Podman image,
SDK pySerial and the Makefile's serial settings. They never build or flash firmware.

| Command | What it checks |
| --- | --- |
| `make podman-oled` | Runs one dark probe shared by four tests for ID, SPI state, pixel memory, power transitions and brightness. |
| `make podman-oled-pulse` | Checks the countdown, 15% brightness and the transition from forced white back to normal. Requires visual confirmation. |
| `make podman-oled-colors` | Checks the countdown, 70% brightness and RGB565 frame order through black. Requires visual confirmation. |
| `make podman-oled-config` | Verifies the 466 × 466 CO5300 selection in the latest normal or diagnostic build. No board required. |
| `make podman-oled-check` | Runs the UART regression checks and compiles the diagnostic against a simulated LCDC. Robot checks the transactions and replays the output with simulated observer input. No board required. |

#### Six isolation tests

Run one target at a time in this order. The SPI frequencies refer to the
display bus. UART stays at the Makefile rate of 1,000,000 baud.

| Robot target | FinSH command | Expected observation |
| --- | --- | --- |
| `make podman-oled-minimal` | `oled minimal` | A dim white flash, then black. Mode 0, 12 MHz writes and 2 MHz reads. Display On precedes the 15% brightness request. No frame transfers. |
| `make podman-oled-minimal-slow` | `oled minimal-slow` | Same flash in mode 0 at 1 MHz for reads and writes. |
| `make podman-oled-minimal-mode3` | `oled minimal-mode3` | Same flash at 1 MHz with CPOL and CPHA both set to 1. |
| `make podman-oled-te` | `oled te` | Display stays black. Measure the TE pulse period on the scope as described below. |
| `make podman-oled-single` | `oled single` | A red 64 × 64 square on black near the center, then black. Pixel bytes travel on IO0. |
| `make podman-oled-quad` | `oled quad` | The same square with the red payload on IO0–3. |

All three minimal tests force black before Display On. They require
`0A=9c`, `0D=08` and `52=26` before requesting white. The expected
transition is `0D forced=10 black=08`. The panel stays in forced black
until shutdown so old frame contents remain hidden.

All six wait for `START` in Robot and count down ten seconds in firmware.
Direct FinSH commands start the countdown immediately. The visible tests
request 15% brightness for about 600 ms. **For the square tests keep watching
for about four seconds after the countdown.** Both clear RAM to black on
IO0 with the display off before writing the square at 1 MHz in mode 0.
Watch for the `OLED LOOK NOW` cue. A serial success alone cannot pass a visual test.

The targets mount Robot Framework 7.5.1 read-only from the local uv wheel cache.
For another existing Robot Framework 7 installation, set `ROBOT_PATH` to the
absolute path of the directory containing the `robot/` package.
The OLED suite uses `robots/oled.robot` independently of the older board smoke suite.

For each visual test, type `START` only when ready to watch. The firmware counts
down once. Type `YES` only if you saw the expected pattern and the screen cleared.
Declining to start skips the test. A missing or incorrect pattern fails it.
Robot saves `report.html`, `log.html` and `output.xml` in
`robots/logs/<tag>/`, for example `robots/logs/minimal-slow/` or `robots/logs/te/`.
A truncated UART response fails the affected checks even when the last line
reports completion. A dark pass leaves visible output unverified.

#### Standalone two-channel oscilloscope

Robot controls the board over UART. Read the scope manually. With power off,
secure both probe grounds to board GND and keep CH1 on RESET (R57 pad 1).
The pads are tiny. Use an accessible point on the same net if necessary.
Move CH2 between runs with power off. Check probe placement before powering up.

For **`make podman-oled-te`**, put CH2 on **R26 pad 1** (DS1 pin 13,
panel side of U13). Use DC coupling, matched 10× probes, 200 ms/div and
20% pretrigger. Arm a single acquisition on CH1 rising through 0.9 V,
then type `START`. The firmware enables vertical blanking pulses for 600 ms
while holding the display black. Zoom in and measure the interval between
rising edges of CH2. Confirm at least two full periods. At 60 Hz the interval
would be about 16.7 ms. Enter the **measured** period in milliseconds,
`NO` for no pulses, or `MISS` for no trigger. Robot records the result
and checks the TE enable and mode bits in register `0E`. A pulse train
supports active frame timing but cannot establish light emission.

| Run in order | CH2 | Expected observation |
| --- | --- | --- |
| `make podman-oled-scope-enable` | VCI_EN, R56 pad 1 | Near 1.8 V before RESET rises and while high. Dark probe. |
| `make podman-oled-scope-1v8` | 1V8_circuit, R57 pad 2 | Display level shifter supply during the dark probe. Check for dips. |
| `make podman-oled-scope-source` | +1V8, C10 pad 1 | Compare the regulator rail with the previous capture using the same ground and timebase. JP1, if bridged, ties the two rails together. |
| `make podman-oled-scope-vbat` | VBAT, C40 pad 1 | Around 3.7 V during the white pulse. |
| `make podman-oled-scope-vdd33` | VDD33, C37 pad 1 | Around 3.3 V during a second white pulse. |

Set both channels to DC, 10× at probe and scope, 500 mV/div for logic and
1 V/div for supplies. Use 200 ms/div, 20% pretrigger and single acquisition
on CH1 rising through 0.9 V. Arm after boot. Type `START` when armed or press
Enter to skip. After `START`, Robot counts down ten seconds before sending the dark probe.
RESET should rise shortly after the command reaches the board. Each supply
run uses the firmware's own ten-second countdown before requesting 600 ms
of white at 15% brightness.

Enter RESET high, CH2 minimum and CH2 maximum in volts separated by spaces
while evaluating the interval with RESET high. Enter `MISS` for no capture.
Type `YES` only if the waveform matches the prompt, otherwise describe the
deviation. Robot logs the readings in `robots/logs/scope-*/`. Check the trace
and scope accuracy before diagnosing a rail outside the GLO132-D-M2003
reference ranges (VBAT 3.4–5.5 V, p. 8, VCI 3.25–3.35 V, p. 7).
The enable check uses the observed idle level as a reference. These captures
cannot establish internal panel voltages, cold power sequencing or visible output.

## Dev boards

See [SF32LB52-DevKit-LCD](https://wiki.sifli.com/en/board/sf32lb52x/SF32LB52-DevKit-LCD.html).

The list of supported boards can be found from [here](https://docs.sifli.com/projects/sdk/latest/en/sf32lb52x/supported_boards/index.html).
