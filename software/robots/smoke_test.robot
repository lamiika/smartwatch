*** Settings ***
Documentation     Hardware & Simulator Smoke Test Suite for SF32LB525_UC6 via RT-Thread FinSH
Library           FinSHSerial.py
Library           Process
Library           OperatingSystem
Library           String
Suite Setup       Connect To Target
Suite Teardown    Disconnect From Target

*** Variables ***
${TARGET}            sim                 # Use 'sim' for Windows PC simulator, or pass -v TARGET:hw for physical board
${SIM_EXE}           src/rtt/project/build_pc_hcpu/main.exe
${SIM_LOG}           ${OUTPUT DIR}/sim_stdout.log
${SIM_HANDLE}        sim_proc

${SERIAL_PORT}       COM3                # MCP2221AT-I/ML on PA18/PA19
${BAUD_RATE}         1000000             # Standard SiFli-SDK FinSH console baud rate
${PROMPT}            msh />
${PROMPT_HEX}        6D 73 68 20 2F 3E
${TIMEOUT}           5

# RT-Thread Device Names
${I2C_SENSOR_BUS}    i2c1                # PA29 (SCL) / PA30 (SDA)
${I2C_TOUCH_BUS}     i2c2                # PA41 (SDA) / PA42 (SCL)
${PWM_LRA_DEV}       pwm2                # PA20 (DRV8601DRBR PWM input)
${PWM_LRA_CH}        2                   # GPTIM1_CH2 mapped to PA20 in bsp_pinmux.c

*** Test Cases ***
01. Verify System Boot And FinSH Console (Built-in)
    [Documentation]    Verify SF32LB525 firmware boot and FinSH console
    [Tags]    builtin    core

    ${resp}=    Execute FinSH Command    version
    Should Contain    ${resp}    SiFli
    Should Contain    ${resp}    msh />

    ${mem}=    Execute FinSH Command    free
    Log    Memory information:\n${mem}
    Should Contain    ${mem}    msh />
    Should Not Contain    ${mem}    command not found

02. Verify External QSPI NOR Flash (Built-in)
    [Documentation]    Verify XT25F128FWOIGT-W QSPI flash JEDEC ID (PA12-PA17)
    [Tags]    builtin    storage
    ${resp}=    Execute FinSH Command    sf probe
    Should Contain Any    ${resp}    XT25F128    0x0b4018    Found a Nor Flash

03. Verify Physical Buttons SW1-SW5 Idle State (Built-in)
    [Documentation]    Verify GPIO pin driver and read unpressed states on PA34-PA38
    [Tags]    builtin    gpio    buttons
    FOR    ${pin}    IN    PA34    PA35    PA36    PA37    PA38
        Execute FinSH Command    pin mode ${pin} 2
        ${state}=    Execute FinSH Command    pin read ${pin}
        Should Match Regexp    ${state}    ${pin}.*[01]
    END

04. Verify Display & Touch Power Rail And CST820 Touch (Built-in)
    [Documentation]    Enable PA9 load switch and probe CST820 (0x15) on PA41/PA42
    [Tags]    builtin    i2c    touch
    Execute FinSH Command    pin mode PA9 0
    Execute FinSH Command    pin write PA9 1
    Sleep    0.1s
    ${resp}=    Execute FinSH Command    i2c probe ${I2C_TOUCH_BUS}
    Should Contain    ${resp}    0x15

05. Verify Sensor I2C Bus Devices (Built-in)
    [Documentation]    Probe BMM350 (0x14), BMP581 (0x46), and LSM6DSV (0x6a) on PA29/PA30
    [Tags]    builtin    i2c    sensors
    ${resp}=    Execute FinSH Command    i2c probe ${I2C_SENSOR_BUS}
    Should Contain    ${resp}    0x14
    Should Contain    ${resp}    0x46
    Should Contain    ${resp}    0x6a

06. Verify RT-Thread Sensor Framework Drivers (Built-in)
    [Documentation]    Verify registered sensor devices (Magnetometer, Barometer, IMU)
    [Tags]    builtin    sensors
    ${list}=    Execute FinSH Command    sensor list
    Should Contain Any    ${list}    mag    baro    acce    gyro

07. Verify LRA Haptics PWM Output (Custom FinSH Hook)
    [Documentation]    Verify 240 kHz PWM on PA20 with 50% duty cycle
    [Tags]    custom    pwm    haptics

    ${set}=    Execute FinSH Command    haptics_pwm set ${PWM_LRA_DEV} ${PWM_LRA_CH} 4166 2083
    Should Contain    ${set}    OK

    ${en}=    Execute FinSH Command    haptics_pwm enable ${PWM_LRA_DEV} ${PWM_LRA_CH}
    Should Contain    ${en}    OK

    Sleep    0.2s

    ${dis}=    Execute FinSH Command    haptics_pwm disable ${PWM_LRA_DEV} ${PWM_LRA_CH}
    Should Contain    ${dis}    OK

08. Verify 74HC595 Shift Register Power Rails (Custom FinSH Hook)
    [Documentation]    Keep Q2 (speaker) low and Q3 (debug bridge) high during the shift register check.
    [Tags]    custom    power
    ${resp}=    Execute FinSH Command    sr_write 0x8A
    Should Contain    ${resp}    OK

09. Verify QSPI Display GLO132-D-M2003 / CO5300 (Custom FinSH Hook)
    [Documentation]    Verify CO5300 QSPI init (PA0-PA8) with PA9 load switch active
    [Tags]    custom    display
    ${resp}=    Execute FinSH Command    display_test
    Should Contain    ${resp}    OK

10. Verify GNSS Receiver MAX-M10M-20B (Custom FinSH Hook)
    [Documentation]    Enable SR_Q5 (LOAD_GNSS) and read NMEA stream over PA26/PA28
    [Tags]    custom    gnss
    ${resp}=    Execute FinSH Command    gnss_test
    Should Contain Any    ${resp}    $GNGGA    $GNRMC    $GPRMC

11. Verify Filtered Speaker Playback (Custom FinSH Hook)
    [Documentation]    Play one second of filtered 1 kHz PCM and verify the amplifier returns to shutdown.
    [Tags]    custom    audio
    ${resp}=    Execute FinSH Command    audio_test
    Should Contain    ${resp}    SPEAKER OK tone=1000Hz samples=16000 hpf=300Hz amp=off

12. Verify BLE 5.2 Stack Initialization (Custom FinSH Hook)
    [Documentation]    Verify SiFli BLE 5.2 controller and antenna readiness
    [Tags]    custom    ble
    ${resp}=    Execute FinSH Command    ble_status
    Should Contain Any    ${resp}    Initialized    Advertising    Ready

13. Verify LRA Duty Cycle Hardware Clamp Rejection (Safety Spec)
    [Documentation]    Verify driver rejects >90% duty cycle (e.g., 95% = 3958/4166 ns) per DRV8601DRBR spec
    [Tags]    safety    pwm    haptics
    ${resp}=    Execute FinSH Command    haptics_pwm set ${PWM_LRA_DEV} ${PWM_LRA_CH} 4166 3958
    Should Contain    ${resp}    error

14. Verify 74HC595 Rejects Clearing Q3 DBG_RST_N (Safety Spec)
    [Documentation]    Verify sr_write refuses masks where bit 3 (0x08) is 0 so MCP2221AT stays alive
    [Tags]    safety    power
    ${resp}=    Execute FinSH Command    sr_write 0x01
    Should Contain    ${resp}    ERR

*** Keywords ***
Connect To Target
    IF    '${TARGET}' == 'sim'
        Create File    ${SIM_LOG}    ${EMPTY}
        ${sim_abs}=    Normalize Path    ${SIM_EXE}
        File Should Exist    ${sim_abs}    msg=Simulator executable not found at ${sim_abs}
        ${sim_dir}    ${sim_bin}=    Split Path    ${sim_abs}
        Start Process    ${sim_abs}    cwd=${sim_dir}    stdin=PIPE    stdout=${SIM_LOG}    stderr=STDOUT    alias=${SIM_HANDLE}
        Sleep    0.5s
        Send To Sim Stdin    \r\n
        Wait Until Prompt Appears    10s
    ELSE
        Connect FinSH    ${SERIAL_PORT}    ${BAUD_RATE}    ${TIMEOUT}
    END

Disconnect From Target
    IF    '${TARGET}' == 'sim'
        Terminate Process    ${SIM_HANDLE}    kill=True
    ELSE
        Disconnect FinSH
    END

Send To Sim Stdin
    [Arguments]    ${text}
    ${proc}=    Get Process Object    ${SIM_HANDLE}
    Evaluate    ($proc.stdin.write($text.encode('utf-8')), $proc.stdin.flush())

Execute FinSH Command
    [Arguments]    ${cmd}

    IF    '${TARGET}' == 'sim'
        ${before}=    Get File    ${SIM_LOG}    encoding_errors=ignore
        ${offset}=    Get Length    ${before}
        Send To Sim Stdin    ${cmd}\r\n
        ${output}=    Wait Until Prompt Appears    ${TIMEOUT}    ${offset}
    ELSE
        ${output}=    FinSHSerial.Send FinSH Command    ${cmd}    ${TIMEOUT}
    END

    Log    Command: ${cmd}\nOutput:\n${output}

    Should Not Contain    ${output}    command not found

    RETURN    ${output}

Wait Until Prompt Appears
    [Arguments]    ${timeout}    ${start_offset}=0
    ${deadline}=    Evaluate    time.time() + float('${timeout}'.rstrip('s'))    modules=time
    WHILE    True
        ${content}=    Get File    ${SIM_LOG}    encoding_errors=ignore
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
