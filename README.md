# STM32 + FreeRTOS Motion-Sensing Node with an A/B Bootloader

A small board that measures motion (how it is tilted, how fast it rotates,
how it accelerates), works out its orientation in real time and streams it to
a computer. It will also get its own bootloader, so new firmware can be
installed over a serial cable and rolled back automatically if it is broken,
without a programmer.

## Where this fits: the PPBv2 robot

This node is being built as the IMU for
[PPBv2](https://github.com/YiyuanLinXX/PPBv2), a field robot that
photographs crops. PPBv2 is adding visual-inertial odometry (camera + IMU) so
it can keep localizing under canopy, where RTK GNSS drops out. That stage's
IMU hardware is listed as "not started" in PPBv2. The details, and what is
still missing to meet PPBv2's `/vio/imu` requirements, are in
[docs/ppbv2.md](docs/ppbv2.md).

![Where the motion-sensing node fits in PPBv2](docs/media/ppbv2-fit.png)

## Demo

The firmware running in the Renode simulator (`./run.sh demo`). The simulated
board is tilted nose-up 30°, rolled 45° and turned 90°. Four FreeRTOS tasks
read the IMU 1000 times a second, fuse it into an orientation 400 times a
second, stream it as binary frames, and log every sample to a simulated SD
card:

![./run.sh demo: the board is tilted, rolled and turned, and the reported orientation follows](docs/media/phase2-demo.gif)

The same run, plotted (`host/telemetry_plot.py`):

![Roll, pitch and yaw during the demo](docs/media/phase2-plot.png)

<sub>Real output of `./run.sh demo`, replayed at reading speed. Still image
of the whole run: [docs/media/phase2-demo.png](docs/media/phase2-demo.png).
The Phase 1 demo (text output, before FreeRTOS):
[docs/media/phase1-demo.gif](docs/media/phase1-demo.gif).</sub>

## Try it

> **New to embedded? Start with [docs/getting-started.md](docs/getting-started.md).**
> It runs the firmware in a simulator on your Mac (no board needed) in a few
> commands, explains what you see, and shows the order to read the code in.
> Unfamiliar words: [docs/glossary.md](docs/glossary.md).

```sh
./run.sh setup    # once: makes a Docker image with all the tools
./run.sh demo     # build, then watch a guided simulation
./run.sh test     # build, then run the 13 automated tests
./run.sh sim      # build, then try the simulator yourself ...
./run.sh plot     # ... with a live roll/pitch/yaw plot (second terminal)
./run.sh sdlogs   # copy the log files off the simulated SD card (+ CSV)
```

## Hardware (about $60-80)

| Item | Why |
|---|---|
| ST **Nucleo-F446RE** | Cortex-M4F up to 180 MHz, 512 KB flash, 128 KB RAM, built-in ST-LINK debugger and USB serial port. STM32 shows up in more job postings than any other MCU family. |
| **ICM-42688-P** IMU breakout (SPI) | Modern 6-axis IMU (accelerometer + gyroscope) with a data-ready interrupt pin |
| microSD breakout (SPI) + a small microSD card | Logging (Phase 2) |
| Raspberry Pi **Pico** (or Pico 2) | Test fixture: hardware-in-the-loop fault injection (Phase 4) |
| USB **logic analyzer** (~$10, 8 channels, sigrok/PulseView compatible) | Check UART/SPI and measure timing |
| Jumper wires, breadboard | Wiring |

Wiring and every pin used: [docs/pinout.md](docs/pinout.md).

### Simulating this hardware

[Renode](https://renode.io) runs the real compiled firmware (`.elf`) on an
emulated microcontroller. Two parts of this hardware list are not in Renode
out of the box, so this repository adds them:

- **Nucleo-F446RE**: Renode has no F446 board, but its generic STM32F4
  description has the same peripherals at the same addresses for everything
  used so far. [renode/nucleo_f446re.repl](renode/nucleo_f446re.repl) adds
  the board's LED and wiring on top of it.
- **ICM-42688-P**: [renode/models/ICM42688P.cs](renode/models/ICM42688P.cs)
  is a small model of the IMU (registers, SPI, data-ready interrupt). Renode
  compiles it when the simulation starts.
- **microSD card**: Renode's own SD card model, in SPI mode on SPI2, backed
  by a FAT32 disk image file (`build/sd.img`). One quirk of that model
  forces the simulated card to be 1 GiB: see
  [docs/phase2.md](docs/phase2.md#step-5-sd-card-logging).

## Progress

The work follows the step-by-step guide in phases. Each phase ends with a
"Done when" checklist.

| Phase | What | Status |
|---|---|---|
| 0 | Hardware list, tools, repository, pin plan | done |
| 1 | Bare-metal bring-up, no HAL: startup code, clocks, UART, SPI IMU, EXTI + DMA | done in simulation; hardware checks to do |
| 2 | FreeRTOS tasks, Madgwick fusion, binary telemetry, SD-card logging | done in simulation; hardware checks and timing measurements to do |
| 3 | A/B bootloader with CRC checks, UART updates and rollback | – |
| 4 | Unit tests, GitHub Actions CI, hardware-in-the-loop tests with a Pico | – |
| 5 | (optional) TinyML on the node | – |

**Rule for this project: simulation proves logic, hardware proves timing.**
Any timing number (jitter, latency, CPU load) is only real when measured on
the board with a logic analyzer or scope.

## What the firmware does now (Phase 2)

On power-up it switches to 84 MHz, prints three lines of text on the
ST-LINK serial port (115200 baud), and starts FreeRTOS with four tasks
([docs/rtos_design.md](docs/rtos_design.md) explains the priorities):

| Task | Priority | Job |
|---|---|---|
| sensor | 5 | woken by the IMU's DMA interrupt, 1000 times/s: convert, queue, log |
| fusion | 4 | every 2.5 ms: Madgwick filter, gyro + accelerometer → orientation quaternion |
| telemetry | 3 | every 10 ms: binary frames (COBS + CRC-16) to the Mac; health report once a second |
| logger | 2 | 512-byte blocks to `LOGnnnnn.BIN` on the microSD card (FatFS), `f_sync()` every second |

On the Mac, `host/telemetry.py` decodes the frames, `host/telemetry_plot.py`
plots roll, pitch and yaw live, and `host/log2csv.py` turns the SD card
logs into CSV files. The frame format: [docs/telemetry.md](docs/telemetry.md).

```
    13.06 s  STATUS  imu 1000/s  fusion 400/s  cpu 2.6%  latency 4/4/4 us  sensor period 1000/1000/1000 us  ...  sd ok 406 blocks  drops q0 log0
```

The timing numbers in that line are measured by the firmware itself, but in
the simulator they only show that the measuring works. Real values come
from the board ([docs/measurements.md](docs/measurements.md)).

**All 13 simulation tests passing** (`./run.sh test`):

![./run.sh test: all 13 Renode tests pass](docs/media/phase2-tests.png)

Walkthroughs: [docs/phase1.md](docs/phase1.md) (bare-metal drivers, one
git tag per step) and [docs/phase2.md](docs/phase2.md) (FreeRTOS, fusion,
telemetry, SD card).

| Tag | Step |
|---|---|
| `phase1-step1` | startup code, linker script, blink |
| `phase1-step2` | 84 MHz clock tree, 1 ms SysTick |
| `phase1-step3` | interrupt-driven UART, ring buffers, `printf` |
| `phase1-step4` | SPI driver, ICM-42688-P, polling |
| `phase1-step5` | data-ready interrupt (EXTI) + DMA |
| `phase2` | FreeRTOS tasks, Madgwick, binary telemetry, SD logging |

## Build, simulate, test

The easy way is `./run.sh` (see the top of this page). It runs everything
inside Docker, so the only thing to install is Docker Desktop.
[docs/getting-started.md](docs/getting-started.md) walks through it. The
rest of this section shows the commands it runs, for when you install the
tools yourself (see "Tools" below).

**Build** (from the repository root):

```sh
cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc.cmake
cmake --build build          # -> build/app.elf, build/app.bin, build/app.map
```

**Make the simulated SD card** (once; `mkfs.fat` comes with `dosfstools`:
`apt install dosfstools` on Linux, `brew install dosfstools` on a Mac):

```sh
python3 -c "open('build/sd.img', 'wb').truncate(1 << 30)"    # an empty 1 GiB file
mkfs.fat -F 32 -n MOTIONNODE build/sd.img
```

**Run it in Renode.** The board's USART2 goes to TCP port 3456:

```sh
renode renode/nucleo_f446re.resc
# in the Renode Monitor window:
start
# in another terminal: watch it
python3 host/telemetry_plot.py tcp://localhost:3456
# back in the Monitor: spin the simulated IMU and watch yaw change
sysbus.spi1.imu AngularRateZ 90
```

The guided demo is a Python program that writes and runs a Renode script:
`python3 renode/demo.py` (needs `renode`, `mtools` and `dosfstools` on the
PATH, which is why `./run.sh demo` runs it in Docker).

On macOS the `renode` command is inside the app bundle, so use
`/Applications/Renode.app/Contents/MacOS/renode` if it is not on your PATH.
Start it from the repository root: the script's paths are relative to it.

**Run the automated tests** (13 tests: LED, clock, IMU, tasks, fusion,
telemetry, SD card):

```sh
renode-test renode/phase1.robot renode/phase2.robot
```

`renode-test` needs Renode's Python test requirements installed, which is
why `./run.sh test` is the easier route on a Mac.

The `build/` folder remembers where it was configured. When switching
between Docker and a native build, delete it first (`./run.sh clean`).

**Flash the real board** (Nucleo connected by USB, `brew install stlink`):

```sh
./run.sh flash                                        # = st-flash --reset write build/app.bin 0x08000000
python3 host/telemetry_plot.py /dev/tty.usbmodem*     # live plot
python3 host/telemetry.py /dev/tty.usbmodem* --measure 60   # Phase 2 step 6 numbers
```

Then work through "Still to do on the real board" in
[docs/phase1.md](docs/phase1.md) and [docs/phase2.md](docs/phase2.md), and
fill in [docs/measurements.md](docs/measurements.md).

## Repository layout

```
firmware/
  cmsis/        ST + Arm register headers (names for registers; no driver code)
  startup/      startup.c (vector table, reset handler), linker script
  drivers/      register-level drivers: clock, gpio, timebase (TIM2), uart,
                spi, dma, exti, IMU, SD card (+ the FatFS glue, sd_diskio.c)
  lib/          pure C, no hardware access: ring buffer, COBS, CRC-16,
                Madgwick filter, telemetry frames, timing statistics
  app/          main.c, the four tasks, FreeRTOSConfig.h
  third_party/  FreeRTOS kernel V11.1.0 and FatFS R0.15a, unmodified
host/           Mac-side Python: telemetry decoder, live plot, log -> CSV
cmake/          CMake toolchain file for arm-none-eabi-gcc
renode/         platform, start script, IMU model, guided demo, tests
docker/         container with the toolchain + Renode (used by run.sh)
docs/           getting started, glossary, phase walkthroughs, RTOS design,
                telemetry format, PPBv2 fit, pin plan, clocks, measurements
run.sh          one command per task: setup, build, test, demo, sim, plot, ...
```

Folders for later phases (`firmware/boot/`, `test/`, `hil/`,
`.github/workflows/`) are added when those phases start.

## Tools (macOS)

```sh
brew install --cask gcc-arm-embedded        # arm-none-eabi-gcc
brew install cmake ninja stlink open-ocd    # build + flash/debug
brew install --cask pulseview               # logic-analyzer software
python3 -m pip install --user pyserial matplotlib   # host/ tools
brew install dosfstools mtools              # simulated SD card (only without Docker)
arm-none-eabi-gcc --version && st-info --version
```

Renode: download `renode-1.16.1-dotnet.osx-arm64-portable.dmg` (Apple Silicon)
from the [Renode releases page](https://github.com/renode/renode/releases/tag/v1.16.1).

No install at all: [docker/Dockerfile](docker/Dockerfile) has the compiler,
CMake and Renode in one container.

## Licence

`firmware/cmsis/` contains unmodified headers from ST
([cmsis_device_f4](https://github.com/STMicroelectronics/cmsis_device_f4) v2.6.10)
and Arm ([CMSIS_5](https://github.com/ARM-software/CMSIS_5) 5.9.0), both under
the Apache License 2.0 (licence files in that folder). `firmware/third_party/`
contains the FreeRTOS kernel (MIT License) and FatFS (ChaN's BSD-style
licence), unmodified apart from FatFS's configuration file; versions and
licences in [firmware/third_party/README.md](firmware/third_party/README.md).
No licence has been chosen yet for the rest of the project.

The PPBv2 robot photo in `docs/media/ppbv2/` and the PPBv2 module layout in
`docs/media/ppbv2-fit.png` come from the
[PPBv2 repository](https://github.com/YiyuanLinXX/PPBv2) (MIT License,
© 2025 Yiyuan Lin; licence text in that folder).
