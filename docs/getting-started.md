# Getting started (beginners start here)

This page takes you from "I just downloaded this" to "I ran the firmware
in a simulator, changed it, and understood what happened". You do not need
any hardware for it. When a word is new to you, look it up in the
[glossary](glossary.md).

## 1. What is this project?

A small circuit board that senses motion, works out which way it is
pointing, and tells your computer, 100 times a second. It also writes
every measurement to a microSD card.

```
 ┌─────────────────────────┐   SPI wires    ┌──────────────────────┐
 │ STM32 microcontroller   │◄──────────────►│ ICM-42688-P IMU      │
 │ (Nucleo-F446RE board)   │   "data ready" │ (motion sensor:      │
 │                         │◄───────────────│  accelerometer+gyro) │
 │  runs OUR firmware      │     signal     └──────────────────────┘
 │  (4 FreeRTOS tasks)     │
 │                         │   SPI wires    ┌──────────────────────┐
 │                         │◄──────────────►│ microSD card         │
 │                         │                │ (log files)          │
 │  green LED (blinks)     │                └──────────────────────┘
 │                         │   USB cable    ┌──────────────────────┐
 │  serial port (UART) ────┼───────────────►│ your computer        │
 └─────────────────────────┘                │ (live plot)          │
                                            └──────────────────────┘
```

- The **IMU** measures two things. The **accelerometer** measures tilt and
  shaking; gravity alone gives 1 g. The **gyroscope** measures how fast the
  board turns, in degrees per second.
- The **microcontroller** is a tiny computer on one chip. Our program on it
  (the "firmware") reads the IMU 1000 times per second, combines the two
  sensors into an orientation (roll, pitch, yaw) 400 times per second, and
  sends it to your computer.

The whole project has 6 phases (see the [README](../README.md)).

- **Phase 1** talks to the chip directly, with no ready-made libraries, so
  you can see how everything works underneath ([phase1.md](phase1.md)).
- **Phase 2** adds FreeRTOS, which runs several jobs ("tasks") at once, plus
  the orientation filter, a binary data link and the SD card
  ([phase2.md](phase2.md)).

You can run all of it on your Mac **without the board**. A program called
**Renode** pretends to be the STM32, the IMU and the SD card, and it runs
our real compiled firmware.

## 2. Install one thing: Docker Desktop

All the tools (compiler, simulator) come packed in a Docker "image": a
ready-made Linux box that runs on your Mac. So you only install Docker:

1. Download Docker Desktop from https://www.docker.com/products/docker-desktop/
   (pick "Mac with Apple chip" if your Mac has an M1/M2/M3/M4 chip).
2. Open it once and wait until it says it is running.

Then open the **Terminal** app and go to the project folder:

```sh
cd ~/Desktop/STM32-FreeRTOS-motion-sensing-node      # or wherever you cloned it
```

Every command below is run from this folder.

## 3. Make the tool box (once)

```sh
./run.sh setup
```

This downloads and installs the compiler and Renode into the Docker image.
It takes 5–10 minutes the first time; later commands reuse it.

> `run.sh` is a short script with one command per task. Open it in a text
> editor: each command is only a few lines, with comments.

## 4. Build the firmware

```sh
./run.sh build
```

You should see something like:

```
[35/35] Linking C executable app.elf
Memory region         Used Size  Region Size  %age Used
           FLASH:       32232 B       512 KB      6.15%
             RAM:       43752 B       128 KB     33.38%
Made an empty simulated SD card: build/sd.img
```

What happened: the compiler turned the C files in `firmware/` into one
program. That includes FreeRTOS and the FatFS file system, which are
copied into `firmware/third_party/`. The program uses 32 KB of the chip's
512 KB of flash (where the program is stored) and 43 KB of its 128 KB of RAM
(working memory). 32 KB of that RAM is FreeRTOS's heap, where it keeps the
tasks. Files in `build/`:

| File | What it is |
|---|---|
| `app.elf` | the program plus debug information. The simulator and debuggers use this. |
| `app.bin` | the raw bytes that go into the chip's flash |
| `app.map` | a report of where every function and variable ended up in memory. Open it and search for `main`. |
| `sd.img` | the simulated SD card: a 1 GB file holding a FAT32 disk (it takes almost no real space until written) |

## 5. Watch the guided demo

```sh
./run.sh demo
```

The simulator runs the firmware for 14 seconds while it "moves" the
simulated board: tilt the nose up, put it down, roll it, turn it. Then it
shows what the board reported. You will see:

```
>> [0.0-2.0 s] The board lies flat. The tasks start; the filter finds 'level' (roll = pitch = 0).
   [ 0.07 s] board says: imu: ICM-42688-P found (WHO_AM_I = 0x47)
   [ 0.07 s] board says: imu: streaming with EXTI (PC7) + DMA2
   [ 0.07 s] board says: sd: logging to LOG00000.BIN
   [ 0.07 s] roll   +0.0   pitch   +0.0   yaw   +0.0 deg    gyro   +0.0   +0.0   +0.0 dps
   [ 1.06 s] status: IMU 1000 samples/s, fusion 400/s, CPU 2.9%, SD 31 blocks written

>> [2.0-4.5 s] Tilt the nose UP by 30 degrees in one second, then hold it there.
   [ 2.50 s] roll   +0.0   pitch  +15.0   yaw   +0.0 deg    gyro   +0.0  +47.1   +0.0 dps
   [ 3.00 s] roll   +0.0   pitch  +30.0   yaw   +0.0 deg    gyro   +0.0   +0.0   +0.0 dps
...
>> Telemetry link: 1359 frames ok, 0 corrupt, 0 lost.
>> The SD card (a FAT32 disk image, build/sd.img) now holds:
   LOG00000.BIN
   build/LOG00000.BIN: 13312 samples, 13.31 s, 0 gaps -> build/LOG00000.csv
```

Line by line:

| Line | Meaning | Code |
|---|---|---|
| `[2.50 s]` | the board's own clock: microseconds since power-on, shown in seconds | [timebase.c](../firmware/drivers/timebase.c) |
| `board says: imu: ... found` | a text message from a task (`app_log()`) | [sensor_task.c](../firmware/app/sensor_task.c) |
| `sd: logging to LOG00000.BIN` | the SD card works and a log file is open | [logger_task.c](../firmware/app/logger_task.c) |
| `roll / pitch / yaw` | the orientation, from the filter on the board | [fusion_task.c](../firmware/app/fusion_task.c), [madgwick.c](../firmware/lib/madgwick.c) |
| `gyro ... +47.1` | how fast it turned at that moment (deg/s). Halfway through the tilt is the fastest point. | |
| `status: IMU 1000 samples/s, fusion 400/s` | the health report, once a second. Every sample handled, the filter on schedule. | [telemetry_task.c](../firmware/app/telemetry_task.c) |
| `CPU 2.6%` | how busy the CPU was. **Not meaningful in the simulator**: it does not model how long instructions take. | |
| `1359 frames ok, 0 corrupt, 0 lost` | the data link check: every frame arrived and passed its checksum | [host/telemetry.py](../host/telemetry.py) |
| `13312 samples ... 0 gaps` | every sample of the run is on the SD card | [host/log2csv.py](../host/log2csv.py) |

The board sends **binary** frames, not text (faster, and checked for
errors; [telemetry.md](telemetry.md)). What you see is decoded on your
side by `host/telemetry.py`.

To see the run as a graph (needs matplotlib on your Mac, `pip3 install matplotlib`):

```sh
python3 host/telemetry_plot.py build/uart.bin --save build/demo.png
open build/demo.png
```

![The demo as a plot](media/phase2-plot.png)

## 6. Run the automated tests

```sh
./run.sh test
```

```
phase1: LED LD2 Blinks  -> OK
...
phase2: Orientation Follows A Tilt  -> OK
phase2: Yaw Follows A Turn  -> OK
phase2: Logs Every Sample To The SD Card  -> OK

All tests passed.
```

Each test starts the simulated board, runs the firmware, and checks one
thing from the outside. "Is the LED on at 0.6 s and off at 1.1 s?" "After
tilting 30°, does the board report pitch 30° ± 1°?" "Are there 2900+
samples on the SD card, exactly 1 ms apart?"

The tests are written in almost-plain English:

- [renode/phase1.robot](../renode/phase1.robot): LED, clock, IMU found.
- [renode/phase2.robot](../renode/phase2.robot): the tasks, the filter,
  the data link and the SD card. Its checks are written in Python, in
  [renode/phase2_keywords.py](../renode/phase2_keywords.py), because the
  data is binary.

For a detailed report, open `build/test-results/log.html` in your web
browser.

## 7. Try it yourself in the simulator

You need two Terminal windows, both in the project folder.

**Window 1**, the simulator:

```sh
./run.sh sim
```

A `(nucleo-f446re)` prompt appears. Type `start`.

**Window 2**, the live plot:

```sh
./run.sh plot
```

A window opens with roll, pitch and yaw. Now go back to window 1 and type:

```
sysbus.spi1.imu AngularRateZ 45
sysbus.spi1.imu AngularRateZ 0
sysbus.spi1.imu AccelerationY 0.5
sysbus.spi1.imu AccelerationZ 0.866
quit
```

- The first two commands spin the board at 45°/s and stop it: **yaw**
  climbs and then stays.
- The next two put gravity partly on Y: as if the board were rolled 30°.
  But you did not tell the gyro that it rotated, so the filter sees
  an impossible board. It trusts the accelerometer slowly: **roll** creeps
  to 30° over a few seconds. That slowness is the filter's `beta` at work
  ([phase2.md](phase2.md#step-3-madgwick-fusion)). The demo moves the
  board properly (gyro and accelerometer together), so there the angle
  follows at once.

Afterwards, `./run.sh sdlogs` copies the log files off the simulated SD
card into `build/sdlogs/`, as `.csv` too. They open in Numbers or Excel.

## 8. Your first changes

Learning starts when you change something and predict what will happen.
Make your guess first, then run it.

**Exercise A: make the LED blink faster.**
In [firmware/app/main.c](../firmware/app/main.c), find `blink_task` and
change `pdMS_TO_TICKS(500)` to `pdMS_TO_TICKS(250)`. Then:

```sh
./run.sh test
```

Expected: `LED LD2 Blinks At 1 Hz -> failed`. The test checks the LED at
fixed moments, and the LED is now in the wrong state at those moments. This
is what tests are for: they notice when behaviour changes. Undo the change
with:

```sh
git checkout firmware/app/main.c
```

**Exercise B: a slower filter.**
In [app.h](../firmware/app/app.h), change `#define FUSION_HZ 400u` to
`200u` (the fusion task, [fusion_task.c](../firmware/app/fusion_task.c),
uses it for its period). What will the STATUS line show? Will the tests pass? Will the
plot look different? Run `./run.sh demo` and `./run.sh test`, then undo with
`git checkout firmware/app/app.h`.

(Answer: `fusion 200/s`, and the test "All Four Tasks Keep Up" fails
because it expects 400. The orientation is still right: the filter uses
the real time between samples, so it does not care about the rate. Each
run now averages 5 samples instead of 2–3.)

**Exercise C: the wrong priority.**
In [app.h](../firmware/app/app.h), swap the numbers of `PRIO_SENSOR` (5) and
`PRIO_LOGGER` (2). Predict what the STATUS line will show, then run
`./run.sh demo`. (Answer: still 1000 samples/s, but the latency's maximum
jumps from about 6 µs to about 270 µs, and the sensor period now wanders
between about 735 and 1265 µs instead of 998–1002. The sensor task now waits
whenever the fusion, telemetry or logger task is running. On the real board,
a slow SD card would delay it so long that samples are lost.
[rtos_design.md](rtos_design.md) explains why the order matters. Undo with
`git checkout firmware/app/app.h`.)

**Exercise D: a different sensor range.**
In [icm42688.c](../firmware/drivers/icm42688.c) the accelerometer is set to
±8 g (`ACCEL_FS_8G`) with `ACCEL_LSB_PER_G 4096.0f`. The datasheet says
±4 g has the value `2u << 5` and 8192 counts per g. What happens if you
change only one of the two? Try it, then run the tests.

## 9. Reading the code: a good order

Read the code in the order it was written. Each step builds on the one
before. [phase1.md](phase1.md) and [phase2.md](phase2.md) explain each
step in more detail.

**Phase 1, the hardware underneath:**

| # | File | What it does | Read it for |
|---|---|---|---|
| 1 | [firmware/startup/startup.c](../firmware/startup/startup.c) | the first code that runs after power-on, before `main()` | how a C program actually starts |
| 2 | [firmware/startup/boot.ld](../firmware/startup/boot.ld) | linker script: what goes where in flash and RAM | memory layout |
| 3 | [firmware/drivers/gpio.c](../firmware/drivers/gpio.c) | switching pins on and off (the LED) | how writing a register controls hardware |
| 4 | [firmware/drivers/clock.c](../firmware/drivers/clock.c) | speeds the chip up to 84 MHz | step-by-step hardware setup, with waiting |
| 5 | [firmware/drivers/timebase.c](../firmware/drivers/timebase.c) | a timer counting microseconds (in Phase 1 this was SysTick, which FreeRTOS uses now) | timers |
| 6 | [firmware/lib/ringbuf.c](../firmware/lib/ringbuf.c) | a circular queue | sharing data between an interrupt and the rest |
| 7 | [firmware/drivers/uart.c](../firmware/drivers/uart.c) | serial port, `printf` | interrupts + ring buffers working together |
| 8 | [firmware/drivers/spi.c](../firmware/drivers/spi.c) | sends and receives bytes on SPI | a simple bus |
| 9 | [firmware/drivers/icm42688.c](../firmware/drivers/icm42688.c) | sets up the IMU, converts its numbers | reading a datasheet into code |
| 10 | [firmware/drivers/exti.c](../firmware/drivers/exti.c), [dma.c](../firmware/drivers/dma.c) | pin interrupt, automatic copying | two more peripherals |
| 11 | [firmware/drivers/imu_stream.c](../firmware/drivers/imu_stream.c) | ties 8–10 together: 1000 samples/s without the CPU waiting | how real firmware is built |

**Phase 2, the system on top:**

| # | File | What it does | Read it for |
|---|---|---|---|
| 12 | [firmware/app/app.h](../firmware/app/app.h) | the task diagram, priorities, shared data | the big picture |
| 13 | [firmware/app/main.c](../firmware/app/main.c) | sets up, creates the tasks, starts FreeRTOS | how an RTOS program starts |
| 14 | [firmware/app/sensor_task.c](../firmware/app/sensor_task.c) | woken by the DMA interrupt, 1000 times a second | interrupt → task |
| 15 | [firmware/lib/madgwick.c](../firmware/lib/madgwick.c), [fusion_task.c](../firmware/app/fusion_task.c) | orientation from the two sensors | sensor fusion; a fixed-rate task |
| 16 | [firmware/lib/cobs.c](../firmware/lib/cobs.c), [crc16.c](../firmware/lib/crc16.c), [telemetry_task.c](../firmware/app/telemetry_task.c) | binary frames to the Mac | framing and error checks |
| 17 | [firmware/drivers/sdcard.c](../firmware/drivers/sdcard.c), [logger_task.c](../firmware/app/logger_task.c) | the SD card and the log file | a real protocol; buffering for a slow device |
| 18 | [docs/rtos_design.md](rtos_design.md) | why the priorities are what they are | real-time design |

How the files depend on each other (an arrow means "uses"):

```
 main.c ──creates──► sensor_task   fusion_task   telemetry_task   logger_task
                          │             │              │               │
                          ▼             ▼              ▼               ▼
                     imu_stream.c   madgwick.c    telemetry.c      FatFS (ff.c)
                      │    │    │                 cobs.c crc16.c   sd_diskio.c
                      ▼    ▼    ▼                  uart.c           sdcard.c
                 exti.c dma.c icm42688.c          ringbuf.c            │
                                  │                                    │
                                  └───────────► spi.c, gpio.c ◄────────┘

 Under everything: FreeRTOS (firmware/third_party/), timebase.c (TIM2),
 clock.c, and the cmsis/ headers (names for every register).
```

Each `.c` file has a `.h` file next to it. The `.h` file lists what the
`.c` file offers to other files. Read the `.h` first: it is short and
explains the idea.

**A tip for any line like `SPI1->CR1 |= SPI_CR1_SPE;`:** `SPI1->CR1` is a
register (a memory address that controls hardware), `SPI_CR1_SPE` is the
name of one bit in it, and `|=` sets that bit without touching the
others. Look up the register in the reference manual RM0390 (search for
"SPI_CR1") to see what every bit does.

**A tip for FreeRTOS calls:** the official book "Mastering the FreeRTOS
Real Time Kernel" (free from freertos.org) explains everything used here
with small examples. Read its chapters on task management, queue
management, interrupt management, resource management (mutexes, critical
sections) and task notifications.

## 10. When the hardware arrives

1. Wire the IMU and the microSD breakout as shown in [pinout.md](pinout.md).
   Double-check power (3.3 V, **not** 5 V) and ground before plugging in.
2. Format the microSD card on the Mac: Disk Utility → Erase → "MS-DOS (FAT)".
3. Install the tools: `brew install stlink` and `pip3 install pyserial matplotlib`.
4. Plug in the Nucleo with USB, then:
   ```sh
   ./run.sh build
   ./run.sh flash
   python3 host/telemetry_plot.py /dev/tty.usbmodem*     # close the window to stop
   ```
5. Tilt the board: the plot follows. Leave it running a few minutes, then
   put the card in the Mac and convert a log:
   `python3 host/log2csv.py /Volumes/MOTIONNODE/LOG00000.BIN`
   (the volume name is whatever you called the card).
6. Then work through the checklists at the end of [phase1.md](phase1.md) and
   [phase2.md](phase2.md), and measure the timings in
   [measurements.md](measurements.md). That is the part the simulator cannot do.

## 11. If something goes wrong

| Problem | Fix |
|---|---|
| `Docker is installed but not running` | open Docker Desktop and wait until it says "running" |
| `permission denied: ./run.sh` | `chmod +x run.sh` |
| `image ... is from before Phase 2` | `run.sh` updates the Docker image by itself (a few minutes, once) |
| build errors after changing code | read the **first** error line: it names the file and line number |
| `build/ was made outside Docker` | harmless: the script rebuilds from scratch. Or run `./run.sh clean`. |
| a test fails and you don't know why | open `build/test-results/log.html`. It shows each step of the test and where it stopped. |
| `./run.sh plot` says `cannot connect` | start `./run.sh sim` in another window first, and type `start` there |
| `The plot needs matplotlib` | `pip3 install matplotlib` |
| on the board, `screen` shows strange characters | that is normal now: the board sends binary frames. Use `host/telemetry.py` instead. |
| on the board, LD2 blinks very fast | a fatal error (stack overflow, failed assert): `screen /dev/tty.usbmodem* 115200` shows a `FATAL: ...` line saying which ([rtos_design.md](rtos_design.md#when-something-goes-badly-wrong)) |
| `imu: NOT found (WHO_AM_I = 0x00)` or `0xFF` | nothing is answering on MISO: check the wiring, the 3.3 V power and the CS wire (PB6) |
| `sd: no card or no FAT file system (error 3)` | error 3 = the card did not answer: wiring (PB12–PB15), power, card inserted? Other numbers: FatFS's `FRESULT` list in [ff.h](../firmware/third_party/fatfs/ff.h) (13 = not FAT-formatted). The rest of the firmware runs on without logging. |
| `telemetry.py` shows many `corrupt` frames | wrong port or a bad cable; the speed is fixed at 115200 |
