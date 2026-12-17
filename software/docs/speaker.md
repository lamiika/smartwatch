# Speaker diagnostic

The board boots silently. The FinSH command `speaker tone` plays a one-second
1 kHz sine wave with a 100 ms fade at each end. Keep the speaker away from your
ear. The tone has a peak of 1024 counts in signed 16-bit PCM, about −30 dBFS.
The codec applies another 12 dB of attenuation. These settings specify the
digital level only. Sound pressure and amplifier output power require measurement.

## Build and check without a board

Run these commands from `dev-board/software` with the local `sf32lb52-dev` image.

### Main application

```sh
make podman-main-build
make podman-main-speaker-check
```

This builds the full application from `src/rtt/project/proj.conf` in
`src/rtt/build_main/`, leaving the other diagnostic builds intact. The main
application uses the same speaker driver and commands as the isolated build.
The older `audio_test` command also plays the filtered tone. Robot writes
the results to `robots/logs/main-speaker-offline/report.html`.

### Isolated speaker

```sh
make podman-speaker-build
make podman-speaker-check
```

The build uses [speaker.conf](../src/rtt/project/speaker.conf) in a separate
SCons project. It mounts the board sources read-only over the SDK copies.
The firmware, bootloader and flash table are in
`src/rtt/build_speaker/build_sf32lb52-custom_hcpu/`. Keep all three together.
The speaker application leaves display and touch pins untouched and excludes
the display, sensors, PDM microphone, haptics and GNSS drivers.

The [Robot suite](../robots/speaker.robot) checks the speaker image and
compiles the same C command and driver against simulated RT-Thread devices.
It checks captured PCM against a reference waveform, measures gain, exercises
full-scale steps and simulates device, DMA and write failures. See
`robots/logs/speaker-offline/report.html` for the results.

## Listen on the board

Flashing replaces the running application. Wait for explicit flash approval
and exclusive use of the board. Close other serial clients and set
`SERIAL_PORT` to the current bridge device. Use only the Makefile UART1 rate
of 1,000,000 baud.

For the main application use the matching image and test targets.

```sh
make podman-main-flash SERIAL_PORT=/dev/ttyACM0
make podman-main-speaker-tone SERIAL_PORT=/dev/ttyACM0
```

For the isolated speaker use the following pair.

```sh
make podman-speaker-flash SERIAL_PORT=/dev/ttyACM0
make podman-speaker-tone SERIAL_PORT=/dev/ttyACM0
```

Robot reads `speaker status` and runs `speaker dac` with Q2 low before prompting
for audible playback. The DAC run should be silent. Type `PLAY` when ready, then
`HEARD` for one clear tone followed by silence, or describe the problem.
Robot checks the return to idle and records the observation in
`robots/logs/main-speaker-live/log.html` or `robots/logs/speaker-live/log.html`.
The commands are also available directly
in FinSH. Expected lines are shown below.

```text
speaker status
SPEAKER READY rate=16000 hpf=300Hz sr=0x08
speaker dac
SPEAKER starting PCM amp=off
SPEAKER OK dac=1000Hz samples=16000 hpf=300Hz amp=off
speaker tone
SPEAKER enabling amp with silent PCM
SPEAKER starting PCM amp=on
SPEAKER OK tone=1000Hz samples=16000 hpf=300Hz amp=off
```

The status byte is the shift-register software shadow. A successful command
means the firmware completed the transfers and requested shutdown. Only a
listener or instrument can confirm acoustic output. If silent, check the BAT
supply at U11, the path through FL1 and FL2 or their respective bypasses JP8
and JP9, and LS1 spring contacts with power removed for continuity checks.
Both speaker terminals are driven. Never ground either output.

## If the board reboots during playback

During isolated bring-up the operator confirmed playback worked after raising
the bench supply current limit. The earlier log ended at `codec dac mute set:0`, followed by `SFBL` and
`Reason:00000080`. The SDK prints the PMUC wakeup status register here.
Bit 7 (LOWBAT) indicates a VBAT undervoltage reset. This flag can remain
latched. It does not identify which part of the power path caused the dip.
See `SF32LB52x-User Manual V0p8p4.pdf` §2.2.1, p. 7 and Table 3-1, p. 25.

1. Check the power source, current limit, wiring and contacts before retrying.
   The [PCB](../../hardware/pcb/test-circuits.kicad_pcb) connects U1 pins 20
   and 24 and U11 pins 4 and 5 to BAT. The MCU requires 3.2–4.7 V at VCC
   (see `SF32LB52x-Datasheet V2p5p3.pdf`, Table 4-1, p. 30). The 3.2 V
   operating minimum is not a specified reset trip point.
2. Try `speaker dac` first. It sends the same filtered waveform while holding
   U11 in shutdown. If this also reboots, stop there. A completed DAC run
   verifies software transfer with the amplifier disabled. It cannot verify
   analog output or the power available for the speaker.
3. If power is stable and the DAC run passes, the guided Robot test can
   record a single scope capture. Probe BAT+ relative to board GND
   (or C28 pad 1 relative to pad 2 near U11). Set a falling-edge trigger
   below the idle voltage with pre-trigger history. At the playback prompt,
   arm the scope, then type `ARMED` instead of `PLAY`. Enter the idle and
   minimum readings or describe the capture. Robot requests the observation
   even if the board reboots.
4. A reset between the two playback markers occurred while the amplifier
   was being enabled on silence. A reset after `starting PCM amp=on`
   occurred as the firmware began sending the tone or later. If LOWBAT
   recurs, stop playback and investigate the shared supply and amplifier load.
   Leave undervoltage protection enabled.

## Signal path

- The [pin guide](pin_guide.md) and [schematic](../../hardware/pcb/speaker.kicad_sch)
  identify U11 as the PAM8013AKR and LS1 as the CMS-151125-18S-X8. The local
  PDF covers the **18SP** variant. The [18S manufacturer datasheet, p. 1](https://www.sameskydevices.com/product/resource/cms-151125-18s-x8.pdf#page=1)
  specifies spring contacts, 8 Ω and a 1 W rating.
- AUDPRC TX0 feeds the internal codec at 16 kHz in mono. DACP and DACN are
  dedicated pins 37 and 36. See `SF32LB52x-Datasheet V2p5p3.pdf` §3.2.3,
  pp. 15 and 48, and `SF32LB52x-User Manual V0p8p4.pdf` §11.3.4, pp. 269–270.
- [drv_audio.c](../src/rtt/src/drv_audio.c) applies a second-order Butterworth
  high-pass in software before every DMA write. Its half-power point is 300 Hz.
  State carries across 160-sample blocks and resets for each playback.
  The separate analog coupling capacitors alone do not provide this cutoff.
- The 74HC595 on PA31–PA33 keeps Q3 high. After the first silent DMA
  completion, the codec unmutes with Q2 low. The diagnostic allows 30 ms
  for the DAC to settle, then for audible playback it raises Q2 and holds
  silence for another 30 ms. Three filtered zero-input blocks drain
  playback. Q2 goes low before the streams stop, including on write failure
  or a 100 ms DMA timeout. See `PAM8013.pdf`, electrical characteristics
  on p. 3 and shutdown and startup behavior on p. 7.
