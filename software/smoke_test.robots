*** Settings ***
Documentation     Hardware & Simulator Smoke Test Suite for SF32LB525_UC6 via RT-Thread FinSH
Library           SerialLibrary
Library           Process
Library           OperatingSystem
Library           String
Suite Setup       Connect To Target
Suite Teardown    Disconnect From Target

*** Variables ***
${TARGET}            sim                 # Use 'sim' for Windows PC simulator, or pass -v TARGET:hw for physical board
${SIM_EXE}           build_pc_hcpu/main.exe
${SIM_LOG}           ${OUTPUT DIR}/sim_stdout.log
${SIM_HANDLE}        sim_proc

${SERIAL_PORT}       COM3                # MCP2221AT-I/ML on PA18/PA19 (e.g., COM3 on Windows, /dev/ttyACM0 on Linux)
${BAUD_RATE}         1000000             # Standard SiFli-SDK FinSH console baud rate
${PROMPT}            msh >
${TIMEOUT}           5s

# RT-Thread Device Names (verify against your board's rtconfig.h / pinmux)
${I2C_SENSOR_BUS}    i2c1                # PA29 (SCL) / PA30 (SDA)
${I2C_TOUCH_BUS}     i2c2                # PA41 (SDA) / PA42 (SCL)
${PWM_LRA_DEV}       pwm2                # PA20 (DRV8601DRBR PWM input)
${PWM_LRA_CH}        1                   # PWM channel mapped to PA20

*** Test Cases ***
01. Verify System Boot And FinSH Console (Built-in)
    [Documentation]    Verify RT-Thread kernel and FinSH shell over MCP2221AT UART (PA18/PA19) or PC Simulator
    [Tags]    builtin    core
    ${resp}=    Send FinSH Command    version
    Should Contain    ${resp}    RT-Thread
    ${mem}=     Send FinSH Command    free
    Should Contain    ${mem}     total

02. Verify External QSPI NOR Flash (Built-in)
    [Documentation]    Verify XT25F128FWOIGT-W QSPI flash JEDEC ID (PA12-PA17)
    [Tags]    builtin    storage
    ${resp}=    Send FinSH Command    sf probe
    Should Contain Any    ${resp}    XT25F128    0x0b4018    Found a Nor Flash

03. Verify Physical Buttons SW1-SW5 Idle State (Built-in)
    [Documentation]    Verify GPIO pin driver and read unpressed states on PA34-PA38
    [Tags]    builtin    gpio    buttons
    FOR    ${pin}    IN    PA34    PA35    PA36    PA37    PA38
        Send FinSH Command    pin mode ${pin} 2
        ${state}=    Send FinSH Command    pin read ${pin}
        Should Match Regexp    ${state}    ${pin}.*[01]
    END

04. Verify Display & Touch Power Rail And CST820 Touch (Built-in)
    [Documentation]    Enable PA9 load switch and probe CST820 (0x15) on PA41/PA42
    [Tags]    builtin    i2c    touch
    # Assert PA9 (load_switch_display_touch) high before probing CST820
    Send FinSH Command    pin mode PA9 0
    Send FinSH Command    pin write PA9 1
    Sleep    0.1s
    ${resp}=    Send FinSH Command    i2c probe ${I2C_TOUCH_BUS}
    Should Contain    ${resp}    0x15

05. Verify Sensor I2C Bus Devices (Built-in)
    [Documentation]    Probe BMM350, BMP581, LSM6DSV, and MAX30101 (0x57) on PA29/PA30
    [Tags]    builtin    i2c    sensors
    # Note: Requires SR_Q1 (LOAD_I2C_S) enabled in boot init or via Test 08 first
    ${resp}=    Send FinSH Command    i2c probe ${I2C_SENSOR_BUS}
    # MAX30101EFD+T is unused_in_firmware, so only verify hardware I2C ACK on 0x57
    Should Contain    ${resp}    0x57
    # Verify active sensors respond (BMM350: 0x14/0x15, BMP581: 0x46/0x47, LSM6DSV: 0x6A/0x6B)
    Should Contain Any    ${resp}    0x14    0x15    0x46    0x47    0x6a    0x6b

06. Verify RT-Thread Sensor Framework Drivers (Built-in)
    [Documentation]    Verify registered sensor devices (Magnetometer, Barometer, IMU)
    [Tags]    builtin    sensors
    ${list}=    Send FinSH Command    sensor list
    Should Contain Any    ${list}    mag    baro    acce    gyro

07. Verify LRA Haptics PWM Output (Built-in)
    [Documentation]    Verify 240 kHz PWM on PA20 (4166 ns period, 2083 ns pulse = 50% duty, <=90% limit)
    [Tags]    builtin    pwm    haptics
    ${set}=    Send FinSH Command    pwm set ${PWM_LRA_DEV} ${PWM_LRA_CH} 4166 2083
    Should Not Contain    ${set}    error
    ${en}=     Send FinSH Command    pwm enable ${PWM_LRA_DEV} ${PWM_LRA_CH}
    Should Not Contain    ${en}     error
    Sleep    0.2s
    Send FinSH Command    pwm disable ${PWM_LRA_DEV} ${PWM_LRA_CH}

08. Verify 74HC595 Shift Register Power Rails (Custom FinSH Hook)
    [Documentation]    Toggle Q1-Q7 via PA31(DS)/PA32(STCP)/PA33(SHCP) while keeping Q3 (DBG_RST_N) HIGH
    [Tags]    custom    power
    # Bitmask 0x8E = Q1(1: I2C pullup), Q2(0: Spk off), Q3(1: DBG_RST_N active-low safe), Q7(1: GNSS reset deasserted)
    ${resp}=    Send FinSH Command    sr_write 0x8E
    Should Contain    ${resp}    OK

09. Verify QSPI Display GLO132-D-M2003 / CO5300 (Custom FinSH Hook)
    [Documentation]    Verify CO5300 QSPI init (PA0-PA8) with PA9 load switch active
    [Tags]    custom    display
    ${resp}=    Send FinSH Command    display_test
    Should Contain    ${resp}    OK

10. Verify GNSS Receiver MAX-M10M-20B (Custom FinSH Hook)
    [Documentation]    Enable SR_Q5 (LOAD_GNSS) and read NMEA stream over PA26/PA28
    [Tags]    custom    gnss
    ${resp}=    Send FinSH Command    gnss_test
    Should Contain Any    ${resp}    $GNGGA    $GNRMC    $GPRMC

11. Verify Audio Speaker PAM8013AKR & PDM Mic IM68D121 (Custom FinSH Hook)
    [Documentation]    Enable SR_Q2 (SD_SPEAKER), output >=300Hz HPF test tone on DACP/DACN, capture PDM mic (PA10/PA11)
    [Tags]    custom    audio
    ${resp}=    Send FinSH Command    audio_test
    Should Contain    ${resp}    OK

12. Verify BLE 5.2 Stack Initialization (Custom FinSH Hook)
    [Documentation]    Verify SiFli BLE 5.2 controller and antenna readiness
    [Tags]    custom    ble
    ${resp}=    Send FinSH Command    ble_status
    Should Contain Any    ${resp}    Initialized    Advertising    Ready

13. Verify LRA Duty Cycle Hardware Clamp Rejection (Safety Spec)
    [Documentation]    Verify driver rejects >90% duty cycle (e.g., 95% = 3958/4166 ns) per DRV8601DRBR spec
    [Tags]    safety    pwm    haptics
    ${resp}=    Send FinSH Command    pwm set ${PWM_LRA_DEV} ${PWM_LRA_CH} 4166 3958
    Should Contain    ${resp}    error

14. Verify 74HC595 Rejects Clearing Q3 DBG_RST_N (Safety Spec)
    [Documentation]    Verify sr_write refuses masks where bit 3 (0x08) is 0 so MCP2221AT stays alive
    [Tags]    safety    power
    ${resp}=    Send FinSH Command    sr_write 0x01
    Should Contain    ${resp}    ERR

*** Keywords ***
Connect To Target
    IF    '${TARGET}' == 'sim'
        Create File    ${SIM_LOG}    ${EMPTY}
        ${proc}=    Start Process    ${SIM_EXE}    stdin=PIPE    stdout=${SIM_LOG}    stderr=STDOUT    alias=${SIM_HANDLE}
        Wait Until Prompt Appears    10s
    ELSE
        Add Port    ${SERIAL_PORT}    baudrate=${BAUD_RATE}    bytesize=8    parity=N    stopbits=1    timeout=${TIMEOUT}
        Open Port    ${SERIAL_PORT}
        Write Data    \r\n    encoding=UTF-8
        Read Until    ${PROMPT}
    END

Disconnect From Target
    IF    '${TARGET}' == 'sim'
        Terminate Process    ${SIM_HANDLE}    kill=True
    ELSE
        Close All Ports
    END

Send FinSH Command
    [Arguments]    ${cmd}
    IF    '${TARGET}' == 'sim'
        ${before}=    Get File    ${SIM_LOG}
        ${offset}=    Get Length    ${before}
        Write To Stdin    ${cmd}\n    handle=${SIM_HANDLE}
        ${output}=    Wait Until Prompt Appears    ${TIMEOUT}    ${offset}
    ELSE
        Write Data    ${cmd}\r\n    encoding=UTF-8
        ${output}=    Read Until    ${PROMPT}
    END
    Log    Command: ${cmd}\nOutput:\n${output}
    RETURN    ${output}

Wait Until Prompt Appears
    [Arguments]    ${timeout}    ${start_offset}=0
    ${deadline}=    Evaluate    time.time() + float('${timeout}'.rstrip('s'))    modules=time
    WHILE    True
        ${content}=    Get File    ${SIM_LOG}
        ${chunk}=      Get Substring    ${content}    ${start_offset}
        ${has_prompt}=    Run Keyword And Return Status    Should Contain    ${chunk}    ${PROMPT}
        IF    ${has_prompt}
            RETURN    ${chunk}
        END
        ${now}=    Evaluate    time.time()    modules=time
        IF    ${now} > ${deadline}
            Fail    Timed out waiting for '${PROMPT}' in simulator output:\n${chunk}
        END
        Sleep    0.05s
    END

