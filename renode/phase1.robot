*** Comments ***
Phase 1 simulation tests: run the real firmware (build/app.elf) on a
simulated Nucleo-F446RE and check what it does from the outside, the way
you would with a terminal and a logic analyzer.

Run from the repository root, after building:
    renode-test renode/phase1.robot

These tests prove logic, not timing: Renode does not model clock-accurate
execution, so measure timing on the real board.

*** Settings ***
Suite Setup         Setup
Suite Teardown      Teardown
Test Setup          Reset Emulation
Test Teardown       Test Teardown
Resource            ${RENODEKEYWORDS}

*** Variables ***
${ROOT}             ${CURDIR}/..
${ELF}              ${ROOT}/build/app.elf

*** Keywords ***
Create Nucleo
    Execute Command         mach create "nucleo-f446re"
    Execute Command         machine LoadPlatformDescription @${ROOT}/renode/nucleo_f446re.repl
    Execute Command         sysbus LoadELF @${ELF}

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
    LED Should Be           True        # t = 0.1 s: just switched on
    Run For Seconds         0.3
    LED Should Be           True        # t = 0.4 s: still on
    Run For Seconds         0.2
    LED Should Be           False       # t = 0.6 s: off
    Run For Seconds         0.3
    LED Should Be           False       # t = 0.9 s: still off
    Run For Seconds         0.2
    LED Should Be           True        # t = 1.1 s: on again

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
