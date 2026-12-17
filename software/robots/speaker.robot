*** Settings ***
Documentation       Speaker firmware, captured PCM and optional guided listening test.
Library             OperatingSystem
Library             Process
Library             SpeakerChecks.py
Library             FinshConsole.py    ${PORT}    ${BAUD}
Suite Teardown      Close Console

*** Variables ***
${PROFILE}    isolated
${COMMAND}    ${OUTPUT DIR}/speaker_command
${PCM}        ${OUTPUT DIR}/speaker.pcm
${SOURCE}     ${CURDIR}/../src/rtt/src
${DRIVERS}    ${CURDIR}/../SiFli-SDK/rtos/rtthread/components/drivers
${READY}      SPEAKER READY rate=16000 hpf=300Hz sr=0x08
${DAC_DONE}   SPEAKER OK dac=1000Hz samples=16000 hpf=300Hz amp=off
${DONE}       SPEAKER OK tone=1000Hz samples=16000 hpf=300Hz amp=off
${PLAYBACK}   SPEAKER enabling amp with silent PCM\nSPEAKER starting PCM amp=on\n${DONE}
${COMPILED}   ${False}

*** Test Cases ***
Selected Firmware Links The Filtered Speaker And Makefile Console
    [Tags]    speaker-offline
    ${config}=    Get File    ${RTCONFIG}
    FOR    ${flag}    IN    BSP_ENABLE_AUD_CODEC    BSP_ENABLE_AUD_PRC
    ...    BSP_AUDPRC_TX0_DMA    FINSH_USING_MSH    BSP_USING_UART1    BSP_UART1_RX_USING_DMA
        Should Match Regexp    ${config}    (?m)^#define ${flag} 1$
    END
    Should Match Regexp    ${config}    (?m)^#define RT_SERIAL_DEFAULT_BAUDRATE ${BAUD}$
    Should Match Regexp    ${config}    (?m)^#define RT_CONSOLE_DEVICE_NAME "uart1"$
    Check Speaker Profile    ${config}
    ${dir}    ${file}=    Split Path    ${RTCONFIG}
    ${map}=    Get File    ${dir}/main.map
    IF    $PROFILE == 'main'
        Should Match Regexp    ${map}    (?m)^__fsym___cmd_audio_test +.*speaker_test[.]o$
        Should Match Regexp    ${map}    (?m)^drv_sensors_init +.*drv_sensors[.]o$
    ELSE
        Should Match Regexp    ${config}    (?m)^#define BSP_UART1_TX_USING_DMA 1$
        Should Not Match Regexp    ${config}    (?m)^#define (BSP_AUDPRC_RX0_DMA|BSP_USING_(PDM|I2C|LCD|TOUCHD|PWM|UART2|ADC)) 1$
        Should Not Match Regexp    ${map}    (?m)^LOAD .*/(display_test|drv_display|bsp_lcd_tp|drv_imu|drv_sensors|drv_pdm_audio)[.]o$
        Should Not Match Regexp    ${map}    (?m)^(BSP_PIN_LCD|BSP_PIN_Touch|__fsym___cmd_oled) +
    END
    Should Match Regexp    ${map}    (?m)^__fsym___cmd_speaker +.*speaker_test[.]o$
    Should Match Regexp    ${map}    (?m)^rt_bf0_audio_codec_init +.*drv_audcodec_m[.]o$
    Should Match Regexp    ${map}    (?m)^HAL_AUDPRC_TxHalfCpltCallback +.*drv_audprc[.]o$
    Should Match Regexp    ${map}    (?m)^drv_audio_hpf_process_s16 +.*drv_audio[.]o$
    FOR    ${bin}    IN    main.bin    bootloader/bootloader.bin    ftab/ftab.bin
        File Should Not Be Empty    ${dir}/${bin}
    END

Status And Invalid Commands Never Start Playback
    [Tags]    speaker-offline
    ${out}=    Run Speaker    normal    0    status
    Should Be Equal    ${out.stdout}    ${READY}
    Should Be Equal    ${out.stderr}    find audprc\nfind audcodec\nopen audprc 2\nopen audcodec 2\nend sr=08 writes=0
    FOR    ${args}    IN    ${EMPTY}    reset    tone 100    status extra
        ${words}=    Evaluate    $args.split()
        ${out}=    Run Speaker    normal    1    @{words}
        Should Be Equal    ${out.stdout}    Usage: speaker status | speaker dac | speaker tone
        Should Be Equal    ${out.stderr}    end sr=08 writes=0
    END

DAC Only Sends Filtered PCM With Q2 Held Low
    [Tags]    speaker-offline
    ${out}=    Run Speaker    normal    0    dac
    Should Be Equal    ${out.stdout}    SPEAKER starting PCM amp=off\n${DAC_DONE}
    Should Start With    ${out.stderr}    sr 08\n
    Should Not Contain    ${out.stderr}    sr 0c
    Should End With    ${out.stderr}    end sr=08 writes=103
    Check Filtered Tone    ${PCM}
    FOR    ${scenario}    IN    no-dma    unmute    stall    short    late    stop
        ${out}=    Run Speaker    ${scenario}    1    dac
        Should Contain    ${out.stdout}    SPEAKER ERROR
        Should Not Contain    ${out.stderr}    sr 0c
    END

Boot Banner During Playback Is A Failure Even If The Prompt Returns
    [Tags]    speaker-offline
    ${boot}=    Catenate    SEPARATOR=\n
    ...    [I/drv.audcodec] codec dac mute set:0    SFBL
    ...    Serial:c2,Chip:4,Package:3,Rev:3  Reason:00000080    Speaker ready.
    Run Keyword And Expect Error    LOWBAT reset*    Check Playback Response    ${boot}    ${DONE}
    Run Keyword And Expect Error    Board rebooted*    Check Playback Response    SFBL    ${DAC_DONE}
    Run Keyword And Expect Error    Playback did not complete*    Check Playback Response    SPEAKER ERROR    ${DONE}
    Check Playback Response    ${PLAYBACK}    ${DONE}

Tone Writes Filtered PCM And Stops With Q3 High
    [Tags]    speaker-offline
    ${out}=    Run Speaker    normal    0    tone
    Should Be Equal    ${out.stdout}    ${PLAYBACK}
    ${trace}=    Catenate    SEPARATOR=\n
    ...    sr 08    find audprc    find audcodec    open audprc 2    open audcodec 2
    ...    output audcodec 0    pcm audcodec 1 1 16000 16    output audprc 0    rate audprc 1 16000 16000
    ...    route audprc 8 ff 5050    route audprc 4 ff 5050    half audprc 320    pcm audprc 0 1 16000 16
    ...    volume audcodec -24    mute audcodec 1    start audcodec 100    callback audprc 1    start audprc 100
    ...    dma ready    mute audcodec 0    delay 30    sr 0c    delay 30    sr 08    callback audprc 0
    ...    mute audcodec 1    stop audprc 100    stop audcodec 100    end sr=08 writes=103
    Should Be Equal    ${out.stderr}    ${trace}
    Check Filtered Tone    ${PCM}

Consecutive Tones Are Independent And Preserve Other Rails
    [Tags]    speaker-offline
    ${out}=    Run Speaker    repeat    0    tone
    Should Be Equal    ${out.stdout}    ${PLAYBACK}\n${PLAYBACK}
    Check Filtered Tone    ${PCM}    2
    ${out}=    Run Speaker    preserve    0    tone
    Should Contain    ${out.stderr}    sr 0e\ndelay 30\nsr 0a
    Should End With    ${out.stderr}    end sr=0a writes=103

Missing Devices And Startup Failures Keep The Amplifier Off
    [Tags]    speaker-offline
    FOR    ${scenario}    IN    missing-prc    missing-codec    open    configure    start    no-dma    unmute    amp
        ${out}=    Run Speaker    ${scenario}    1    tone
        Should Contain    ${out.stdout}    SPEAKER ERROR start=
        Should Not Contain    ${out.stderr}    sr 0c
        Should End With    ${out.stderr}    end sr=08 writes=0
        IF    $scenario in ('configure', 'start')
            Should Contain    ${out.stderr}    shutdown audprc
        END
        IF    $scenario in ('start', 'no-dma', 'unmute', 'amp')
            Should Contain    ${out.stderr}    stop audcodec 100
        END
    END

Write Errors Missed Deadlines And Stop Errors Cannot Report Success
    [Tags]    speaker-offline
    FOR    ${scenario}    IN    stall    short    late    stop
        ${out}=    Run Speaker    ${scenario}    1    tone
        Should Contain    ${out.stdout}    SPEAKER ERROR
        Should Contain    ${out.stderr}    sr 0c
        Should Contain    ${out.stderr}    sr 08\ncallback audprc 0\nmute audcodec 1\nstop audprc 100\nstop audcodec 100\nend sr=08
    END

High Pass Rejects Bass And Has Its Half Power Point At 300 Hz
    [Tags]    speaker-offline
    Compile Speaker Fixture
    FOR    ${hz}    ${min}    ${max}    IN    100    -19.3    -19.0    300    -3.02    -3.00    1000    -0.05    0.0
        ${db}=    Measure Filter Gain    ${COMMAND}    ${hz}
        Should Be True    ${min} <= ${db} <= ${max}
    END

Full Scale Steps Settle To Zero And Cross Block Boundaries
    [Tags]    speaker-offline
    Compile Speaker Fixture
    Check Filter Steps    ${COMMAND}

Microphone Cue Capture And Replay Follow The Requested Schedule
    [Tags]    mic-offline
    ${dir}    ${file}=    Split Path    ${RTCONFIG}
    ${map}=    Get File    ${dir}/main.map
    Should Match Regexp    ${map}    (?m)^__fsym___cmd_mic_test +.*mic_test[.]o$
    Should Match Regexp    ${map}    (?m)^mic_start +.*drv_mic[.]o$
    Should Match Regexp    ${map}    (?m)^board_mic_clock +.*bsp_pinmux[.]o$
    ${out}=    Run Speaker    normal    0    mic_test
    Should End With    ${out.stdout}    MIC OK samples=48000 rate=16000 hpf=300Hz amp=off
    Should Contain    ${out.stderr}    cue ended 1090
    Should Contain    ${out.stderr}    clock on 1560\ncapture 1590\nclock off 4590 halves=606
    Should Contain    ${out.stderr}    released\nend sr=08
    Check Recorded Playback    ${PCM}

Microphone Failures Stop Capture And Never Replay Partial Data
    [Tags]    mic-offline
    FOR    ${fault}    IN    oom    short    mic-start    mic-stall    mic-stop    wrong-clock    flat    replay-short
        ${out}=    Run Speaker    ${fault}    1    mic_test
        Should Contain    ${out.stdout}    MIC ERROR
        Should Not Contain    ${out.stdout}    MIC OK
        Should Contain    ${out.stderr}    end sr=08
        IF    $fault != 'oom'    Should Contain    ${out.stderr}    released
        IF    $fault in ('mic-stall', 'mic-stop', 'wrong-clock', 'flat')
            Should Contain    ${out.stderr}    clock off
            Should End With    ${out.stderr}    end sr=08 writes=103
        END
    END

Listener Recognizes Their Recording After The Cue
    [Tags]    mic-live
    ${config}=    Get File    ${RTCONFIG}
    Check Speaker Profile    ${config}
    Should Match Regexp    ${config}    (?m)^#define RT_SERIAL_DEFAULT_BAUDRATE ${BAUD}$
    ${before}=    Run Shell Command    speaker status
    Should Be Equal    ${before}    ${READY}
    Wait For Recording
    ${out}=    Run Shell Command    mic_test    timeout=15
    Check Playback Response    ${out}    MIC OK samples=48000 rate=16000 hpf=300Hz amp=off
    ${after}=    Run Shell Command    speaker status
    Should Be Equal    ${after}    ${READY}
    Record Voice Result

Listener Confirms One Clear Tone Followed By Silence
    [Tags]    speaker-live
    ${config}=    Get File    ${RTCONFIG}
    Check Speaker Profile    ${config}
    Should Match Regexp    ${config}    (?m)^#define RT_SERIAL_DEFAULT_BAUDRATE ${BAUD}$
    ${before}=    Run Shell Command    speaker status
    Should Be Equal    ${before}    ${READY}
    ${dac}=    Run Shell Command    speaker dac
    Check Playback Response    ${dac}    ${DAC_DONE}
    Log To Console    DAC transfer completed with the amplifier disabled.
    ${armed}=    Wait For Listener
    TRY
        ${out}=    Run Shell Command    speaker tone
        Check Playback Response    ${out}    ${DONE}
    FINALLY
        IF    ${armed}    Record BAT Capture
    END
    ${after}=    Run Shell Command    speaker status
    Should Be Equal    ${after}    ${READY}
    Record Listening Result

*** Keywords ***
Check Speaker Profile
    [Arguments]    ${config}
    Should Not Match Regexp    ${config}    (?m)^#define (APP_CO5300_DISPLAY_TEST|APP_LSM6DSV_IMU_TEST) 1$
    IF    $PROFILE == 'main'
        Should Not Match Regexp    ${config}    (?m)^#define APP_SPEAKER_TEST 1$
    ELSE
        Should Be Equal    ${PROFILE}    isolated
        Should Match Regexp    ${config}    (?m)^#define APP_SPEAKER_TEST 1$
    END

Compile Speaker Fixture
    IF    not ${COMPILED}
        ${profile_flag}=    Set Variable If    $PROFILE == 'main'    -DBSP_USING_BOARD_SF32LB52_CUSTOM    -DAPP_SPEAKER_TEST
        ${build}=    Run Process    gcc    -std\=c11    -O2    -Wall    -Wextra    -Werror    ${profile_flag}
        ...    -I${CURDIR}/speaker_fake    -I${SOURCE}    -I${DRIVERS}/include    -I${DRIVERS}/audio
        ...    ${CURDIR}/speaker_fake/output.c    ${SOURCE}/drv_audio.c    ${SOURCE}/speaker_test.c    ${SOURCE}/mic_test.c    -lm    -o    ${COMMAND}
        Should Be Equal As Integers    ${build.rc}    0    ${build.stderr}
        Set Suite Variable    ${COMPILED}    ${True}
    END

Run Speaker
    [Arguments]    ${scenario}    ${rc}    @{args}
    Compile Speaker Fixture
    ${result}=    Run Process    ${COMMAND}    @{args}    env:SCENARIO=${scenario}    env:PCM=${PCM}
    ...    timeout=3s    on_timeout=kill
    Should Be Equal As Integers    ${result.rc}    ${rc}    ${result.stdout}\n${result.stderr}
    RETURN    ${result}
