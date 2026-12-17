*** Settings ***
Documentation       GLO132-D-M2003 panel diagnostics over the RT-Thread shell.
Library             OledConsole.py    ${PORT}    ${BAUD}
Library             Collections
Library             OperatingSystem
Suite Teardown      Close Console

*** Variables ***
${PORT}             /dev/ttyACM0
${BAUD}             1000000
${PULSE}            a dim white pulse lasting 600 ms
${SQUARE}           a 64 by 64 red square near the center on black for about 600 ms
${COLORS}           a red center patch followed by full-screen red, green, blue and white

*** Test Cases ***
Custom Board Uses The 466 By 466 CO5300
    [Tags]    config
    ${header}=    Get File    ${RTCONFIG}
    Should Match Regexp    ${header}    (?m)^#define LCD_USING_CO5300 1$
    Should Match Regexp    ${header}    (?m)^#define LCD_HOR_RES_MAX 466$
    Should Match Regexp    ${header}    (?m)^#define LCD_VER_RES_MAX 466$
    Should Not Match Regexp    ${header}    (?m)^#define (BSP_USING_BUILTIN_LCD|LCD_USING_RM69090) 1$

CO5300 Responds And Retains SPI Writes Across Sleep Out
    [Tags]    dark
    ${lines}=    Dark Probe
    Check Identity And SPI    ${lines}

Quad Frames Agree With Single Line Center Samples
    [Tags]    dark
    ${lines}=    Dark Probe
    Check Pixel Samples    ${lines}

Panel Enters Forced Black Before Scanning
    [Tags]    dark
    ${lines}=    Dark Probe
    Check Phase Order    ${lines}    display-off    forced-black    scanning    dim    color-level
    Check Registers    ${lines}    display-off     98    00    00
    Check Registers    ${lines}    forced-black    98    08    00
    Check Registers    ${lines}    scanning        9c    08    00

Panel Reports 15 And 70 Percent Brightness Under Forced Black
    [Tags]    dark
    ${lines}=    Dark Probe
    Check Registers    ${lines}    dim            9c    08    26
    Check Registers    ${lines}    color-level    9c    08    b2

Forced White Pulse Is Visible And Clears
    [Tags]    visual    pulse
    ${lines}=    Run Visible Test    pulse    ${PULSE}
    Check Visible Startup    ${lines}    26
    List Should Contain Value    ${lines}    OLED LOOK NOW - dim white for 600 ms
    List Should Contain Value    ${lines}    OLED 0D forced=10 normal=00
    Confirm Visible Result    ${PULSE}

RGB565 Test Sequence Is Visible In Order And Clears
    [Tags]    visual    colors
    ${lines}=    Run Visible Test    colors    ${COLORS}
    Check Visible Startup    ${lines}    b2
    List Should Contain Value    ${lines}    OLED LOOK NOW - red patch, red, green, blue, white
    ${frames}=    Evaluate    [line for line in $lines if line.startswith("OLED color ")]
    ${expected}=    Create List    OLED color f800    OLED color 07e0    OLED color 001f    OLED color ffff    OLED color 0000
    Lists Should Be Equal    ${frames}    ${expected}
    Confirm Visible Result    ${COLORS}

White Without RAM After Display On
    [Tags]    visual    minimal
    Check Minimal Pulse    minimal    0    12000000    2000000

White Without RAM At One MHz
    [Tags]    visual    minimal-slow
    Check Minimal Pulse    minimal-slow    0    1000000    1000000

White Without RAM At One MHz In Mode Three
    [Tags]    visual    minimal-mode3
    Check Minimal Pulse    minimal-mode3    3    1000000    1000000

Vertical Frame Timing Is Present On The Panel TE Pin
    [Tags]    scope    te
    ${lines}=    Capture With Scope    te    TE    R26 pad 1
    Check Isolated Startup    ${lines}    0    12000000    2000000
    Check Phase Order    ${lines}    forced-black    scanning
    Check Registers    ${lines}    forced-black    98    08    00
    Check Registers    ${lines}    scanning        9c    08    00
    # RDDSM D7 enables TE, D6 selects horizontal pulses. D0 is a DSI flag.
    Should Match Regexp    ${lines}[-2]    ^OLED TE 0E before=[04][01] active=8[01] after=[04][01] hold=600ms$
    Record TE Period

Red Square Is Visible Over IO0 And Clears
    [Tags]    visual    single
    Check Red Square    single    1    02

Red Square Is Visible Over Four Lanes And Clears
    [Tags]    visual    quad
    Check Red Square    quad    4    32

Scope RESET And VCI Enable During Dark Probe
    [Tags]    scope    scope-enable
    Measure Dark Signal    VCI_EN    R56 pad 1

Scope RESET And Display Logic Supply During Dark Probe
    [Tags]    scope    scope-1v8
    Measure Dark Signal    1V8_circuit    R57 pad 2

Scope RESET And Regulator Output During Dark Probe
    [Tags]    scope    scope-source
    Measure Dark Signal    +1V8    C10 pad 1

Scope RESET And VBAT During White Pulse
    [Tags]    scope    scope-vbat
    Measure Pulse Supply    VBAT    C40 pad 1    3.4    5.5

Scope RESET And VDD33 During White Pulse
    [Tags]    scope    scope-vdd33
    Measure Pulse Supply    VDD33    C37 pad 1    3.25    3.35

*** Keywords ***
Check Minimal Pulse
    [Arguments]    ${command}    ${mode}    ${write}    ${read}
    ${lines}=    Run Visible Test    ${command}    ${PULSE}
    Check Isolated Startup    ${lines}    ${mode}    ${write}    ${read}
    Check Phase Order    ${lines}    forced-black    scanning    dim
    Check Registers    ${lines}    forced-black    98    08    00
    Check Registers    ${lines}    scanning        9c    08    00
    Check Registers    ${lines}    dim             9c    08    26
    Should Be Equal    ${lines}[-3]    OLED LOOK NOW - dim white for 600 ms
    Should Be Equal    ${lines}[-2]    OLED 0D forced=10 black=08
    Confirm Visible Result    ${PULSE}

Check Red Square
    [Arguments]    ${command}    ${lanes}    ${opcode}
    ${lines}=    Run Visible Test    ${command}    ${SQUARE}
    Check Isolated Startup    ${lines}    0    1000000    1000000
    Check Phase Order    ${lines}    before-on    display-on
    List Should Contain Value    ${lines}    OLED clearing background on IO0, keep watching
    List Should Contain Value    ${lines}    OLED square lanes=${lanes} opcode=${opcode} origin=200,200 size=64x64 rgb565=f800
    Check Registers    ${lines}    before-on     98    00    26
    Check Registers    ${lines}    display-on    9c    00    26
    Should Be Equal    ${lines}[-3]    OLED LOOK NOW - red square for 600 ms
    Confirm Visible Result    ${SQUARE}

Check Isolated Startup
    [Arguments]    ${lines}    ${mode}    ${write}    ${read}
    Check Countdown    ${lines}
    List Should Contain Value    ${lines}    OLED SPI mode=${mode} write=${write} read=${read}
    List Should Contain Value    ${lines}    OLED ID=331100

Measure Dark Signal
    [Arguments]    ${signal}    ${pad}
    ${lines}=    Capture With Scope    probe    ${signal}    ${pad}
    Record Scope Readings    ${signal}    steady near 1.8 V before RESET rises and throughout the test
    Check Identity And SPI    ${lines}
    Check Phase Order    ${lines}    display-off    forced-black    scanning    dim    color-level
    Check Registers    ${lines}    scanning    9c    08    00

Measure Pulse Supply
    [Arguments]    ${rail}    ${pad}    ${low}    ${high}
    ${lines}=    Capture With Scope    pulse    ${rail}    ${pad}
    ${minimum}    ${maximum}=    Record Scope Readings    ${rail}    nominally steady during the pulse
    Should Be True    ${low} <= ${minimum} <= ${maximum} <= ${high}    ${rail} outside ${low}–${high} V. Review the trace and measurement uncertainty.
    Check Visible Startup    ${lines}    26
    List Should Contain Value    ${lines}    OLED LOOK NOW - dim white for 600 ms
    List Should Contain Value    ${lines}    OLED 0D forced=10 normal=00


Check Identity And SPI
    [Arguments]    ${lines}
    List Should Contain Value    ${lines}    OLED ID=331100
    List Should Contain Value    ${lines}    OLED C4 before sleep-out=80 after=80

Check Phase Order
    [Arguments]    ${lines}    @{expected}
    ${actual}=    Evaluate    [line.split()[1] for line in $lines if line.startswith("OLED ") and " 0A=" in line]
    Lists Should Be Equal    ${actual}    ${expected}

Check Registers
    [Arguments]    ${lines}    ${phase}    ${power}    ${mode}    ${brightness}
    List Should Contain Value    ${lines}    OLED ${phase} 0A=${power} 0C=55 0D=${mode} 52=${brightness} (want ${brightness}) 54=20 C4=80

Check Countdown
    [Arguments]    ${lines}
    ${countdown}=    Evaluate    [line for line in $lines if line.startswith("OLED starts in ")]
    ${expected}=    Evaluate    [f"OLED starts in {i}" for i in range(10, 0, -1)]
    Lists Should Be Equal    ${countdown}    ${expected}

Check Visible Startup
    [Arguments]    ${lines}    ${brightness}
    Check Countdown    ${lines}
    Check Identity And SPI    ${lines}
    Check Phase Order    ${lines}    before-on    display-on
    Check Registers    ${lines}    before-on     98    00    00
    Check Registers    ${lines}    display-on    9c    00    ${brightness}
