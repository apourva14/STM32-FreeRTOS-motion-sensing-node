# Getting started (beginners start here)

This page takes you from "I just downloaded this" to "I ran the firmware
in a simulator, changed it, and understood what happened". You do not need
any hardware for it. When a word is new to you, look it up in the
[glossary](glossary.md).

## 1. What is this project?

A small circuit board that senses motion. It has two parts:

```
 ┌─────────────────────────┐   SPI wires    ┌──────────────────────┐
 │ STM32 microcontroller   │◄──────────────►│ ICM-42688-P IMU      │
 │ (Nucleo-F446RE board)   │   "data ready" │ (motion sensor:      │
 │                         │◄───────────────│  accelerometer+gyro) │
 │  runs OUR firmware      │     signal     └──────────────────────┘
 │                         │
 │  green LED (blinks)     │   USB cable    ┌──────────────────────┐
 │  serial port (UART) ────┼───────────────►│ your computer        │
 └─────────────────────────┘                │ (shows the text)     │
                                            └──────────────────────┘
```

- The **IMU** measures two things. The **accelerometer** measures tilt and
  shaking; gravity alone gives 1 g. The **gyroscope** measures how fast the
  board turns, in degrees per second.
- The **microcontroller** is a tiny computer on one chip. Our program on it
  (the "firmware") reads the IMU 1000 times per second and sends a summary
  to your computer once per second.

The whole project has 6 phases (see the [README](../README.md)). **Phase 1
is done:** the firmware talks to the chip directly, with no ready-made
libraries, so you can see how everything works underneath.

You can run all of it on your Mac **without the board**. A program called
**Renode** pretends to be the STM32 and the IMU, and it runs our real
compiled firmware.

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
[14/14] Linking C executable app.elf
Memory region         Used Size  Region Size  %age Used
           FLASH:       24732 B       512 KB      4.72%
             RAM:        1396 B       128 KB      1.07%
```

What happened: the compiler turned the C files in `firmware/` into one
program. The program uses 24 KB of the chip's 512 KB of flash (where the
program is stored) and 1.4 KB of its 128 KB of RAM (working memory). Three
files appear in `build/`:

| File | What it is |
|---|---|
| `app.elf` | the program plus debug information. The simulator and debuggers use this. |
| `app.bin` | the raw bytes that go into the chip's flash |
| `app.map` | a report of where every function and variable ended up in memory. Open it and search for `main`. |

## 5. Watch the guided demo

```sh
./run.sh demo
```

The simulator runs the firmware and "moves" the simulated IMU around. You
will see:

```
>> STEP 1 - The board lies flat on a table. ...
   [87.83µs] motion-node: Phase 1 bring-up
   [0.27ms] clock: PLL, SYSCLK 84000000 Hz, PCLK1 42000000 Hz, PCLK2 84000000 Hz
   [62.11ms] imu: ICM-42688-P found (WHO_AM_I = 0x47)
   [62.2ms] imu: streaming with EXTI (PC7) + DMA2
   [62.31ms] Type something: every character is echoed back.
   [1.06s] stream: 999 samples/s, 0 missed, 0 errors
   [1.06s] imu: acc[g] +0.000 +0.000 +1.000 | gyr[dps] +0.0 +0.0 +0.0 | T 25.0 C

>> STEP 2 - Tilt the board 30 degrees to the side. ...
   [3.06s] imu: acc[g] +0.500 +0.000 +0.866 | gyr[dps] +0.0 +0.0 +0.0 | T 25.0 C
...
```

Line by line:

| Line | Meaning | Code that prints it |
|---|---|---|
| `[1.06s]` | simulated time since power-on | (added by the simulator) |
| `motion-node: Phase 1 bring-up` | the firmware has started and the serial port works | [main.c](../firmware/app/main.c) |
| `clock: PLL, SYSCLK 84000000 Hz ...` | the chip switched itself from 16 MHz to 84 MHz | [clock.c](../firmware/drivers/clock.c) |
| `WHO_AM_I = 0x47` | the firmware asked the IMU "who are you?" and got the right answer. 0x47 is fixed in the chip. | [icm42688.c](../firmware/drivers/icm42688.c) |
| `streaming with EXTI (PC7) + DMA2` | from now on the IMU itself says when data is ready, and the hardware copies it with no help from the CPU | [imu_stream.c](../firmware/drivers/imu_stream.c) |
| `stream: 1000 samples/s, 0 missed, 0 errors` | in the last second, 1000 samples were read and none were lost. The first second shows 999 because streaming starts 62 ms in. | main.c |
| `acc[g] +0.500 +0.000 +0.866` | accelerometer X, Y, Z in g | main.c |
| `gyr[dps] +0.0 +0.0 +90.0` | gyroscope X, Y, Z in degrees per second | main.c |
| `T 25.0 C` | the IMU's temperature sensor | main.c |

## 6. Run the automated tests

```sh
./run.sh test
```

```
LED LD2 Blinks  -> OK
LED LD2 Blinks At 1 Hz  -> OK
...
Samples Follow Tilt And Rotation  -> OK

All tests passed.
```

Each test starts the simulated board, runs the firmware, and checks one
thing from the outside. "Is the LED on at 0.6 s and off at 1.1 s?" "Does the
serial port print `WHO_AM_I = 0x47`?" The tests are in
[renode/phase1.robot](../renode/phase1.robot), written in almost-plain
English. Read a few: `Wait For Line On Uart` means "wait until the firmware
prints this line".

For a detailed report, open `build/test-results/log.html` in your web
browser.

## 7. Try it yourself in the simulator

```sh
./run.sh sim
```

A `(nucleo-f446re)` prompt appears. Type these one at a time:

```
start
sysbus.spi1.imu AccelerationY 1
sysbus.spi1.imu AccelerationZ 0
sysbus.spi1.imu AngularRateX -45
sysbus.gpioPortA.LD2 State
quit
```

The firmware's output shows up as lines containing `usart2:`. The first two
commands "stand the board on its edge" (gravity on Y instead of Z). Watch
`acc[g]` change in the next report.

## 8. Your first changes

Learning starts when you change something and predict what will happen.
Make your guess first, then run it.

**Exercise A: make the LED blink faster.**
In [firmware/app/main.c](../firmware/app/main.c), find the two `500u`
inside the main loop (the blink code) and change both to `250u`. Then:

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

**Exercise B: report twice per second.**
In main.c, change `#define REPORT_PERIOD_MS 1000u` to `500u`. What will
`stream: ... samples/s` show now, and why? Run `./run.sh demo` to check.
Then undo it with `git checkout firmware/app/main.c`.

(Answer: about 500. The firmware counts samples between two reports, and
reports are now 0.5 s apart. The label "samples/s" is now wrong. Fixing
it properly means dividing by the period.)

**Exercise C: a different sensor range.**
In [icm42688.c](../firmware/drivers/icm42688.c) the accelerometer is set to
±8 g (`ACCEL_FS_8G`) with `ACCEL_LSB_PER_G 4096.0f`. The datasheet says
±4 g has the value `2u << 5` and 8192 counts per g. What happens if you
change only one of the two? Try it, then run the tests.

## 9. Reading the code: a good order

Read the code in the order it was written. Each step builds on the one
before. [phase1.md](phase1.md) explains each step in more detail.

| # | File | What it does | Read it for |
|---|---|---|---|
| 1 | [firmware/startup/startup.c](../firmware/startup/startup.c) | the first code that runs after power-on, before `main()` | how a C program actually starts |
| 2 | [firmware/startup/boot.ld](../firmware/startup/boot.ld) | linker script: what goes where in flash and RAM | memory layout |
| 3 | [firmware/drivers/gpio.c](../firmware/drivers/gpio.c) | switching pins on and off (the LED) | how writing a register controls hardware |
| 4 | [firmware/drivers/clock.c](../firmware/drivers/clock.c) | speeds the chip up to 84 MHz | step-by-step hardware setup, with waiting |
| 5 | [firmware/drivers/systick.c](../firmware/drivers/systick.c) | a 1 ms timer interrupt and `millis()` | your first interrupt |
| 6 | [firmware/lib/ringbuf.c](../firmware/lib/ringbuf.c) | a circular queue | sharing data between an interrupt and `main` |
| 7 | [firmware/drivers/uart.c](../firmware/drivers/uart.c) | serial port, `printf` | interrupts + ring buffers working together |
| 8 | [firmware/drivers/spi.c](../firmware/drivers/spi.c) | sends and receives bytes on SPI | a simple bus |
| 9 | [firmware/drivers/icm42688.c](../firmware/drivers/icm42688.c) | sets up the IMU, converts its numbers | reading a datasheet into code |
| 10 | [firmware/drivers/exti.c](../firmware/drivers/exti.c), [dma.c](../firmware/drivers/dma.c) | pin interrupt, automatic copying | two more peripherals |
| 11 | [firmware/drivers/imu_stream.c](../firmware/drivers/imu_stream.c) | ties 8–10 together: 1000 samples/s without the CPU waiting | how real firmware is built |
| 12 | [firmware/app/main.c](../firmware/app/main.c) | calls everything in order, then loops forever | the big picture |

How the files depend on each other (an arrow means "uses"):

```
                         main.c
          ┌────────┬───────┼────────┬──────────────┐
          ▼        ▼       ▼        ▼              ▼
       clock.c  systick.c uart.c  icm42688.c   imu_stream.c
                            │       │    │      │    │    │
                            ▼       ▼    ▼      ▼    ▼    ▼
                       ringbuf.c  spi.c gpio.c exti.c dma.c
                                    │
                                    ▼
                    cmsis/ headers (names for every register)
```

Each `.c` file has a `.h` file next to it. The `.h` file lists what the
`.c` file offers to other files. Read the `.h` first: it is short and
explains the idea.

**A tip for any line like `SPI1->CR1 |= SPI_CR1_SPE;`:** `SPI1->CR1` is a
register (a memory address that controls hardware), `SPI_CR1_SPE` is the
name of one bit in it, and `|=` sets that bit without touching the
others. Look up the register in the reference manual RM0390 (search for
"SPI_CR1") to see what every bit does. This is the main skill Phase 1
teaches.

## 10. When the hardware arrives

1. Wire the IMU as shown in [pinout.md](pinout.md). Double-check
   power (3.3 V, **not** 5 V) and ground before plugging in.
2. Install the flashing tool: `brew install stlink`.
3. Plug in the Nucleo with USB, then:
   ```sh
   ./run.sh build
   ./run.sh flash
   screen /dev/tty.usbmodem* 115200        # quit: press Ctrl-A, then K
   ```
4. You should see the same lines as in the demo. Tilt the board and watch
   the numbers.
5. Then work through the checklist at the end of [phase1.md](phase1.md) and
   measure the timings in [measurements.md](measurements.md) with the logic
   analyzer. That is the part the simulator cannot do.

## 11. If something goes wrong

| Problem | Fix |
|---|---|
| `Docker is installed but not running` | open Docker Desktop and wait until it says "running" |
| `permission denied: ./run.sh` | `chmod +x run.sh` |
| build errors after changing code | read the **first** error line: it names the file and line number |
| `build/ was made outside Docker` | harmless: the script rebuilds from scratch. Or run `./run.sh clean`. |
| a test fails and you don't know why | open `build/test-results/log.html`. It shows each step of the test and where it stopped. |
| on the real board, `imu: NOT found (WHO_AM_I = 0x00)` or `0xFF` | nothing is answering on MISO: check the wiring, the 3.3 V power and the CS wire (PB6). The comments in main.c list more causes. |
| on the real board, no text at all | wrong serial port or speed: try `ls /dev/tty.usbmodem*` and use exactly 115200 |
