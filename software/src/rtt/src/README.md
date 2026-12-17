# SF32LB525_UC6 Smartwatch Firmware

RT-Thread firmware and Hardware Abstraction Layer (HAL) for the **SF32LB525_UC6** smartwatch board, supporting both target ARM hardware (`sf32lb52-custom`) and Windows/Linux PC simulation (`build_pc_hcpu`) with automated Robot Framework CI verification.

---

## Architecture & Execution Flow

```mermaid
flowchart TD
    Start([Start: main]) --> Init1["drv_74hc595_init()<br/>(PA31-PA33 shift register, default 0x08 -> Q3 DBG_RST_N=1)"]
    Init1 --> Init2["drv_haptics_init()<br/>(PWM2 CH2 @ 240 kHz, Q4 LRA_EN=0)"]
    Init2 --> Init3["drv_gnss_init()<br/>(UART2 @ 9600 baud, Q5-Q7 off)"]
    Init3 --> Init4["drv_buttons_init()<br/>(SW1 PA34 pull-down, SW2-SW5 PA35-PA38 pull-up)"]
    Init4 --> Init5["drv_audio_init()<br/>(open audprc and audcodec with PAM8013AKR Q2 off)"]
    Init5 --> Init6["drv_sensors_init()<br/>(probe BMM350/BMP581/LSM6DSV on I2C1)"]
    Init6 --> Init7["drv_display_init()<br/>(PA9 load switch -> PA1 VCI -> PA0 reset -> CO5300 LCD)"]
    Init7 --> Init8["drv_ble_init()<br/>(Enable SiFli BLE 5.2 stack)"]

    Init8 --> SimCheck{"PC Simulator Build?<br/>(BSP_USING_PC_SIMULATOR / _WIN32)"}

    SimCheck -- Yes --> SimSetup["Disable stdio buffering (setvbuf _IONBF)<br/>Spawn 'sim_in' thread<br/>Print 'SF32LB525_UC6 Firmware Booted.'"]
    SimSetup --> SimIn["sim_in Thread:<br/>Read stdin line -> msh_exec() -> print 'msh />'"]
    SimSetup --> SimUI["Main Thread:<br/>sim_ui_start() -> sim_ui_loop()"]

    SimCheck -- No (Target HW) --> HwBoot["Print 'SF32LB525_UC6 Firmware Booted.'<br/>Return from main() -> RT-Thread FinSH UART active"]

    subgraph FinSH ["FinSH Shell & Hardware Safety Guards (MSH)"]
        CmdSR["sr_write &lt;mask&gt;"] --> CheckQ3{"Bit 3 (Q3 DBG_RST_N) == 1?"}
        CheckQ3 -- Yes --> SROk["Update 74HC595 shadow & shift out"]
        CheckQ3 -- No --> SRErr["Reject with ERR (keeps USB-UART alive)"]

        CmdHap["haptics_pwm &lt;set|enable|disable&gt;"] --> CheckDuty{"Duty cycle &lt;= 90%?"}
        CheckDuty -- Yes --> HapOk["Configure PWM2 CH2 & gate SR_Q4"]
        CheckDuty -- No --> HapErr["Reject with error (DRV8601 safety limit)"]

        CmdTests["display_test / gnss_test / audio_test / ble_status"] --> RunTests["Execute respective driver smoke test"]
    end
```

---

## Driver Modules

| Module | Hardware Target & Pins | Responsibilities & Safety Rules |
| :--- | :--- | :--- |
| **`drv_74hc595`** | `74HC595` Shift Register (`PA31` DS, `PA32` STCP, `PA33` SHCP) | Mutex-protected shadow register controlling peripheral power rails (`Q1`–`Q7`). Rejects any write/clear that drops `Q3` (`DBG_RST_N`, `0x08`) to keep the USB-UART debug bridge active. |
| **`drv_haptics`** | `DRV8601DRBR` LRA (`PA20` / `PWM2` CH2, `SR_Q4`) | Drives 240 kHz (`4166 ns` period) PWM and gates `SR_Q4` (`LRA_EN`) only while active. Enforces a hard `<= 90%` duty-cycle clamp. |
| **`drv_gnss`** | u-blox `MAX-M10M-20B` (`UART2` `PA26`/`PA28`, `SR_Q5`–`Q7`) | Controls `LOAD_GNSS` (`Q5`), `EXTINT` (`Q6`), and `RESET` (`Q7`), and reads NMEA sentences at `9600` baud. |
| **`drv_buttons`** | Physical Buttons `SW1`–`SW5` (`PA34`–`PA38`) | Configures `SW1` (`PA34`) as active-high (`PIN_PULLDOWN`) and `SW2`–`SW5` (`PA35`–`PA38`) as active-low (`PIN_PULLUP`). |
| **`drv_audio`** | `DACP/DACN` → `PAM8013AKR` (`SR_Q2`) | Filters each 160-sample mono PCM block with a 300 Hz Butterworth high-pass at 16 kHz. The [speaker diagnostic](../../../docs/speaker.md) uses TX0 DMA and leaves the microphone off. |
| **`drv_sensors`** | `I2C1` (`PA29`/`PA30`) | Probes BMM350, BMP581 and LSM6DSV in the normal application. The fixed pull-ups bypass U20 via JP7. Sensor fetch callbacks are stubs. |
| **`drv_imu`** | LSM6DSV at `0x6A` | `imu cal` identifies the compiled fit. `imu read` and `imu stream <1-100>` apply the board correction by default. Append `raw` for uncorrected mg and mdps, or use `imu read both` for a matched pair. See the [IMU build and Robot checks](../../../README.md#imu-bring-up-plan). |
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
