*** Comments ***
Phase 1 simulation tests: run the real firmware (build/app.elf) on a
simulated Nucleo-F446RE and check what it does from the outside, the way
you would with a terminal and a logic analyzer.

These are the Phase 1 checks that still apply after Phase 2 (LED, clock,
start-up text, IMU on SPI). Since Phase 2 the firmware sends binary frames
instead of text lines, so the sample checks moved to renode/phase2.robot,
and the echo is gone (USART2 receive is not used any more). This board has
no SD card: the firmware notices and carries on without logging.

Run from the repository root, after building:
    renode-test renode/phase1.robot

These tests prove logic, not timing: Renode does not model clock-accurate
execution, so measure timing on the real board.

*** Settings ***
Suite Setup         Load Models
Suite Teardown      Teardown
Test Setup          Reset Emulation
Test Teardown       Test Teardown
Resource            ${RENODEKEYWORDS}

*** Variables ***
${ROOT}             ${CURDIR}/..
${ELF}              ${ROOT}/build/app.elf

*** Keywords ***
Load Models
    [Documentation]         Start Renode, then compile our IMU model once for the whole suite.
    Setup
    Execute Command         include @${ROOT}/renode/models/ICM42688P.cs

Create Nucleo
    Execute Command         mach create "nucleo-f446re"
    Execute Command         machine LoadPlatformDescription @${ROOT}/renode/nucleo_f446re.repl
    Execute Command         sysbus LoadELF @${ELF}
    Create Terminal Tester  sysbus.usart2           timeout=5

Run For Seconds
    [Arguments]             ${seconds}
    Execute Command         emulation RunFor "${seconds}"

LED Should Be
    [Arguments]             ${expected}
    ${state}=               Execute Command         sysbus.gpioPortA.LD2 State
    Should Be Equal         ${state.strip()}        ${expected}

Read Register
    [Arguments]             ${address}
    ${value}=               Execute Command         sysbus ReadDoubleWord ${address}
    ${value}=               Convert To Integer      ${value.strip()}
    RETURN                  ${value}

*** Test Cases ***
LED LD2 Blinks
    Create Nucleo
    Create LED Tester       sysbus.gpioPortA.LD2    defaultTimeout=2
    Start Emulation
    Assert LED State        true
    Assert LED State        false
    Assert LED State        true

LED LD2 Blinks At 1 Hz
    [Documentation]         500 ms on, 500 ms off. The simulation is paused and advanced in
    ...                     steps of simulated time, and the LED is checked at each instant.
    Create Nucleo
    Run For Seconds         0.1
    LED Should Be           False       # t = 0.1 s: starts off
    Run For Seconds         0.3
    LED Should Be           False       # t = 0.4 s: still off
    Run For Seconds         0.2
    LED Should Be           True        # t = 0.6 s: on (toggled at 0.5 s)
    Run For Seconds         0.3
    LED Should Be           True        # t = 0.9 s: still on
    Run For Seconds         0.2
    LED Should Be           False       # t = 1.1 s: off again (toggled at 1.0 s)

System Clock Runs From The PLL
    [Documentation]         RCC_CFGR.SWS (bits 3:2) = 0b10 means "PLL is the system clock";
    ...                     FLASH_ACR.LATENCY must be 2 wait states for 84 MHz.
    Create Nucleo
    Run For Seconds         0.1
    ${cfgr}=                Read Register           0x40023808
    ${sws}=                 Evaluate                (${cfgr} >> 2) & 3
    Should Be Equal As Integers     ${sws}      2
    ${acr}=                 Read Register           0x40023C00
    ${latency}=             Evaluate                ${acr} & 0xF
    Should Be Equal As Integers     ${latency}  2

Prints A Banner Over USART2
    Create Nucleo
    Start Emulation
    Wait For Line On Uart   motion-node: Phase 2 (FreeRTOS)
    Wait For Line On Uart   clock: PLL, SYSCLK 84000000 Hz, PCLK1 42000000 Hz, PCLK2 84000000 Hz

Finds The IMU Over SPI
    [Documentation]         The firmware reads WHO_AM_I (register 0x75) over SPI1 and expects 0x47.
    ...                     The message now travels inside a binary TEXT frame; its text ends
    ...                     with a new line, so the terminal tester still finds it.
    Create Nucleo
    Start Emulation
    Wait For Line On Uart   imu: ICM-42688-P found (WHO_AM_I = 0x47)

Chip Select Is Released Between Transfers
    [Documentation]         PB6 (IMU chip select) must be high whenever no transfer is running.
    ...                     GPIOB_ODR is at 0x40020414; bit 6 is PB6.
    Create Nucleo
    Run For Seconds         0.5
    ${odr}=                 Read Register           0x40020414
    ${cs}=                  Evaluate                (${odr} >> 6) & 1
    Should Be Equal As Integers     ${cs}       1
