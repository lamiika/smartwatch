# GLO132-D-M2003 display bring-up

**Status on 2026-12-17 — panel still dark on the corrected 466 × 466 build.** The SF32LB525
can read the CO5300 ID, change controller state and read back changes in
frame memory. The operator saw no light during the visual tests. The cause
is unresolved. No measurement of the module's internal OLED bias rails is
available.

## Manufacturer reply received on 2026-12-16

The board owner relayed this reply from Shineworld for the GLO132-D-M2003.

> For the GLO132-D-M2003, 1.8V is sufficient for the VCI_EN (Pin 2) input. There is no need to increase it to 3.3V.
>
> As for the display not turning on, this may be related to the hardware connections or initialization and data transmission. We suggest checking the pin connections, verifying that the initialization sequence has been properly executed, and confirming that the display data and format are correct.

**Keep the existing 1.8 V connection.** Leave the trace intact and omit the
3.3 V jumper. The reply covers the nominal high level. It gives no minimum
threshold for the measured 1.693 V excursion, no power-good indication and
no module-specific initialization sequence. The cause of the blank panel
remains open. We can check the connections and existing firmware now.

## Follow-up information still needed from the manufacturer

Please answer for the **GLO132-D-M2003, 466 × 466, 24-pin QSPI module**
as shipped. Identify the applicable FPC, power IC and initialization table
revision, and explain how to match them to the marking on our module.
The most useful next item is the known-good QSPI trace in item 3.

1. **Connector electrical limits.** For pin 2 (`VCI_EN`), give the active
   polarity, guaranteed VIH(min) and VIL(max), recommended drive voltage
   range, absolute maximum, internal bias and whether it may be driven while
   any supply is off. Does 1.693 V still meet the guaranteed high threshold?
   Specify the logic supply and input limits for RESET and QSPI separately,
   and the output levels for SIO1/MISO and TE. Confirm the operating limits
   of VBAT and both VDD33 pins and how VDD33, VCI and IOVCC relate.
2. **Module power and reset timing.** Supply a timing diagram with minimum
   delays and any maximum skew for VBAT, VDD33, VCI_EN, RESET, first command,
   sleep-out, first image, display-on and brightness. Include shutdown,
   minimum off time and restart. Can the rails remain present and VCI_EN
   stay high between tests with RESET held low? If a cold start or enable
   edge is mandatory, specify what must discharge or toggle and for how long.
3. **A known-good first-light sequence.** Supply working QSPI code or an
   ordered byte trace with delays, starting from reset and ending with a
   visible low-brightness pattern and safe blanking. Include any vendor page
   unlocks, panel-specific power, gamma or OTP initialization, SPI RAM enable,
   pixel format, address offsets, TE requirements and brightness/control
   writes. Confirm whether the module ships programmed. In particular, are
   the SiFli driver's `FE/F4/F5`, `35` and `63` writes required? Does
   `ALLPON` (`23`) produce white independently of RAM on this revision?

**Additional diagnostic evidence to request**

- Identify which circuit generates IOVCC, ELVDD and ELVSS. Provide expected
  voltages, startup time, current draw at VBAT/VDD33 in reset, black and
  lit states, and a safe external way to check power-good or faults on the
  assembled module. The internal circuitry is difficult to probe.
- Confirm QSPI mode, command/address/data lane widths, clock limits, byte
  order, read turnaround and dummy cycles. Provide expected raw `RAMRD`
  bytes for RGB565 red, green, blue, white and black, or explain any read
  limitations. A reference capture and expected TE behavior would help
  distinguish a bus problem from a panel power problem.

Record any supplied module revision and reference sequence here. Compare
the timing and byte trace with the diagnostic before trying changes to
module-specific registers or power sequencing.

## Hardware and documentation

The [module datasheet](datasheets/display-GLO132-D-M2003.pdf) V1.0, pp. 4–10,
identifies the panel and connector. Page 5 lists a single 3.3 V value for
VCI_EN under absolute maximum ratings. Page 8 calls it the power IC enable.
The reply above confirms nominal 1.8 V operation. The guaranteed threshold
is still unspecified.
The CO5300's own digital input thresholds do not specify the separate
power IC's enable threshold. Page 8 specifies 3.4–5.5 V for VBAT.
Page 7 lists VCI at 3.25–3.35 V, IOVCC at 1.70–1.95 V and ELVDD/ELVSS
as TBD. Its normal-mode example uses ±3.3 V OLED bias. The connector has
no dedicated IOVCC or OLED bias pins. The board's 1.8 V measurement is at
the translators. It cannot establish the module's internal IOVCC.

| DS1 connection | Board path |
| --- | --- |
| 1 VBAT, 9 and 10 VDD33 | Battery and 3.3 V supplies. The PA9 power gating is bypassed on this board. The 1.8 V, 3.3 V and battery rails remain available. |
| 2 VCI_EN | PA1 → `i_VCI_EN` → U13 (NXS0108) → `VCI_EN_1V8`. Also drives U10 pin 8 (OE). R56 pad 1 is on this net. |
| 12 RESET, 13 TE | PA0 via U13 to active-low RESET at R57 pad 1. TE returns to PA2. |
| 24 CS, 21 CLK, 23/22/18/16 SIO0–3 | PA3, PA4 and PA5–PA8 respectively via U10 (TXB0606). |
| 14 D/C, 20 MTP | Unconnected. MTP is the OTP programming input. |

See the [display schematic](../../hardware/pcb/display.kicad_sch),
[PCB](../../hardware/pcb/test-circuits.kicad_pcb) and [pin guide](pin_guide.md).
Do not drive the shared 1.8 V net directly from PA1. It also connects to
U13 and U10.

### Connection and format review after the reply

The PCB pad nets, [pin mux](../customer/boards/sf32lb52-custom_base/bsp_pinmux.c)
and module pin table on p. 8 agree on the following routes. Use the two
resistors as access points on opposite sides of U10 where fitted. Check
continuity **up to** each translator pin with power removed. Its A and B
ports are active circuitry.

| Signal | MCU | MCU-side resistor | U10 channel | Panel-side resistor | DS1 pin |
| --- | --- | --- | --- | --- | --- |
| CS | PA3 | direct | B1/A1 | direct | 24 |
| CLK | PA4 | R31 | B6/A6 | R46 | 21 |
| SIO0 | PA5 | R30 | B5/A5 | R27 | 23 |
| SIO1 | PA6 | R29 | B4/A4 | R28 | 22 |
| SIO2 | PA7 | R33 | B3/A3 | R34 | 18 |
| SIO3 | PA8 | R32 | B2/A2 | R39 | 16 |

No lane swap is apparent in the design. The assembly and signal integrity
remain unverified. The module calls pin 22 SIO1/MISO and pin 23 SIO0/MOSI/SDA.
The [CO5300 read diagram](datasheets/CO5300.pdf) on p. 28 shows SIO0
turning around after the header. Confirm the active return path with the
vendor or by observing CLK and each line in separate captures.

The SDK's `LCD_Drv_Init` and the diagnostic both request `3A=55`. The
SDK's separate `LCD_SetColorMode` uses `3A=D5` for RGB565. In both bytes
the two format fields are `101` (16 bits per pixel). Bit 7 selects which
field SPI uses (CO5300 pp. 135–136 and 176–177). The live `0C=55` agrees
with the diagnostic. Changing that selector alone would still request
16-bit pixels. Page 24 specifies `32 00 2C 00` for the one-lane header
followed by four-lane RGB565. For the first pixel the expected successive
nibbles on SIO3…SIO0 are `F 8 0 0` for red and `0 7 E 0` for green.
The recorded RAM reads cannot confirm those wire values.

## Firmware state and attempted solutions

- **Geometry corrected.** The SDK built-in panel preset selected an RM69090
  at 368 × 448 alongside the CO5300. The [board configuration](../customer/boards/sf32lb52-custom/hcpu/board.conf)
  now disables that preset. Both builds use the [board's 466 × 466 geometry](../customer/boards/sf32lb52-custom/hcpu/Kconfig.board),
  including the normal driver's fallback. This correction was build-verified.
  The operator saw no white pulse on the corrected diagnostic build.
- **Two distinct paths.** The normal application's `display_test` in
  [main.c](../src/rtt/src/main.c) uses [drv_display.c](../src/rtt/src/drv_display.c),
  drives PA9 and requests full brightness without timed blanking. Do not use
  it for unattended tests. The [HCPU overlay](../src/rtt/project/sf32lb52-custom_hcpu/proj.conf)
  selects `APP_CO5300_DISPLAY_TEST`. [SConscript](../src/rtt/src/SConscript)
  builds [display_test.c](../src/rtt/src/display_test.c) as the application.
  Its `oled` command uses the SiFli LCDC1 HAL directly and refuses an already
  open `lcd` device. The diagnostic leaves PA9 alone.
- **Original QSPI transfers.** The probe, pulse and colors commands request 12 MHz writes,
  2 MHz reads, RGB565, no TE synchronization and blocking 16-row transfers.
  It resets the LCDC layer, uses inclusive windows and sends a one-line
  instruction plus 24-bit address (`00 reg 00`). Instructions are `02`
  for register writes, `03` for reads and `32` with `00 2C 00` for quad
  pixel data. These are software settings. No decoded bus capture is on file.
- **Original startup.** The [board code](../customer/boards/sf32lb52-custom_base/bsp_lcd_tp.c)
  holds RESET low, drives PA1 high, waits 10 ms and configures the LCD pins.
  After releasing RESET it waits 120 ms before the ID read. The diagnostic
  writes `C4=80`, checks it across sleep-out (`11`, 120 ms), then sets
  normal mode (`13`), brightness zero (`51`), `53=20` and `3A=55`.
  Visible tests write black before `DISPON` (`29`), wait 70 ms, set
  brightness and wait another 70 ms. The SDK reference
  `SiFli-SDK/customer/peripherals/co5300/co5300.c` pulses RESET high, low,
  high. It writes the `FE/F4/F5` sequence, returns to page zero, then sets
  `C4=80`, `3A=55`, `35=00`, `53=20`, `63=FF` and the address window
  **before** sleep-out. The diagnostic sets format and control **after**
  sleep-out and omits the vendor sequence, TE and `63=FF`. Ask the vendor
  for the required ordering and panel-specific values before trying them.
- **Bounded exposure.** Normal completion sets brightness to zero, sends
  display-off (`28`), waits 1 ms, sends sleep-in (`10`), waits 120 ms
  and holds RESET low. VCI_EN can remain high. Errors and HAL assertions
  trigger reset. A one-shot RT-Thread timer limits white pulse and TE tests
  to 1.8 s and all other diagnostics to 6 s after the countdown, provided timer interrupts
  run. See [CO5300 V0.00](datasheets/CO5300.pdf), pp. 20–28, 100–101,
  116–117, 131–153, 159–164, 184–188 and 216.

### Six additional diagnostics

The [first-pixels guide](GLO132_CO5300_bringup.pdf), pp. 2–6, suggests
isolating forced white from memory traffic and checking the frame timing
output. The [six Robot targets](../README.md#six-isolation-tests) use a
separate startup path. Keep the existing wiring and the original `oled pulse`
as a comparison. The first build with these commands was flashed on
2026-12-17. Its `minimal` run stopped before sending `23`. With Display On
clear (`0A=98`), brightness read back as `52=00` 70 ms after `51=26`.
The [live report](../robots/logs/display-20261217-174518/minimal/report.html)
records a failed precondition. Whether scanning is required remains open.
The revised order below awaits flashing and a new observation.

- The new path adds 20 ms with RESET low, waits a total of 150 ms after
  release and checks ID. Sleep Out is the first write. After 120 ms it sends
  `FE=00`, `C4=80`, `3A=55`, `36=00`, `53=20` and starts with `51=00`.
  This changes several settings relative to the original pulse. If light
  appears, isolate those changes individually before attributing the result.
- `minimal`, `minimal-slow` and `minimal-mode3` now force black (`22`),
  enable scanning (`29`), verify `0A=9C` and then request `51=26`.
  Only after verifying `52=26` under forced black do they send `23` for
  600 ms. They return directly to forced black with `22` and set brightness
  to zero. Expect `0D=08 → 10 → 08` (CO5300 pp. 137, 151, 153).
  They never address or transfer RAM. Compare the first two to test speed
  (12/2 MHz write/read versus 1/1 MHz) and the last two to test mode 0
  versus mode 3. The LCDC clock settings are checked in software. Confirm
  physical timing separately at the connector.
- `te` forces black, enables scanning and toggles vertical TE with `35 00`
  and `34`. The expected `0E` bit 7 transition is 0 → 1 → 0 with bit 6
  clear while enabled (CO5300 pp. 139, 169–170). Measure CH1 RESET at
  R57.1 and CH2 TE at R26.1 on the module side of U13. A train there
  supports active frame timing. If measured, compare with R59.1 on the
  MCU side in a separate capture to investigate the return path.
- `single` and `quad` both clear the screen over IO0 while the display
  is off. At 1 MHz this takes at least 3.47 s. Each then writes one
  64 × 64 red window at X and Y 200–263, using `02 00 2C 00` and explicit
  `F8 00` byte pairs or `32 00 2C 00` and the LCDC RGB565 layer. Both
  use mode 0, request 15% brightness before Display On and force black
  after approximately 600 ms. A difference implicates the pixel transfer
  path, including the LCDC layer and lane wiring.

The firmware compiled with the Podman Makefile and passed the configuration
check, 15 existing replay checks and ten [offline Robot cases](../robots/oled_offline.robot).
The simulated HAL checks command sequences, pixel buffers and error cleanup.
It cannot establish waveform timing, light emission or real frame timing.

## Results and evidence

| Check | Result and limit |
| --- | --- |
| Podman build and offline Robot checks | Normal and diagnostic builds succeeded in scratch copies. `make podman-oled-config` rejected the old header and passed both corrected headers. All 15 offline regression checks passed. These checks use no panel. |
| Live `make podman-oled` | All four cases passed again on the corrected diagnostic on 2026-12-17. The red/green readback warning remains. |
| `oled colors` | The operator saw no colors, including after increasing the request to 70% (`B2`). The current sequence requests a 32 × 32 red patch, full red, green, blue and white for 350 ms each, then black. |
| `oled pulse` | **Failed visual confirmation on 2026-12-17.** The operator saw no flash. The controller reported display on (`0A=9C`), 15% brightness (`52=26`) and `0D=10 → 00` for the 600 ms forced-white request and return to normal. Firmware then held RESET low. Forced white bypasses frame contents. |

Local Robot reports for the corrected build are in
`robots/logs/display-20261217-171919/{config,dark,pulse}/`. The color sequence
was not repeated in this session.

**Live controller response.** `RDDID` (`04`) returned `0x331100` and
`C4` read `80` both before and after sleep-out. The dark test kept all
pixels forced off while checking brightness. Values below are hexadecimal.

| Phase | 0A power | 0C format | 0D image mode | 52 brightness | 54 control |
| --- | --- | --- | --- | --- | --- |
| Display off | 98 | 55 | 00 | 00 | 20 |
| Forced black | 98 | 55 | 08 | 00 | 20 |
| Display on under forced black | 9C | 55 | 08 | 00 | 20 |
| 15% request | 9C | 55 | 08 | 26 | 20 |
| 70% request | 9C | 55 | 08 | B2 | 20 |

**Frame memory.** For each color the probe wrote a 2 × 2 single-line
reference at (216, 216), sampled it, overwrote it with the inverse color,
wrote a full quad frame and sampled the same location again. The low 24 bits
matched between paths for all five inputs, following the SDK pixel reader.

| RGB565 written | Single-line read, raw | Quad-frame read, raw |
| --- | --- | --- |
| Red `F800` | `7FFF007F` | `55FF007F` |
| Green `07E0` | `7FFF007F` | `7FFF007F` |
| Blue `001F` | `7F00FF7F` | `7F00FF7F` |
| White `FFFF` | `7FFFFF7F` | `7FFFFF7F` |
| Black `0000` | `7F00007F` | `7F00007F` |

White and black are distinguishable. Red and green produce the same masked
value. The samples establish some memory response, leaving color fidelity,
read alignment, full-frame integrity and actual light output unverified.

## Electrical observations

The operator used a standalone two-channel scope with RESET as the timing
reference. These are separate captures. The scope has no PC connection.

| Measurement | Observation |
| --- | --- |
| Idle multimeter at DS1 | VBAT about 3.7 V, both VDD33 pins 3.3 V, VCI_EN about 1.8 V, RESET 0 V. |
| RESET and VCI_EN, R57.1 and R56.1 | Earlier operator entry recorded RESET high 2.090 V, VCI_EN 1.878 V at idle and 1.693–1.980 V while RESET was high. Both dropped about 0.3 V around 250 ms after RESET rose and recovered around 600 ms. The steady-waveform check failed. |
| Local `1V8_circuit` at R57.2 and regulator `+1V8` at C10.1 near U24 | Operator reported the same dip at both points in repeat captures. Exact extrema for these runs were not recorded. |
| VDD33 and VBAT during testing | Operator reported no observable voltage change. The available record gives no ripple bounds or simultaneous current measurements. |

The dip also appears upstream of the display switch. Its cause and its
connection to the blank panel are open questions. Recheck probe attenuation
and local ground, the unexpectedly high RESET reading, the 1.8 V rail under
load and possible backfeed. Check the fitted series resistors before
interpreting QSPI waveforms. The working schematic shows 33 Ω for R27,
R28, R34, R39 and R46 while the PCB file shows 0 Ω.

**Evidence retention.** The local `robots/logs/dark/output.xml` contains
the live register and RAM results above. Later `scope-enable` and
`scope-source` runs were interrupted during manual entry. The source XML
is empty. Those reports cannot validate the scope readings. Robot logs are
ignored by Git and reruns reuse their directories. Archive dated reports,
scope photos and the firmware revision before repeating a capture.

## Outstanding questions on this board

- **Is the power IC actually enabling the OLED bias rails?** Compare the
  measured pin 2 minimum with the guaranteed VIH and check the vendor's
  power-good or current signature. Controller register access alone cannot
  answer this.
- **Does the 1.8 V disturbance violate any interface limit?** Compare a
  locally grounded capture at U24 (MIC5366) with RESET, VCI_EN and bus
  activity. The existing coarse timing cannot attribute the dip to a
  particular command or demonstrate a regulator fault.
- **Is emission blocked by a missing initialization step, or is there a
  separate pixel transfer issue?** Compare the supplied sequence with the
  current diagnostic. If a vendor-confirmed forced-white test works, isolate
  the RGB565 path next. If it stays dark, check power, timing and module
  health with a known-good reference board or panel before further color work.

## Next checks after the reply

1. **Connections.** The PA0–PA8 assignments in [the pin mux](../customer/boards/sf32lb52-custom_base/bsp_pinmux.c)
   agree with the table above. With power and battery disconnected, check
   DS1 orientation, seating, soldering and continuity on each side of the
   translators, including SIO2 and SIO3. A successful ID read exercises only
   part of the bus. Preserve the existing dark trace and obtain approval
   before switching the board from IMU to display firmware.
2. From `dev-board/software`, use `make podman-build` and
   `make podman-oled-config` for the diagnostic profile. Confirm the active
   image exposes `oled` in FinSH `help`. Use the Makefile UART rate of
   1,000,000 baud. Close Minicom before running Robot.
3. **Initialization.** Repeat `make podman-oled` on the corrected 466 × 466
   build. Save the complete Robot report and compare each register response
   with the baseline above. Repeat the dark
   [two-channel scope cases](../README.md#standalone-two-channel-oscilloscope)
   to correlate RESET, enable and the 1.8 V rail dip. Request the vendor's
   reset-to-first-frame trace to check the omitted initialization writes.
4. **Pixel data.** Check the actual command, window, lane order and RGB565
   byte order against the vendor reference. The repeated red/green value
   needs investigation even if the single and quad comparisons pass. A
   two-channel scope can check signal activity and levels in separate runs.
   Decoding all four lanes together needs a wider capture.
5. **Light output.** Change one variable at a time.
   Wait for the observer to confirm readiness before any visible check,
   including the VBAT and VDD33 scope cases, which request white pulses.
   Use [Robot Framework](../robots/oled.robot) for the approved sequence.
   `make podman-oled-pulse` and `make podman-oled-colors` each wait for
   `START` and count down ten seconds. Require the observer to confirm
   the expected light, color order and return to black before declaring
   success. Do not loop a static pattern.
