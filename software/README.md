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

## Dev boards

See [SF32LB52-DevKit-LCD](https://wiki.sifli.com/en/board/sf32lb52x/SF32LB52-DevKit-LCD.html).

The list of supported boards can be found from [here](https://docs.sifli.com/projects/sdk/latest/en/sf32lb52x/supported_boards/index.html).
