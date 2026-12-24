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
board is tilted 30°, spun at 90°/s, then turned upside down, and the firmware's
readings follow:

![./run.sh demo: the firmware running in Renode while the simulated IMU is tilted, spun and flipped](docs/media/phase1-demo.gif)

<sub>Real output of `./run.sh demo`, replayed at reading speed. Still image
of the whole run: [docs/media/phase1-demo.png](docs/media/phase1-demo.png).</sub>

## Try it

> **New to embedded? Start with [docs/getting-started.md](docs/getting-started.md).**
> It runs the firmware in a simulator on your Mac (no board needed) in a few
> commands, explains what you see, and shows the order to read the code in.
> Unfamiliar words: [docs/glossary.md](docs/glossary.md).

```sh
./run.sh setup    # once: makes a Docker image with all the tools
./run.sh demo     # build, then watch a guided simulation
./run.sh test     # build, then run the 10 automated tests
./run.sh sim      # build, then try the simulator yourself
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
  Phase 1 uses. [renode/nucleo_f446re.repl](renode/nucleo_f446re.repl) adds
  the board's LED and wiring on top of it.
- **ICM-42688-P**: [renode/models/ICM42688P.cs](renode/models/ICM42688P.cs)
  is a small model of the IMU (registers, SPI, data-ready interrupt). Renode
  compiles it when the simulation starts.

## Progress

The work follows the step-by-step guide in phases. Each phase ends with a
"Done when" checklist.

| Phase | What | Status |
|---|---|---|
| 0 | Hardware list, tools, repository, pin plan | done |
| 1 | Bare-metal bring-up, no HAL: startup code, clocks, UART, SPI IMU, EXTI + DMA | done in simulation; hardware checks to do |
| 2 | FreeRTOS tasks, Madgwick fusion, binary telemetry, SD-card logging | – |
| 3 | A/B bootloader with CRC checks, UART updates and rollback | – |
| 4 | Unit tests, GitHub Actions CI, hardware-in-the-loop tests with a Pico | – |
| 5 | (optional) TinyML on the node | – |

**Rule for this project: simulation proves logic, hardware proves timing.**
Any timing number (jitter, latency, CPU load) is only real when measured on
the board with a logic analyzer or scope.

## Phase 1: what the firmware does now

On power-up it switches to 84 MHz, prints a banner on the ST-LINK serial
port (115200 baud), finds the IMU over SPI, and then reads all 1000
samples per second using the IMU's data-ready interrupt and DMA. Once per
second it prints:

```
stream: 1000 samples/s, 0 missed, 0 errors
imu: acc[g] +0.000 +0.000 +1.000 | gyr[dps] +0.0 +0.0 +0.0 | T 25.0 C
```

LD2 blinks at 1 Hz, and anything you type is echoed back.

**All 10 simulation tests passing** (`./run.sh test`):

![./run.sh test: all 10 Renode tests pass](docs/media/phase1-tests.png)

Each step of the guide is a commit with a tag, so you can read it one step at
a time. [docs/phase1.md](docs/phase1.md) explains each step and what to look
for.

| Tag | Step |
|---|---|
| `phase1-step1` | startup code, linker script, blink |
| `phase1-step2` | 84 MHz clock tree, 1 ms SysTick |
| `phase1-step3` | interrupt-driven UART, ring buffers, `printf` |
| `phase1-step4` | SPI driver, ICM-42688-P, polling |
| `phase1-step5` | data-ready interrupt (EXTI) + DMA |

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

**Run it in Renode** (a window shows the UART output):

```sh
renode renode/nucleo_f446re.resc     # or renode/demo.resc for the guided demo
# in the Renode Monitor window:
start
# "tilt" the simulated IMU and watch the printed values change:
sysbus.spi1.imu AccelerationX 0.5
sysbus.spi1.imu AngularRateZ 90
```

On macOS the `renode` command is inside the app bundle, so use
`/Applications/Renode.app/Contents/MacOS/renode` if it is not on your PATH.
Start it from the repository root: the script's paths are relative to it.

**Run the automated tests** (10 tests: LED, clock, UART, IMU, DMA rate):

```sh
renode-test renode/phase1.robot
```

`renode-test` needs Renode's Python test requirements installed, which is
why `./run.sh test` is the easier route on a Mac.

The `build/` folder remembers where it was configured. When switching
between Docker and a native build, delete it first (`./run.sh clean`).

**Flash the real board** (Nucleo connected by USB, `brew install stlink`):

```sh
./run.sh flash                        # = st-flash --reset write build/app.bin 0x08000000
screen /dev/tty.usbmodem* 115200      # quit: Ctrl-A then K
```

Then work through "Still to do on the real board" in
[docs/phase1.md](docs/phase1.md) and fill in
[docs/measurements.md](docs/measurements.md).

## Repository layout

```
firmware/
  cmsis/        ST + Arm register headers (names for registers; no driver code)
  startup/      startup.c (vector table, reset handler), linker script
  drivers/      register-level drivers: clock, gpio, uart, spi, dma, exti, IMU
  lib/          pure C with no hardware access (ring buffer), unit-testable
  app/          main.c
cmake/          CMake toolchain file for arm-none-eabi-gcc
renode/         Renode platform, start script, IMU model, Robot Framework tests
docker/         container with the toolchain + Renode (used by run.sh)
docs/           getting started, glossary, Phase 1 walkthrough, PPBv2 fit,
                pin plan, clock tree, measurements
run.sh          one command per task: setup, build, test, demo, sim, flash
```

Folders for later phases (`firmware/boot/`, `firmware/third_party/`, `host/`,
`test/`, `hil/`, `.github/workflows/`) are added when those phases start.

## Tools (macOS)

```sh
brew install --cask gcc-arm-embedded        # arm-none-eabi-gcc
brew install cmake ninja stlink open-ocd    # build + flash/debug
brew install --cask pulseview               # logic-analyzer software
python3 -m pip install --user pyserial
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
the Apache License 2.0 (licence files in that folder). No licence has been
chosen yet for the rest of the project.

The PPBv2 robot photo in `docs/media/ppbv2/` and the PPBv2 module layout in
`docs/media/ppbv2-fit.png` come from the
[PPBv2 repository](https://github.com/YiyuanLinXX/PPBv2) (MIT License,
© 2025 Yiyuan Lin; licence text in that folder).
