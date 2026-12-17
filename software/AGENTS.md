# Embedded firmware development instructions

## Project

This project implements firmware for a custom embedded development board.

Working directory for software is under dev-board/software/

The current priority is reading the IMU over the existing RT-Thread FinSH shell.
The module manufacturer confirmed 1.8 V is sufficient for VCI_EN. Keep the
existing wiring. See the [display handoff and follow-up checks](docs/display_bringup.md).
Keep unrelated peripherals inactive during IMU bring-up.

## Hardware documentation

- `dev-board/software/docs/pin_guide.md`: Board-specific pin assignments.
- `dev-board/software/docs/datasheets/`: Component datasheets and MCU reference manuals.
- `dev-board/software/docs/schematics/`: Hardware schematics.
- `dev-board/software/docs/board_overview.md`: Board architecture and development environment.

Always consult the relevant documentation before implementing hardware drivers.

## Hardware rules

- Never invent pin assignments, register addresses, command values or initialization sequences.
- Verify pin multiplexing against the MCU documentation.
- Verify voltage requirements, signal polarity, power sequencing and timing requirements.
- Do not silently resolve conflicting documentation.
- Report missing hardware information before making assumptions that could damage the board.
- Do not initialize unrelated peripherals.

## Driver development

- Separate board-specific GPIO configuration from device driver logic.
- Prefer the existing MCU SDK and HAL over unnecessary custom register-level implementations.
- Use named constants for registers, commands and timing parameters.
- Reference the datasheet filename, section and page for non-obvious hardware behavior.
- Keep hardware initialization explicit.
- Implement error handling and communication timeouts.
- Avoid unnecessary dependencies.

## Development workflow

1. Read the relevant hardware documentation.
2. Inspect the existing firmware and SDK examples.
3. Identify missing information.
4. Propose an implementation plan.
5. Implement small, independently testable changes.
6. Compile and check for warnings.
7. Document hardware verification steps.
8. Use podman container to build firmware (see Makefile commands)

### Verified firmware build

Run from `dev-board/software/` using the existing local `sf32lb52-dev` Podman image.

```bash
make podman-build
```

The target starts a temporary container, mounts this directory at `/workspace`, and activates the mounted SiFli SDK in offline mode. It refreshes the SDK's `sf32lb52-custom*` board copies from `customer/boards/`, then runs `scons --board=sf32lb52-custom -j8` in `src/rtt/project/`. Use a scratch copy of the software directory to preserve local edits to the SDK board copies.

A clean build completed with SiFli SDK 2.4 (`v2.4.6-32-gdf1ae2ac1`), Arm GNU Toolchain 14.2.1, and SCons 4.11.1. Check `log.txt` for `scons: done building targets.` and confirm that `src/rtt/project/build_sf32lb52-custom_hcpu/` contains fresh `main.bin`, `bootloader/bootloader.bin`, and `ftab/ftab.bin`. The Makefile uses Bash `pipefail` so SCons errors propagate through `tee`.

For normal and display diagnostic builds, run `make podman-oled-config` to verify the 466 × 466 CO5300 selection. Only the display diagnostic should enable `APP_CO5300_DISPLAY_TEST`. The flash target uses the existing output in the directory where Make runs. Keep the application and flash table from the same verified build. Use the Makefile UART rate of 1,000,000 baud.

The display diagnostic boots with PA0 holding the display in reset. `oled probe` checks panel state and pixel memory while the screen stays dark. Wait for the observer to confirm readiness before starting the ten-second countdown with `oled pulse` or `oled colors`. See the README for expected output and blanking behavior.

## Safety and verification

- Implement every new test as a Robot Framework test. Run board tests through the Podman Makefile targets. Use Python for supporting keywords as needed. For standalone instrument measurements, wait for the operator to arm the instrument and record the actual observations in the Robot report.
- Do not flash firmware onto hardware without user approval.
- Do not modify debugger configuration, bootloaders, security fuses or protection settings without approval.
- Do not claim hardware functionality has been verified unless physically tested.
- Clearly distinguish documented facts, assumptions and observed behavior.

## Current milestone

Follow the [IMU bring-up plan](README.md#imu-bring-up-plan). The assembled
dev board uses an LSM6DSV at U2. JP7 bypasses the unpopulated U20 load switch,
so I²C1 accesses should leave Q1 unchanged. Use `make podman-imu-build` and
`make podman-imu-check` for the isolated IMU profile. Its binaries are under
`src/rtt/build_imu/`. The display-only overlay still uses `make podman-build`.
After flash approval, use the matching `make podman-imu-flash` target.
Verify `WHO_AM_I` with `make podman-imu-probe`, then use
`make podman-imu-samples` for one-shot and bounded six-axis reads on a
stationary board. Run `make podman-imu-motion` only with an operator ready
to flip the board. Pass the current `SERIAL_PORT` to each hardware target.

Preserve the [measured U2 calibration](docs/imu/20261217T104717203102Z/README.md)
and samples, recoverable from local Git commit `761b7e9`. This board's IMU
and normal firmware builds generate constants from the dated JSON in that
directory. Verify the session with `imu cal` and the correction with
`imu read both`. Keep new measurements separate. Always use
`imu stream 50 raw` for calibration to avoid applying the correction twice.
