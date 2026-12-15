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

*** Test Cases ***
LED LD2 Blinks
    Create Nucleo
    Create LED Tester       sysbus.gpioPortA.LD2    defaultTimeout=2
    Start Emulation
    Assert LED State        true
    Assert LED State        false
    Assert LED State        true
