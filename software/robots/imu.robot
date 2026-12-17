*** Settings ***
Documentation       LSM6DSV FinSH checks. The imu-offline tag uses a simulated bus.
Library             OperatingSystem
Library             Process
Library             String
Library             ImuCalibration.py
Library             ImuConsole.py    ${PORT}    ${BAUD}
Suite Teardown      Close Console

*** Variables ***
${COMMAND}        ${OUTPUT DIR}/imu_command
${compiled}       ${False}
${READ}           find i2c1\nread 0x6a 0x0f 8 1
${SUCCESS}        IMU OK i2c1 0x6a WHO_AM_I=0x70

${CAL_ID}         20261217T104717203102Z
${RECORD}         ${CURDIR}/../docs/imu/${CAL_ID}
${CAL_STATUS}     IMU calibration=${CAL_ID} default=corrected
${USAGE}          Usage: imu probe | imu cal | imu read [raw|both] | imu stream <1-100> [raw]
${RAW_SAMPLE}     IMU RAW t_ms=239 ax_mg=61 ay_mg=-61 az_mg=976 gx_mdps=-35 gy_mdps=0 gz_mdps=35
${SAMPLE}         IMU t_ms=239 ax_mg=61 ay_mg=-71 az_mg=969 gx_mdps=14 gy_mdps=-72 gz_mdps=183
${BURST}          read 0x6a 0x22 8 12
${STOP}           write 0x6a 0x10 8 1 0x00\nread 0x6a 0x10 8 1\nwrite 0x6a 0x11 8 1 0x00\nread 0x6a 0x11 8 1\nwait 5

*** Test Cases ***
IMU Image Links The Shell And Only The Requested Sensor Bus
    [Tags]    imu-offline
    ${config}=    Get File    ${RTCONFIG}
    FOR    ${flag}    IN    APP_LSM6DSV_IMU_TEST    FINSH_USING_MSH    BSP_USING_UART1    BSP_USING_I2C1
        Should Match Regexp    ${config}    (?m)^#define ${flag} 1$
    END
    Should Match Regexp    ${config}    (?m)^#define RT_CONSOLE_DEVICE_NAME "uart1"$
    Should Not Match Regexp    ${config}    (?m)^#define (APP_CO5300_DISPLAY_TEST|LCD_USING_CO5300|BSP_USING_(LCD|TOUCHD|I2C2|PDM|PWM|UART2)) 1$
    ${dir}    ${file}=    Split Path    ${RTCONFIG}
    ${map}=    Get File    ${dir}/main.map
    Should Match Regexp    ${map}    (?m)^__fsym___cmd_imu +.*drv_imu[.]o$
    FOR    ${bin}    IN    main.bin    bootloader/bootloader.bin    ftab/ftab.bin
        File Should Not Be Empty    ${dir}/${bin}
    END
    ${image}=    Get Binary File    ${dir}/main.bin
    ${session}=    Encode String To Bytes    ${CAL_ID}    ascii
    Should Contain    ${image}    ${session}

Probe Uses The Strapped Address And One Byte Register
    [Tags]    imu-offline
    Check Command    0x70    0    ${SUCCESS}    ${READ}    probe

Early Probe Waits For Boot Only Once
    [Tags]    imu-offline
    Check Command    0x70,0x70    0    ${SUCCESS}\n${SUCCESS}    find i2c1\nwait 25\nread 0x6a 0x0f 8 1\n${READ}    probe    uptime=5

Probe Rejects A Changed ID On The Next Call
    [Tags]    imu-offline
    Check Command    0x70,0x6c    1    ${SUCCESS}\nIMU ERROR i2c1 0x6a WHO_AM_I=0x6c expected=0x70    ${READ}\n${READ}    probe

Missing Bus Is Reported Without A Transfer
    [Tags]    imu-offline
    Check Command    missing    1    IMU ERROR i2c1 bus not found    find i2c1    probe

Short Read Cannot Pass As A Device ID
    [Tags]    imu-offline
    Check Command    short    1    IMU ERROR i2c1 0x6a WHO_AM_I read failed    ${READ}    probe

Invalid Commands Never Touch The Bus
    [Tags]    imu-offline
    Check Command    0x70    1    ${USAGE}    ${EMPTY}
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    reset
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    probe    extra
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    read    extra
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    stream
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    stream    2    extra
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    cal    raw
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    read    both    raw
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    stream    2    both
    Check Command    0x70    1    ${USAGE}    ${EMPTY}    stream    0    raw
    FOR    ${count}    IN    ${EMPTY}    0    101    -1    +2    1.0    3x    0x02    4294967297
        Check Command    0x70    1    ${USAGE}    ${EMPTY}    stream    ${count}
    END

Sampling Refuses To Configure An Unrecognized Device
    [Tags]    imu-offline
    Check Command    0x6c    1    IMU ERROR i2c1 0x6a WHO_AM_I=0x6c expected=0x70    ${READ}    read
    Check Command    short    1    IMU ERROR i2c1 0x6a WHO_AM_I read failed    ${READ}    stream    5

One Reading Verifies Setup And Discards Unsettled Data Before Conversion
    [Tags]    imu-offline
    ${result}=    Run Simulated IMU    0    read
    Should Be Equal    ${result.stdout}    ${SAMPLE}
    ${start}=    Catenate    SEPARATOR=\n
    ...    ${READ}    ${STOP}
    ...    write 0x6a 0x12 8 1 0x44    read 0x6a 0x12 8 1
    ...    write 0x6a 0x15 8 1 0x01    read 0x6a 0x15 8 1
    ...    write 0x6a 0x16 8 1 0x00    read 0x6a 0x16 8 1
    ...    write 0x6a 0x17 8 1 0x00    read 0x6a 0x17 8 1
    ...    write 0x6a 0x18 8 1 0x00    read 0x6a 0x18 8 1
    ...    write 0x6a 0x10 8 1 0x05    read 0x6a 0x10 8 1
    ...    write 0x6a 0x11 8 1 0x05    read 0x6a 0x11 8 1
    ...    wait 70    ${BURST}
    Should Start With    ${result.stderr}    ${start}
    Should Contain X Times    ${result.stderr}    ${BURST}    5
    Should Contain X Times    ${result.stderr}    read 0x6a 0x1e 8 1\n${BURST}    4
    Should End With    ${result.stderr}    ${STOP}

Signed Limits And Negative Half Steps Round Correctly
    [Tags]    imu-offline
    ${raw}=    Run Simulated IMU    0    stream    1    raw    scenario=bounds
    Should Be Equal    ${raw.stdout}    IMU RAW t_ms=239 ax_mg=-1999 ay_mg=1999 az_mg=-31 gx_mdps=-286720 gy_mdps=286711 gz_mdps=-18
    ${result}=    Run Simulated IMU    0    stream    1    scenario=bounds
    Should Be Equal    ${result.stdout}    IMU t_ms=239 ax_mg=-2002 ay_mg=1987 az_mg=-35 gx_mdps=-286671 gy_mdps=286639 gz_mdps=130

Calibration Status And Paired Reading Preserve The Raw Sample
    [Tags]    imu-offline
    Check Command    missing    0    ${CAL_STATUS}    ${EMPTY}    cal
    ${raw}=    Run Simulated IMU    0    read    raw
    Should Be Equal    ${raw.stdout}    ${RAW_SAMPLE}
    ${both}=    Run Simulated IMU    0    read    both
    Should Be Equal    ${both.stdout}    ${RAW_SAMPLE}\n${SAMPLE}
    Should Contain X Times    ${both.stderr}    ${BURST}    5
    Check Paired Reading    ${both.stdout}
    Run Keyword And Expect Error    *uncorrected*    Check Sample Rows    ${SAMPLE}    1    raw=True
    Run Keyword And Expect Error    *Unexpected IMU output*    Check Sample Rows    ${RAW_SAMPLE}    1

Firmware Reproduces The Archived Six Position Corrections
    [Tags]    imu-offline
    ${blocks}=    Prepare Recorded Streams    ${RECORD}    ${OUTPUT DIR}
    FOR    ${block}    IN    @{blocks}
        ${original}=    Run Simulated IMU    0    stream    100    raw    scenario=replay    input_file=${block}[0]
        ${result}=    Run Simulated IMU    0    stream    100    scenario=replay    input_file=${block}[0]
        ${raw}=    Check Sample Rows    ${original.stdout}    100    raw=True
        ${values}=    Evaluate    [row[1:] for row in $raw]
        Should Be Equal    ${values}    ${block}[1]
        ${corrected}=    Check Sample Rows    ${result.stdout}    100
        Check Firmware Correction    ${RECORD}    ${raw}    ${corrected}
    END

Maximum Stream Keeps Cadence Across Tick Wrap And Powers Down Once
    [Tags]    imu-offline
    ${result}=    Run Simulated IMU    0    stream    100    uptime=4294967000
    ${rows}=    Check Sample Rows    ${result.stdout}    100
    Check Stationary Samples    ${rows}
    Should Be Equal As Integers    ${rows[0][0]}    4294967139
    Should Be Equal As Integers    ${rows[-1][0]}    9743
    Should Contain X Times    ${result.stderr}    ${READ}    1
    Should Contain X Times    ${result.stderr}    wait 70    1
    Should Contain X Times    ${result.stderr}    ${BURST}    104
    Should Contain X Times    ${result.stderr}    ${STOP}    2
    Should End With    ${result.stderr}    ${STOP}

Configuration Failures Stop Both Channels Without Sampling
    [Tags]    imu-offline
    FOR    ${fault}    IN    write    readback    mismatch
        ${result}=    Run Simulated IMU    1    read    scenario=${fault}
        ${detail}=    Set Variable If    $fault == 'mismatch'    readback mismatch    transfer failed
        Should Be Equal    ${result.stdout}    IMU ERROR configure 0x15 ${detail}
        Should Not Contain    ${result.stderr}    ${BURST}
        Should End With    ${result.stderr}    ${STOP}
    END

Warm Up Rejects A Stalled Gyro And Failed Status Reads
    [Tags]    imu-offline
    ${result}=    Run Simulated IMU    1    read    scenario=accel_only    uptime=4294967200
    Should Be Equal    ${result.stdout}    IMU ERROR warm-up timeout
    Should Contain X Times    ${result.stderr}    read 0x6a 0x1e 8 1    50
    Should End With    ${result.stderr}    ${STOP}
    ${result}=    Run Simulated IMU    1    read    scenario=status
    Should Be Equal    ${result.stdout}    IMU ERROR warm-up transfer failed
    Should End With    ${result.stderr}    ${STOP}

Interrupted Stream Never Repeats The Previous Sample
    [Tags]    imu-offline
    FOR    ${fault}    IN    gyro_only    short_burst
        ${result}=    Run Simulated IMU    1    stream    3    scenario=${fault}
        ${detail}=    Set Variable If    $fault == 'gyro_only'    timeout    transfer failed
        Should Be Equal    ${result.stdout}    ${SAMPLE}\nIMU ERROR sample 2 ${detail}
        Should End With    ${result.stderr}    ${STOP}
    END

Failure To Stop The Accelerometer Still Stops The Gyro
    [Tags]    imu-offline
    ${result}=    Run Simulated IMU    1    read    scenario=shutdown
    Should Be Equal    ${result.stdout}    ${SAMPLE}\nIMU ERROR final power-down failed
    Should End With    ${result.stderr}    write 0x6a 0x10 8 1 0x00\nwrite 0x6a 0x11 8 1 0x00\nread 0x6a 0x11 8 1\nwait 5

Motion Check Requires A Gravity Reversal And Gyro Response
    [Tags]    imu-offline
    ${start}=    Evaluate    [(i*100, 0, 0, 980, 0, 0, 0) for i in range(100)]
    ${still}=    Evaluate    [(10100+i*100, 0, 0, 980, 0, 0, 0) for i in range(100)]
    Run Keyword And Expect Error    *Expected a flip*    Check Flip Response    ${start}    ${still}
    ${flip}=    Evaluate    [(10100+i*100, 0, 0, -990, 0, 0, 0) for i in range(100)]
    Run Keyword And Expect Error    *Expected a flip*    Check Flip Response    ${start}    ${flip}
    ${early}=    Evaluate    $start[:35] + [(3500, 0, 970, 0, 60000, 0, 0)] + $start[36:]
    Check Flip Response    ${early}    ${flip}
    ${late}=    Evaluate    $still[:10] + [(11100, 0, 970, 0, 60000, 0, 0)] + $flip[11:]
    Check Flip Response    ${start}    ${late}
    ${moving}=    Evaluate    $late[:-1] + [(20000, 0, 0, -990, 55000, 0, 0)]
    Run Keyword And Expect Error    *Outside stationary limits*    Check Flip Response    ${start}    ${moving}
    Run Keyword And Expect Error    *interval between motion streams*    Check Flip Response    ${start}    ${start}

Calibration Recovers Tilted Axis Gains Offsets And Stationary Gyro Bias
    [Tags]    imu-offline
    ${poses}=    Create Dictionary
    FOR    ${xyz}    IN    (980,0,198.9974874)    (-980,0,-198.9974874)    (0,1000,0)    (0,-1000,0)    (0,0,1000)    (0,0,-1000)
        ${vector}=    Evaluate    tuple(xyz / gain + bias for xyz, gain, bias in zip(${xyz}, (1.01, 0.99, 1.02), (12, -9, 3)))
        ${rows}=    Evaluate    [(100*i,) + $vector + (100, -125, 45) for i in range(50)]
        Record Pose    ${poses}    ${rows}
    END
    ${fit}=    Fit Calibration    ${poses}
    ${errors}=    Validate Calibration    ${poses}    ${fit}
    FOR    ${key}    ${expected}    IN    accel_bias_mg    (12,-9,3)    accel_gain    (1.01,0.99,1.02)    gyro_bias_mdps    (100,-125,45)
        ${delta}=    Evaluate    max(abs(a-b) for a,b in zip($fit[$key], ${expected}))
        Should Be True    $delta < 0.00001
    END
    ${poses}[-Z][-1]=    Evaluate    (4900,0,0,-800,100,-125,45)
    Run Keyword And Expect Error    *held-out readings failed*    Validate Calibration    ${poses}    ${fit}

Calibration Rejects Motion Tilt Duplicates And Missing Directions
    [Tags]    imu-offline
    ${poses}=    Create Dictionary
    ${flat}=    Evaluate    [(i*100,0,0,1000,0,0,0) for i in range(50)]
    ${tilt}=    Evaluate    [(i*100,700,0,700,0,0,0) for i in range(50)]
    ${moving}=    Evaluate    $flat[:-1] + [(4900,0,0,1000,0,12000,0)]
    Run Keyword And Expect Error    *Motion detected*    Record Pose    ${poses}    ${moving}
    Run Keyword And Expect Error    *off axis*    Record Pose    ${poses}    ${tilt}
    Record Pose    ${poses}    ${flat}
    Run Keyword And Expect Error    *already captured*    Record Pose    ${poses}    ${flat}
    Run Keyword And Expect Error    *both signs*    Fit Calibration    ${poses}

Interrupted Calibration Restores Only The Specified Session
    [Tags]    imu-offline
    ${session}=    Set Variable    20000101T010000000000Z
    ${root}=    Evaluate    pathlib.Path(tempfile.mkdtemp(dir=$OUTPUT_DIR))    modules=pathlib,tempfile
    ${folder}=    Evaluate    $root / $session
    Create Directory    ${folder}
    ${poses}=    Create Dictionary
    ${flat}=    Evaluate    [[i*100,0,0,1000,0,0,0] for i in range(50)]
    Record Pose    ${poses}    ${flat}    ${folder}
    ${path}    ${saved}=    Resume Calibration    ${root}    ${session}
    Should Be Equal    ${poses}    ${saved}
    Run Keyword And Expect Error    *timestamp*    Resume Calibration    ${root}    ../old
    Remove Directory    ${root}    recursive=True

Calibrate Six Gravity Directions And Gyro Zero Rate
    [Tags]    imu-calibrate
    Verify Board Identity
    ${folder}    ${poses}=    Open Calibration Session    ${OUTPUT DIR}
    WHILE    len($poses) < 6
        Wait For Pose    ${poses}
        ${raw}=    Run Shell Command    imu stream 50 raw
        ${rows}=    Check Sample Rows    ${raw}    50    raw=True
        TRY
            Record Pose    ${poses}    ${rows}    ${folder}
        EXCEPT    AS    ${reason}
            Log To Console    Retry. ${reason}
        END
    END
    ${fit}=    Fit Calibration    ${poses}
    ${validation}=    Validate Calibration    ${poses}    ${fit}
    Save Calibration    ${folder}    ${fit}    ${validation}

Board Lists IMU In FinSH Help
    [Tags]    imu-live
    ${help}=    Run Shell Command    help
    Should Match Regexp    ${help}    (?m)^ *imu +-

Board Returns Two Fresh IMU Identities
    [Tags]    imu-live
    Verify Board Identity

Stationary Board Returns One Sample Then Fifty Then One
    [Tags]    imu-samples
    Verify Board Identity
    FOR    ${command}    ${count}    IN    imu read    1    imu stream 50    50    imu read    1
        ${out}=    Run Shell Command    ${command}
        ${rows}=    Check Sample Rows    ${out}    ${count}
        Check Stationary Samples    ${rows}
    END

Board Applies The Archived Fit To The Same Sample
    [Tags]    imu-samples
    Verify Board Identity
    ${status}=    Run Shell Command    imu cal
    Should Be Equal    ${status}    ${CAL_STATUS}
    ${pair}=    Run Shell Command    imu read both
    Check Paired Reading    ${pair}
    ${raw}=    Run Shell Command    imu stream 5 raw
    ${rows}=    Check Sample Rows    ${raw}    5    raw=True
    Check Stationary Samples    ${rows}

Operator Flip Reverses Gravity And Registers Rotation
    [Tags]    imu-motion
    Verify Board Identity
    ${first}    ${second}=    Capture Guided Flip
    ${start}=    Check Sample Rows    ${first}    100
    ${finish}=    Check Sample Rows    ${second}    100
    Check Flip Response    ${start}    ${finish}

*** Keywords ***
Check Paired Reading
    [Arguments]    ${output}
    ${lines}=    Split To Lines    ${output}
    Length Should Be    ${lines}    2
    ${raw}=    Check Sample Rows    ${lines}[0]    1    raw=True
    ${corrected}=    Check Sample Rows    ${lines}[1]    1
    Check Firmware Correction    ${RECORD}    ${raw}    ${corrected}

Verify Board Identity
    FOR    ${i}    IN RANGE    2
        ${out}=    Run Shell Command    imu probe
        Should Be Equal    ${out}    ${SUCCESS}    ignore_case=True
    END

Check Command
    [Arguments]    ${replies}    ${rc}    ${expected}    ${transactions}    @{args}    ${uptime}=100
    ${result}=    Run Simulated IMU    ${rc}    @{args}    replies=${replies}    uptime=${uptime}
    Should Be Equal    ${result.stdout}    ${expected}
    Should Be Equal    ${result.stderr}    ${transactions}

Run Simulated IMU
    [Arguments]    ${rc}    @{args}    ${replies}=0x70    ${uptime}=100    ${scenario}=normal    ${input_file}=${None}
    IF    not ${compiled}
        ${dir}    ${file}=    Split Path    ${RTCONFIG}
        ${build}=    Run Process    gcc    -std\=c99    -Wall    -Wextra    -Werror
        ...    -I${CURDIR}/imu_fake    -I${dir}    ${CURDIR}/imu_fake/bus.c    ${CURDIR}/../src/rtt/src/drv_imu.c
        ...    -o    ${COMMAND}
        Should Be Equal As Integers    ${build.rc}    0    ${build.stderr}
        Set Suite Variable    ${compiled}    ${True}
    END
    ${result}=    Run Process    ${COMMAND}    @{args}
    ...    env:IMU_REPLIES=${replies}    env:IMU_UPTIME_MS=${uptime}    env:IMU_SCENARIO=${scenario}
    ...    stdin=${input_file}    timeout=3s    on_timeout=kill
    Should Be Equal As Integers    ${result.rc}    ${rc}    ${result.stdout}\n${result.stderr}
    RETURN    ${result}
