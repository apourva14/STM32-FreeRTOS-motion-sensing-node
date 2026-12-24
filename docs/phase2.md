# Phase 2 walkthrough: FreeRTOS, fusion, telemetry, SD logging

> New here? Do [getting-started.md](getting-started.md) first, and read
> [phase1.md](phase1.md): Phase 2 builds on the Phase 1 drivers. Unfamiliar
> words are in the [glossary](glossary.md#freertos).

Phase 1 ended with one `main()` loop that read the IMU by DMA and printed
text. Phase 2 turns that into a small real-time system:

- **FreeRTOS** runs four tasks with different deadlines.
- A **Madgwick filter** turns raw samples into orientation, 400 times a
  second.
- **Binary telemetry** carries the orientation to your Mac 100 times a
  second, with framing and a checksum.
- Every sample is **logged to a microSD card** as a file your Mac can open.

```sh
./run.sh demo      # watch it: tilt, roll and turn the simulated board
./run.sh test      # 13 tests (6 from Phase 1, 7 new)
./run.sh sim       # try it yourself; ./run.sh plot in a second terminal
```

![./run.sh demo, plotted: pitch, roll and yaw follow the simulated movements](media/phase2-plot.png)

The firmware is one commit, tagged `phase2`. The sections below follow the
guide's six steps, and each one lists its files.

---

## Step 1: bring up FreeRTOS

**Files:** [third_party/](../firmware/third_party/) (the kernel, as
downloaded), [FreeRTOSConfig.h](../firmware/app/FreeRTOSConfig.h),
[main.c](../firmware/app/main.c), [CMakeLists.txt](../CMakeLists.txt).

FreeRTOS is a **scheduler**. You write tasks, each an endless loop that
waits for something, does its work, and waits again. FreeRTOS switches
the CPU between them, always to the most important task that is ready.
While a task waits, it uses no CPU at all.

- **The kernel** is FreeRTOS V11.1.0, vendored (copied into the repository)
  unchanged: `tasks.c`, `queue.c` and `list.c` are the core, the
  `ARM_CM4F` port is the part written for our CPU (task switching saves and
  restores the FPU registers too), and `heap_4.c` is its memory allocator.
  Versions and licences: [third_party/README.md](../firmware/third_party/README.md).
  CMake compiles these files with warnings off (`-w`), because they are
  not ours to fix.
- **FreeRTOSConfig.h** is where FreeRTOS is configured. Every line has a
  comment. The important ones:
  - `configTICK_RATE_HZ 2000`: the scheduler's clock, 0.5 ms. The guide says
    1000 Hz, but the fusion task's 2.5 ms period is only possible with a
    0.5 ms tick ([rtos_design.md](rtos_design.md#timing-choices)).
  - `configMAX_SYSCALL_INTERRUPT_PRIORITY 5`: interrupts that call
    FreeRTOS must be at priority 5 or lower in urgency
    ([rtos_design.md](rtos_design.md#interrupt-priorities)).
  - `configCHECK_FOR_STACK_OVERFLOW 2` and `configASSERT`: catch mistakes
    and report them ([rtos_hooks.c](../firmware/app/rtos_hooks.c)).
  - `configGENERATE_RUN_TIME_STATS 1`: FreeRTOS records how long each task
    runs, which is what the CPU-load number is computed from.
- **FreeRTOS owns SysTick now.** The Phase 1 `systick.c` driver is gone. Its
  `millis()` and delays moved to TIM2, a microsecond counter
  ([timebase.c](../firmware/drivers/timebase.c)). That timer also stamps
  every IMU sample and feeds the run-time statistics.
- **Three handlers** (`SVC_Handler`, `PendSV_Handler`, `SysTick_Handler`) come
  from the port. FreeRTOSConfig.h maps FreeRTOS's names onto the names in our
  vector table. FreeRTOS V11 checks that they are installed by reading
  `SCB->VTOR`, the register that says where the vector table is. So
  [startup.c](../firmware/startup/startup.c) now sets VTOR. The Phase 3
  bootloader will need that anyway.
- **The blink task** in main.c is the Phase 0 blink, rewritten as the
  simplest possible task: `xTaskDelayUntil` 500 ms, then toggle.

**Check:** LD2 still blinks at exactly 1 Hz (two Phase 1 tests check it).

## Step 2: the four tasks

**Files:** [app.h](../firmware/app/app.h) (diagram, priorities, shared
types), [app.c](../firmware/app/app.c), one file per task.
**Reasoning:** [rtos_design.md](rtos_design.md), which is the guide's
"priority reasoning" deliverable.

| Task | Prio | What it does |
|---|---|---|
| [sensor_task](../firmware/app/sensor_task.c) | 5 | Sleeps until the DMA interrupt sends a **task notification**, then converts the sample, puts it in a **queue** for fusion, and hands the raw values to the logger. Measures its own latency and period. |
| [fusion_task](../firmware/app/fusion_task.c) | 4 | Every 2.5 ms (`xTaskDelayUntil`): averages the 2-3 samples waiting in the queue, runs one Madgwick step, publishes the orientation. |
| [telemetry_task](../firmware/app/telemetry_task.c) | 3 | Every 10 ms: sends a STATE frame and any waiting text messages. Once a second, a STATUS frame. The only task that writes to the UART. |
| [logger_task](../firmware/app/logger_task.c) | 2 | Writes full 512-byte blocks to the SD card, `f_sync()` once a second. |

Things to notice while reading:

- **The interrupt does almost nothing.** `on_sample_ready()` in
  sensor_task.c is three lines: it notifies the task and asks for a task
  switch on exit (`portYIELD_FROM_ISR`). The work happens in the task,
  where it can be as long as needed without delaying other interrupts.
- **Nothing waits where it must not.** The sensor task never blocks on the
  queue or the logger (timeout 0). If a queue is full, the sample is counted
  as dropped instead. A real-time task that blocks on a slower one stops
  being real-time.
- **Every failure is counted** (`g_cnt` in app.h) and sent in the STATUS
  frame. So "it works" is a number you can check: 1000 samples/s, 400
  fusion runs/s, every counter 0.

**Check:** `./run.sh test`, test "All Four Tasks Keep Up".

## Step 3: Madgwick fusion

**Files:** [lib/madgwick.h](../firmware/lib/madgwick.h) (explains the
idea), [lib/madgwick.c](../firmware/lib/madgwick.c).

Neither sensor alone gives a good orientation. The gyro measures rotation
speed. Adding it up over time (integration) is smooth and quick, but small
errors add up too, so the angle **drifts**. The accelerometer measures
gravity, so it knows which way is down without drifting, but it is
**noisy**, and any acceleration (a bump, a turn) disturbs it.

Madgwick's filter does both at once. Every step it turns the orientation by
the gyro reading, then nudges it a little towards what the accelerometer
says is down. `beta` sets the size of the nudge:

- small (0.1, used after start-up): smooth, trusts the gyro;
- large (1.0, used for the first 2 seconds): snaps to gravity quickly,
  whatever position the board was switched on in.

The orientation is a **quaternion**: four numbers that describe any 3D
rotation without the "gimbal lock" problem of three angles. The Mac turns it
into roll, pitch and yaw for display ([telemetry.md](telemetry.md#state-type-1-100-per-second-40-bytes)).

**Yaw drifts, by design.** Gravity says nothing about which way the board
points horizontally (turning flat on a table does not change "down"), so
yaw is pure gyro integration. A magnetometer or a camera (PPBv2's VIO) is
needed to correct it. In the simulator the gyro is perfect, so yaw does not
drift; on the board it will, by maybe a degree per minute.

**Check:** tests "Orientation Follows A Tilt", "... Roll And Pitch
Together", and "Yaw Follows A Turn". madgwick.c is pure C with no hardware
access, so it also compiles and runs on the Mac (Phase 4 adds unit tests).

## Step 4: binary telemetry

**Files:** [lib/cobs.c](../firmware/lib/cobs.c),
[lib/crc16.c](../firmware/lib/crc16.c),
[lib/telemetry.c](../firmware/lib/telemetry.c),
[host/telemetry.py](../host/telemetry.py),
[host/telemetry_plot.py](../host/telemetry_plot.py).
**Format:** [telemetry.md](telemetry.md).

Each frame is `[type][seq][t_us][payload][crc16]`, COBS-encoded, then a
0x00 byte. COBS guarantees there is no other 0x00 in the frame, so the
receiver splits the byte stream at the zeros. The CRC catches damaged
frames, and the sequence number shows lost ones.

The host decoder counts both:

```
-- 1359 frames ok, 0 corrupt, 0 lost
```

**Check:** test "Telemetry Frames Arrive Intact". On the board, unplug and
replug the USB cable while `telemetry.py` runs. It recovers at the next
frame, and you see a few "corrupt" or "lost" frames.

## Step 5: SD card logging

**Files:** [drivers/sdcard.c](../firmware/drivers/sdcard.c) (SD protocol in
SPI mode), [drivers/sd_diskio.c](../firmware/drivers/sd_diskio.c) (the glue
FatFS needs), [third_party/fatfs/](../firmware/third_party/fatfs/) (ChaN's
FatFS R0.15a), [app/logger_task.c](../firmware/app/logger_task.c),
[host/log2csv.py](../host/log2csv.py).

- **SPI mode start-up** (sdcard.h explains each command):
  1. More than 74 clocks with CS high.
  2. `CMD0` (reset into SPI mode).
  3. `CMD8` (are you a version 2 card?).
  4. `ACMD41` in a loop until the card is ready.
  5. `CMD58` (high or standard capacity?).

  The SPI clock is 328 kHz during start-up (the spec says below 400 kHz),
  then 5.25 MHz. Blocks are read with `CMD17` and written with `CMD24`.
- **FatFS** is the file system (FAT32, like any SD card from a shop). It
  calls `disk_read` / `disk_write` in sd_diskio.c, which call our driver.
- **A pool of blocks instead of a double buffer.** The guide suggests two
  buffers. An SD card can stay busy for over 100 ms, while two blocks are
  only 32 ms of samples, so the logger uses 16 (half a second). The sensor
  task fills one, and the logger writes the full ones. Two queues of block
  numbers pass ownership back and forth ([logger_task.c](../firmware/app/logger_task.c)
  has the diagram).
- **`f_sync()` every second** writes FatFS's bookkeeping (the file size and
  FAT) to the card. A power cut then loses at most the last second.
- **While the card is busy**, the driver calls `sd_busy_hook()`, which the
  logger defines as `vTaskDelay(1)`: it sleeps instead of spinning, so the
  CPU-load number stays honest.

The files are called `LOG00000.BIN`, `LOG00001.BIN`, ... (a new one at each
power-on). Each starts with a 512-byte header. After that come 16-byte
records: the time stamp and the raw accel and gyro values.

```sh
python3 host/log2csv.py /Volumes/MOTIONNODE/LOG00000.BIN     # card in your Mac
./run.sh sdlogs                                              # simulated card
```

**About the simulator's card.** It is a 1 GiB disk image
(`build/sd.img`), smaller than real cards. Renode 1.16's SD model sends the
`CMD58` answer with its bytes reversed. With a 4 GB+ (SDHC) image, the
driver would read "standard capacity" and use the wrong addresses, so the
file system gets corrupted. Cards of 2 GB or less are standard capacity
anyway, so the reversal does not matter for them. The real board uses an
SDHC card; the only difference in the driver is `card_address()` in
sdcard.c (block number vs. byte offset).

**Check:** test "Logs Every Sample To The SD Card" (no gaps in 3000+
samples).

## Step 6: measure timing (real board only)

The firmware measures three things itself, every second, and sends them in
the STATUS frame:

- **sensor_task latency**: data-ready edge (time stamp taken in the EXTI
  interrupt) → sensor_task running.
- **sensor_task period**: time between its wake-ups (1000 µs ideal).
- **fusion_task period**: the same (2500 µs ideal).

It also measures the **CPU load**, from FreeRTOS's run-time statistics:
100 % minus the share the idle task got.

```sh
python3 host/telemetry.py /dev/tty.usbmodem* --measure 60
```

prints min / mean / max and the worst-case jitter over 60 seconds. Put the
numbers in [measurements.md](measurements.md#phase-2-step-6-task-timing-and-cpu-load).
The simulator prints numbers too (latency 4 µs, jitter ±2 µs, CPU 2.6 %).
They are **not** measurements: Renode does not model how long instructions
take ([rtos_design.md](rtos_design.md)).

The timer is TIM2 at 1 µs resolution rather than the DWT cycle counter;
[rtos_design.md](rtos_design.md#timing-choices) says why. The debug pins
PC8/PC9 from Phase 1 still toggle, so the logic analyzer can check the
firmware's own numbers.

---

## "Done when" (from the guide)

| Item | Simulator | Real board |
|---|---|---|
| Four tasks run without stack overflow or asserts | ✅ tests check STATUS (stack ≥ 256 bytes free, all counters 0) and that no `FATAL` appears | to do |
| Live plot follows the board's motion | ✅ `./run.sh demo`, `./run.sh plot` | to do |
| SD logs open on the Mac | ✅ the image's files open with mtools / `log2csv.py` | to do: card in the Mac's reader |
| Jitter and CPU numbers measured on hardware | – (cannot be done in simulation) | to do: [measurements.md](measurements.md) |

## Still to do on the real board

- [ ] Wire the microSD breakout ([pinout.md](pinout.md#wiring-the-microsd-breakout)),
      format the card as FAT32 on the Mac (Disk Utility, "MS-DOS (FAT)").
- [ ] Flash, run `python3 host/telemetry.py /dev/tty.usbmodem*`. Check the
      three TEXT lines, then STATUS frames with 1000/s, 400/s, all counters 0.
- [ ] `python3 host/telemetry_plot.py /dev/tty.usbmodem*`. Tilt, roll and
      turn the board, and watch the plot follow. Note how fast yaw drifts.
- [ ] Leave it logging a few minutes, put the card in the Mac, run
      `log2csv.py`: no gaps.
- [ ] Pull the card out while logging. The logger should report
      `sd: too many errors, logging stopped`, and the rest keeps running.
- [ ] `--measure 60`, and fill in [measurements.md](measurements.md).
- [ ] Check the numbers with the logic analyzer: PC8 (EXTI) edge-to-edge
      period, and SCK on SPI2 during an SD write.
