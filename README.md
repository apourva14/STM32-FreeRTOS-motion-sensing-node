# STM32 + FreeRTOS Motion-Sensing Node with an A/B Bootloader

A small board that measures motion (how it is tilted, how fast it rotates,
how it accelerates), works out its orientation in real time and streams it to
a computer. It will also get its own bootloader, so new firmware can be
installed over a serial cable and rolled back automatically if it is broken,
without a programmer.

The work follows the step-by-step guide in phases. Each phase ends with a
"Done when" checklist.

| Phase | What | Status |
|---|---|---|
| 0 | Hardware list, tools, repository, pin plan | done |
| 1 | Bare-metal bring-up, no HAL: startup code, clocks, UART, SPI IMU, EXTI + DMA | in progress |
| 2 | FreeRTOS tasks, Madgwick fusion, binary telemetry, SD-card logging | – |
| 3 | A/B bootloader with CRC checks, UART updates and rollback | – |
| 4 | Unit tests, GitHub Actions CI, hardware-in-the-loop tests with a Pico | – |
| 5 | (optional) TinyML on the node | – |

**Rule for this project: simulation proves logic, hardware proves timing.**
Any timing number (jitter, latency, CPU load) is only real when measured on
the board with a logic analyzer or scope.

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
docker/         optional container with the toolchain + Renode
docs/           pin plan, clock tree, measurements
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
