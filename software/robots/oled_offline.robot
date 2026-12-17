*** Settings ***
Documentation    Run the six diagnostic commands against a fake HAL, then replay their UART output in oled.robot.
Library          Process
Library          String
Suite Setup      Compile Diagnostic

*** Variables ***
${COMMAND}    ${OUTPUT DIR}/oled_command
${WINDOW}     W 2a 00 c8 01 07\nW 2b 00 c8 01 07

*** Test Cases ***
Minimal Pulse Uses The Baseline Clock And No Frame Data
    Check Command Only Pulse    minimal    12000000    0

Slow Pulse Keeps One MHz Across Reads
    Check Command Only Pulse    minimal-slow    1000000    0

Mode Three Changes Both Clock Fields At One MHz
    Check Command Only Pulse    minimal-mode3    1000000    1

Zero Brightness Readback Aborts Before White
    ${bad}=    Simulate    minimal    brightness    1
    Should Contain    ${bad.stdout}    OLED dim 0A=9c 0C=55 0D=08 52=00 (want 26)
    Should Not Contain    ${bad.stderr}    W 23
    Should Not Contain    ${bad.stdout}    LOOK NOW
    Replay    minimal    ${bad.stdout}    FAIL    START    YES

Frame Timing Needs Both A Register Transition And A Measured Period
    ${result}=    Simulate    te
    Should Contain    ${result.stderr}    W 22\nwait 70
    Should Contain    ${result.stderr}    R 0e\nW 35 00\nwait 600\nR 0e\nW 34\nwait 70\nR 0e
    Should Not Contain    ${result.stderr}    W 23
    Replay    te    ${result.stdout}    PASS    START    16.7
    Replay    te    ${result.stdout}    FAIL    START    MISS
    Replay    te    ${result.stdout}    FAIL    START    NO
    Replay    te    ${result.stdout}    FAIL    START    nan
    Replay    te    ${result.stdout}    SKIP    ${EMPTY}
    ${bad}=    Simulate    te    te    1
    Should Contain    ${bad.stdout}    active=00
    Replay    te    ${bad.stdout}    FAIL    START    16.7

Single Lane Sends Each Red Pixel High Byte First
    Check Square Transfer    single    1

Quad Lane Uses The Same Window And RGB565 Values
    Check Square Transfer    quad    4

Observer Can Decline Or Reject An Electrically Successful Test
    ${result}=    Simulate    minimal
    Replay    minimal    ${result.stdout}    SKIP    NO
    Replay    minimal    ${result.stdout}    FAIL    START    NO
    ${result}=    Simulate    single
    Replay    single    ${result.stdout}    FAIL    START    NO
    ${wrong}=    Replace String    ${result.stdout}    lanes=1    lanes=4
    Replay    single    ${wrong}    FAIL    START    YES

Bad Identity And Transfer Failures Leave Reset Held
    ${bad}=    Simulate    minimal-slow    id    1
    Should Not Contain    ${bad.stderr}    W 11
    ${bad}=    Simulate    single    ram    1
    Should Not Contain    ${bad.stderr}    W 29
    ${bad}=    Simulate    quad    layer    1
    Should Not Contain    ${bad.stderr}    W 29
    Replay    quad    ${bad.stdout}    FAIL    START    YES

Deadline Forces Blanking And Fails The Pulse
    ${bad}=    Simulate    minimal    deadline    1
    Should Contain    ${bad.stderr}    wait 600\nblank\nreset held
    Should Contain    ${bad.stdout}    OLED minimal TIMEOUT, reset held
    Replay    minimal    ${bad.stdout}    FAIL    START    YES

*** Keywords ***
Compile Diagnostic
    ${build}=    Run Process    gcc    -std\=gnu11    -Wall    -Wextra    -Werror
    ...    -Ioled_fake    oled_fake/bus.c    -o    ${COMMAND}    cwd=${CURDIR}
    Should Be Equal As Integers    ${build.rc}    0    ${build.stderr}

Simulate
    [Arguments]    ${mode}    ${fault}=none    ${rc}=0
    ${result}=    Run Process    ${COMMAND}    ${mode}    ${fault}    timeout=5s
    Should Be Equal As Integers    ${result.rc}    ${rc}    ${result.stderr}
    Should Contain X Times    ${result.stderr}    wait 1000\n    10
    Should Contain X Times    ${result.stderr}    reset held    1
    IF    ${rc} == 0
        Should Contain    ${result.stderr}    W 11\nwait 120\nW fe 00\nW c4 80\nW 3a 55\nW 36 00\nW 53 20
        Should Contain    ${result.stderr}    W 51 00\nW 28\nwait 1\nW 10\nwait 120\nreset held
    END
    RETURN    ${result}

Replay
    [Arguments]    ${mode}    ${transcript}    ${expected}    @{answers}
    ${result}=    Run Process    python3    test_oled.py    ${mode}    ${expected}    @{answers}
    ...    stdin=${transcript}    cwd=${CURDIR}    timeout=10s
    Should Be Equal As Integers    ${result.rc}    0    ${result.stderr}

Check Command Only Pulse
    [Arguments]    ${mode}    ${frequency}    ${clock}
    ${result}=    Simulate    ${mode}
    Should Contain    ${result.stderr}    limit 1800\ninit ${frequency} ${clock} ${clock}
    Should Not Match Regexp    ${result.stderr}    W (13|2a|2b)|R 2e|single |quad
    ${reads}=    Set Variable    R 0a\nR 0c\nR 0d\nR 52\nR 54\nR c4
    Should Contain X Times    ${result.stderr}    W 51 26    1
    Should Contain    ${result.stderr}    W 22\nwait 70\n${reads}\nW 29\nwait 70\n${reads}\nW 51 26\nwait 70\n${reads}\nW 23
    Should Contain    ${result.stderr}    W 23\nwait 600\nR 0d\nW 22\nW 51 00
    Replay    ${mode}    ${result.stdout}    PASS    START    YES

Check Square Transfer
    [Arguments]    ${mode}    ${lanes}
    ${result}=    Simulate    ${mode}
    Should Contain    ${result.stderr}    limit 6000\ninit 1000000 0 0 ${lanes}
    Should Contain    ${result.stderr}    black bytes 434312
    Should Contain X Times    ${result.stderr}    ${WINDOW}\n${mode} 8192 f800\nW 51 26    1
    Should Contain    ${result.stderr}    W 29\nwait 70
    Should Contain    ${result.stderr}    wait 530\nW 22
    Replay    ${mode}    ${result.stdout}    PASS    START    YES
