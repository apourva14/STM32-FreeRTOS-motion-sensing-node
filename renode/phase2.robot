*** Comments ***
Phase 2 simulation tests: the FreeRTOS firmware, its binary telemetry and
its SD card log, checked from the outside.

Run from the repository root, after building:
    renode-test renode/phase2.robot

Each test records everything the firmware sends on USART2 into a file,
then decodes it with host/telemetry.py (through renode/phase2_keywords.py).
The simulated SD card is a fresh FAT32 disk image for every test.

Timing numbers in the STATUS frames (latency, jitter, CPU load) are not
checked here: Renode does not model how long instructions take, so they
mean something only on the real board (docs/measurements.md).

*** Settings ***
Suite Setup         Load Models
Suite Teardown      Teardown
Test Setup          Reset Emulation
Test Teardown       Test Teardown
Resource            ${RENODEKEYWORDS}
Library             phase2_keywords.py

*** Variables ***
${ROOT}             ${CURDIR}/..
${ELF}              ${ROOT}/build/app.elf
${UART}             ${ROOT}/build/test-uart.bin
${SDIMG}            ${ROOT}/build/test-sd.img

*** Keywords ***
Load Models
    Setup
    Execute Command         include @${ROOT}/renode/models/ICM42688P.cs

Create Nucleo With SD Card
    [Documentation]         The board, a blank SD card on SPI2, and USART2 recorded to a file.
    Fresh SD Card           ${SDIMG}
    Remove File If Present  ${UART}
    Reset Motion
    Execute Command         mach create "nucleo-f446re"
    Execute Command         machine LoadPlatformDescription @${ROOT}/renode/nucleo_f446re.repl
    Execute Command         machine SdCardFromFile @${SDIMG} sysbus.spi2 1073741824 true "sdcard"
    Execute Command         sysbus.usart2 CreateFileBackend @${UART} true
    Execute Command         sysbus LoadELF @${ELF}

Stop The Board
    [Documentation]         Close the simulation, so the recording and the card image are
    ...                     completely written to their files before they are checked.
    Reset Emulation

Remove File If Present
    [Arguments]             ${path}
    Run Keyword And Ignore Error    Evaluate    os.remove(r"${path}")    modules=os

*** Test Cases ***
Telemetry Frames Arrive Intact
    [Documentation]         COBS framing and CRC: every frame decodes, none is lost (sequence
    ...                     numbers have no gaps), and no FATAL error (assert, stack overflow,
    ...                     heap full) was reported.
    Create Nucleo With SD Card
    Hold IMU                3
    Stop The Board
    Telemetry Should Be Clean       ${UART}     min_frames=280
    Telemetry Should Contain Text   ${UART}     imu: ICM-42688-P found (WHO_AM_I = 0x47)
    Telemetry Should Contain Text   ${UART}     sd: logging to LOG00000.BIN

All Four Tasks Keep Up
    [Documentation]         Every second: 1000 samples through the sensor task, 400 fusion runs,
    ...                     no missed samples, no full queues, no SD errors, and every task still
    ...                     has at least 256 bytes of stack it never used.
    Create Nucleo With SD Card
    Hold IMU                5
    Stop The Board
    ${n}=                   Every Status Should Show    ${UART}    imu_rate=1000    fusion_rate=400
    Should Be True          ${n} >= 4

Samples Reach The Fusion Task Unchanged
    [Documentation]         Byte order, sign and scale from the IMU to the STATE frame
    ...                     (the Phase 1 "samples follow tilt" check, now through the queue).
    Create Nucleo With SD Card
    Hold IMU                0.5
    Set Raw IMU             0.5    0    -0.866    0    -90    12.5
    Hold IMU                0.2
    Stop The Board
    Last Sample Should Be   ${UART}    0.5    0    -0.866    0    -90    12.5

Orientation Follows A Tilt
    [Documentation]         Nose up 30 degrees in one second: pitch must follow, roll and yaw
    ...                     stay 0. Then a roll of -45 degrees on top of that.
    Create Nucleo With SD Card
    Hold IMU                2
    Move IMU                1    pitch=30
    Hold IMU                1
    Stop The Board
    Last Orientation Should Be      ${UART}    roll=0    pitch=30    yaw=0    tolerance=1

Orientation Follows Roll And Pitch Together
    Create Nucleo With SD Card
    Hold IMU                2
    Move IMU                1    pitch=20
    Move IMU                1    roll=-45
    Hold IMU                1
    Stop The Board
    Last Orientation Should Be      ${UART}    roll=-45    pitch=20    yaw=0    tolerance=1.5

Yaw Follows A Turn
    [Documentation]         Turning flat on the table: only the gyro sees it (gravity does not
    ...                     change), so this checks the gyro integration in the filter.
    Create Nucleo With SD Card
    Hold IMU                2
    Move IMU                2    yaw=90
    Hold IMU                0.5
    Stop The Board
    Last Orientation Should Be      ${UART}    roll=0    pitch=0    yaw=90    tolerance=1

Logs Every Sample To The SD Card
    [Documentation]         After 4 s the file holds at least 3 s of samples (the last second
    ...                     may not be synced yet, as after a power cut), with a valid header
    ...                     and exactly 1 ms between consecutive time stamps.
    Create Nucleo With SD Card
    Hold IMU                4
    Stop The Board
    ${n}=                   SD Log Should Have Samples    ${SDIMG}    LOG00000.BIN    min_samples=2900
    Log                     ${n} samples on the card
