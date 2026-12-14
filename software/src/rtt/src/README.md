# SF32LB525_UC6 Smartwatch Firmware

RT-Thread firmware and Hardware Abstraction Layer (HAL) for the **SF32LB525_UC6** smartwatch board, supporting both target ARM hardware (`sf32lb52-custom`) and Windows/Linux PC simulation (`build_pc_hcpu`) with automated Robot Framework CI verification.

---

## Architecture & Execution Flow

```plantuml
@startuml
title SF32LB525_UC6 Firmware Execution & Driver Architecture

start

partition "1. Hardware & Driver Initialization (main.c)" {
  :drv_74hc595_init()\n(PA31-PA33 shift register, default 0x08 -> Q3 DBG_RST_N=1);
  :drv_haptics_init()\n(PWM2 CH2 @ 240 kHz, Q4 LRA_EN=0);
  :drv_gnss_init()\n(UART2 @ 9600 baud, Q5-Q7 power rails off);
  :drv_buttons_init()\n(SW1 PA34 pull-down, SW2-SW5 PA35-PA38 pull-up);
  :drv_audio_init()\n(PAM8013AKR Q2 off, 300 Hz HPF reset, PDM1 mic);
  :drv_sensors_init()\n(Q1 I2C1 pull-ups on, probe & register BMM350/BMP581/MAX30101/LSM6DSV);
  :drv_display_init()\n(PA9 load switch -> PA1 VCI -> PA0 reset -> CO5300 LCD);
  :drv_ble_init()\n(Enable SiFli BLE 5.2 stack);
}

if (PC Simulator Build?\n(BSP_USING_PC_SIMULATOR / SOC_SIMULATOR / _WIN32)) then (Yes)
  :Disable stdout/stdin buffering (setvbuf _IONBF);
  :Spawn "sim_in" thread (sim_pipe_stdin_entry);
  :Print "SF32LB525_UC6 Firmware Booted.";

  fork
    partition "sim_in Thread (Stdin Pipe)" {
      while (fgets(line, stdin) != NULL?) is (Line received)
        :Strip trailing CR/LF;
        if (Line not empty?) then (Yes)
          :msh_exec(line);
        endif
        :Print "msh />" & fflush(stdout);
      endwhile (EOF)
    }
  fork again
    partition "Main Thread (UI Loop)" {
      :sim_ui_start();
      :sim_ui_loop();
    }
  end fork
else (No - Target Hardware)
  :Print "SF32LB525_UC6 Firmware Booted.";
  :Return from main()\n(RT-Thread scheduler & FinSH UART console active);
endif

partition "2. FinSH Shell & Safety Guards (MSH)" {
  split
    :sr_write <mask>;
    if (Bit 3 (Q3 DBG_RST_N) == 1?) then (Yes)
      :Update 74HC595 shadow & shift out;
    else (No)
      :Reject with ERR (keeps USB-UART bridge alive);
    endif
  split again
    :haptics_pwm <set|enable|disable>;
    if (Duty cycle <= 90%?) then (Yes)
      :Configure PWM2 CH2 & gate SR_Q4;
    else (No)
      :Reject with error (DRV8601 safety limit);
    endif
  split again
    :display_test / gnss_test / audio_test / ble_status;
    :Execute respective hardware/simulator smoke test;
  end split
}

stop
@enduml
```

---

## Driver Modules

| Module | Hardware Target & Pins | Responsibilities & Safety Rules |
| :--- | :--- | :--- |
| **`drv_74hc595`** | `74HC595` Shift Register (`PA31` DS, `PA32` STCP, `PA33` SHCP) | Mutex-protected shadow register controlling peripheral power rails (`Q1`–`Q7`). Rejects any write/clear that drops `Q3` (`DBG_RST_N`, `0x08`) to keep the USB-UART debug bridge active. |
| **`drv_haptics`** | `DRV8601DRBR` LRA (`PA20` / `PWM2` CH2, `SR_Q4`) | Drives 240 kHz (`4166 ns` period) PWM and gates `SR_Q4` (`LRA_EN`) only while active. Enforces a hard `<= 90%` duty-cycle clamp. |
| **`drv_gnss`** | u-blox `MAX-M10M-20B` (`UART2` `PA26`/`PA28`, `SR_Q5`–`Q7`) | Controls `LOAD_GNSS` (`Q5`), `EXTINT` (`Q6`), and `RESET` (`Q7`), and reads NMEA sentences at `9600` baud. |
| **`drv_buttons`** | Physical Buttons `SW1`–`SW5` (`PA34`–`PA38`) | Configures `SW1` (`PA34`) as active-high (`PIN_PULLDOWN`) and `SW2`–`SW5` (`PA35`–`PA38`) as active-low (`PIN_PULLUP`). |
| **`drv_audio`** | `PAM8013AKR` Amp (`SR_Q2`) & `IM68D121` PDM Mic (`PA10`/`PA11`) | Gates speaker power via `SR_Q2`, captures 16-bit PCM microphone samples, and applies a Q15 fixed-point IIR high-pass filter (`~310 Hz` cutoff at `16 kHz`) to protect the speaker. |
| **`drv_sensors`** | `I2C1` (`PA29`/`PA30`, `SR_Q1`): `BMM350`, `BMP581`, `MAX30101`, `LSM6DSV` | Powers `I2C1` pull-ups via `SR_Q1`, probes all 4 sensors (`0x14`, `0x46`, `0x57`, `0x6A`), and registers them with RT-Thread's `rt_sensor` framework. |
| **`drv_display`** | `GLO132-D-M2003` / `CO5300` QSPI AMOLED (`466x466`, `PA0`/`PA1`/`PA9`) | Executes the display power-on/reset sequence (`PA9` load switch → `PA1` VCI → `PA0` reset pulse), opens `lcd`, and controls brightness/sleep. |
| **`drv_ble`** | SiFli BLE 5.2 Controller (`BSP_BLE_SIBLES`) | Enables the BLE stack (`sifli_ble_enable()`) and reports controller readiness. |

---

## Building & Testing

### Build Targets (SiFli-SDK / SCons)
* **Target Hardware (`sf32lb52-custom`)**:
  ```bash
  scons --board=sf32lb52-custom -j8
  ```
* **PC Simulator**:
  ```bash
  scons --board=pc -j8
  ```

### Smoke Test Suite (Robot Framework)
Run the 14-test verification suite against the PC simulator or physical hardware over FinSH (`1000000` baud):

```bash
# Run against PC Simulator (default)
robot -d logs smoke_test.robot

# Run against physical board on COM3
robot -d logs -v TARGET:hw -v SERIAL_PORT:COM3 smoke_test.robot
```

