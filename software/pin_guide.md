Display CO5300
PA0 Reset
PA1 VCI_EN
PA2 TE
PA3 CS 
PA4 CLK 
PA5 IO0 
PA6 IO1
PA7 IO2
PA8 IO3
PA9 LOAD_SWITCH_DISPLAY+TOUCH

Touch CST820
PA41 SDA
PA42 SCL
PA43 INT
PA44 RESET

NOR Flash XT25F128FWOIGT-W
PA12 CS#
PA13 IO1
PA14 IO2
PA15 IO0
PA16 SCK
PA17 IO3

Microphone IM68D121JV01XTMA1
PA10 CLK
PA11 DATA

Debug UART-USB-C bridge MCP2221AT-I/ML
PA18 RXD
PA19 TXD
Demux Q3 *RESET

32.768 kHz crystal
PA22 in1
PA23 in2

I2C - PPG heart rate (MAX30101EFD+T), Barometer (BMP581), Magnetometer (BMM350), IMU (LSM6DSV)
PA29 SCL
PA30 SDA
Demux Q1 pull-up resistor load switch

GNSS MAX-M10M-20B
PA26 RXD
PA27 TIMEPULSE
PA28 TXD
Demux Q5 load switch
Demux Q6 External Interrupt
Demux Q7 RESET

LRA driver DRV8601DRBR
PA20 LRA input
Demux Q4 EN
Target frequency 240 kHz
Absolute max duty cycle 0.915, use 0.9 or less.

Output demux 74HC595BQ,115
PA31 DS
PA32 STCP
PA33 SHCP
Demux has following outputs:
Q1 - PA29 & PA30 I2C pull-up resistor load switch 
Q2 - Speaker amplifier PAM8013AKR enable
Q3 - Debug (MCP2221AT-I/ML) *RESET
Q4 - LRA_EN
Q5 - GNSS load switch
Q6 - GNSS External Interrupt
Q7 - GNSS RESET

Speaker: MCU DAC -> Class D amplifier PAM8013AKR -> Speaker CMS-151125-18S-X8
DACP INP
DACN INN
Demux EN
Need minimum 300 Hz digital high pass filter

Interrupts to MCU:
PA24 Magnetometer
PA25 Barometer
PA26 GNSS RXD
PA27 GNSS TIMEPULSE
PA34 button_1
PA35 button_2
PA36 button_3
PA37 button_4
PA38 button_5
PA39 IMU
PA40 PPG
PA43 Touch

Bluetooth ANT pin in use
