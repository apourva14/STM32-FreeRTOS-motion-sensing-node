# RTOS design (Phase 2)

How the firmware is split into FreeRTOS tasks, which task gets which
priority and why, and how they share data without corrupting it. Code:
[firmware/app/](../firmware/app/). New words: [glossary.md](glossary.md#freertos).

## The tasks

```
 ICM-42688-P --INT1--> EXTI --> DMA (SPI1) --done--> DMA interrupt
                                                         | task notification
                                                         v
                            +---------------------- sensor_task (prio 5, 1000/s)
                            | 16-byte records            | imu_sample_t (queue, 16 deep)
                            v                            v
                  logger_task (prio 2)          fusion_task (prio 4, 400/s)
                  512-byte blocks -> SD card     Madgwick filter
                  f_sync() every second               | nav_state (critical section)
                                                      v
           any task --app_log()--> text queue --> telemetry_task (prio 3, 100/s)
                                                  COBS frames -> USART2 -> Mac
                                  blink_task (prio 1): LD2 at 1 Hz
                                  idle task  (prio 0): runs when nothing else can
```

| Task | Priority | Runs | Waits on | Stack (words) | Never used (simulator) |
|---|---|---|---|---|---|
| `sensor_task` | 5 | 1000 times/s | task notification from the DMA interrupt | 512 | 1416 bytes |
| `fusion_task` | 4 | 400 times/s | `xTaskDelayUntil`, 5 ticks | 384 | 1116 bytes |
| `telemetry_task` | 3 | 100 times/s | `xTaskDelayUntil`, 20 ticks | 512 | 1356 bytes |
| `logger_task` | 2 | ~31 times/s | the "full blocks" queue | 768 | 2496 bytes |
| `blink_task` | 1 | 2 times/s | `xTaskDelayUntil`, 1000 ticks | 128 | – |

The "never used" column comes from the STATUS frame (FreeRTOS's stack
"high-water mark"). Stack use depends on which code runs, not on timing, so
the simulator's numbers are a fair guide. Check them again on the board.

## Why these priorities

FreeRTOS always runs the **highest-priority task that is ready**. When a
more important task becomes ready, it takes the CPU at once (preemption).
So the priority order decides who waits when two things want the CPU at the
same moment.

The rule used here is the classic one, **rate-monotonic**: the task with
the shortest deadline gets the highest priority.

1. **sensor_task (5)** has a new sample every 1 ms. The DMA buffer it
   reads from is overwritten by the next sample, so if it has not run within
   1 ms the sample is gone. Shortest deadline, highest priority. Its work is
   tiny: convert 6 numbers, one queue send, copy 16 bytes for the logger.
2. **fusion_task (4)** runs every 2.5 ms. The queue between sensor and fusion
   holds 16 samples (16 ms), so fusion can be late once in a while without
   losing data. But it should run on time, because its output goes to the
   telemetry.
3. **telemetry_task (3)** runs every 10 ms. If it is late, a frame is late;
   nothing is lost. Writing to the UART does not block, because the UART is
   interrupt-driven with a 256-byte buffer (a 51-byte frame always fits).
4. **logger_task (2)** has no deadline of its own, only a buffer: 16 blocks
   of 512 bytes, which is half a second of samples. But it does the slowest
   thing in the system: an SD card can stay busy for 100+ ms after a write.
   At a low priority, that wait never delays the tasks above it.
5. **blink_task (1)** is only there so you can see the board is alive.
6. **idle (0)** belongs to FreeRTOS. The time it gets is the free CPU time
   (the CPU load in the STATUS frame is 100 % minus the idle share).

**What goes wrong with the wrong order?** Swap the logger and the sensor
task: while the card is busy, the logger keeps the CPU, the sensor task
cannot run, and samples are overwritten. The STATUS frame shows it as
`sensor_overruns` (several notifications counted before the task woke up)
and as an IMU rate below 1000. Even in the simulator, where the card is
never busy, the swap is visible: swapping `PRIO_SENSOR` and `PRIO_LOGGER`
in [app.h](../firmware/app/app.h) raised the worst latency from 6 µs to
269 µs and spread the sensor period from 998–1002 µs to 735–1265 µs,
because the sensor task now waits whenever a higher task runs.

## Interrupt priorities

Interrupts are not tasks: any interrupt preempts every task. Among
themselves, a **lower number is more urgent** (Cortex-M convention, 0 to 15
on the STM32F4).

| Interrupt | Priority | Calls FreeRTOS? | Why this level |
|---|---|---|---|
| DMA2 stream 0 (IMU transfer done) | 5 | yes: `vTaskNotifyGiveFromISR` | Releases CS and wakes the sensor task; most urgent of ours |
| EXTI9_5 (IMU data ready) | 6 | no | Starts the DMA transfer |
| USART2 | 7 | no | One byte at a time; a few µs late is harmless |
| PendSV, SysTick (FreeRTOS) | 15 | – | Task switching and the tick: least urgent, by FreeRTOS's design |

`configMAX_SYSCALL_INTERRUPT_PRIORITY` is **5**
([FreeRTOSConfig.h](../firmware/app/FreeRTOSConfig.h)). That draws a line:

- Interrupts at priority **5 to 15** may call the `...FromISR` FreeRTOS
  functions. FreeRTOS masks these while it updates its own lists, for a few
  dozen cycles each time.
- Interrupts at **0 to 4** are never masked by FreeRTOS, so they have the
  lowest possible latency, but they must not call FreeRTOS at all. We have
  none yet; a motor-control loop would go there.

If an interrupt above the line calls FreeRTOS, its lists can be corrupted
at random. FreeRTOS checks this with `configASSERT` (the port's
`vPortValidateInterruptPriority`), and that is why `main()` calls
`NVIC_SetPriorityGrouping(0)`: with all 4 bits used for preemption
priority, the numbers above mean exactly what they say.

## How the tasks share data

Two tasks (or a task and an interrupt) touching the same variable at the
same time can see half-updated values. Each kind of sharing here has a
reason it is safe:

| What | Between | How | Why it is safe |
|---|---|---|---|
| "a sample is ready" | DMA interrupt → sensor_task | task notification | FreeRTOS's lightest signal; counts, so missed wake-ups are visible |
| Samples | sensor → fusion | queue of 16 `imu_sample_t` | A queue copies the data in and out; designed for this |
| Log records | sensor → logger | pool of 16 blocks + "free" and "full" queues of block numbers | Each block belongs to one task at a time; only numbers are passed |
| Orientation | fusion → telemetry | `nav_state_publish/get` with `taskENTER_CRITICAL` | 48 bytes copied with interrupts (5..15) masked, about 1 µs |
| Timing windows | sensor, fusion → telemetry | `app_timing_*`, critical section | Same |
| Counters (`g_cnt`) | one writer each → telemetry | plain `volatile uint32_t` | One writer per counter, and a 32-bit read or write is a single instruction |
| Text messages | any task → telemetry | `app_log()`: mutex around `vsnprintf`, then a queue | newlib's `vsnprintf` is not safe in two tasks at once |
| The UART | telemetry only | – | The TX ring buffer allows one writer; `printf` is used only before the scheduler starts |
| SPI1 / SPI2 | sensor / logger only | – | One owner each, so no locks |

## Timing choices

- **Tick 2000 Hz (0.5 ms)**, not the usual 1000 Hz: the fusion task must
  run every 2.5 ms, which is 5 ticks at 2000 Hz. At 1000 Hz it would have to
  be 2 or 3 ms. The cost is 2000 tick interrupts per second, each about
  1 µs, so about 0.2 % CPU.
- **`xTaskDelayUntil`, not `vTaskDelay`**, for every periodic task.
  `vTaskDelay(5)` sleeps 5 ticks from *now*, so the task's own run time is
  added to each period and the rate drifts. `xTaskDelayUntil(&last, 5)` wakes
  5 ticks after the *previous wake-up*, so the period stays fixed.
- **Time stamps come from TIM2**, a 32-bit timer counting microseconds
  ([timebase.c](../firmware/drivers/timebase.c)). It wraps after 71.6
  minutes; unsigned subtraction (`now - then`) still gives the right
  difference across the wrap. The guide suggests the DWT cycle counter
  (12 ns resolution) or another timer. TIM2 was chosen because it also
  serves as the run-time-statistics clock and the delay function, and 1 µs
  resolution is enough for periods of 1000 and 2500 µs. Switching to DWT for
  finer jitter numbers is a good exercise.
- **The fusion filter uses the IMU's time stamps**, not its own wake-up
  times, to compute `dt`. The gyro is integrated against the IMU's clock, so
  jitter in when the fusion task runs does not turn into orientation error.

## Memory

- FreeRTOS heap ([heap_4](../firmware/third_party/FreeRTOS-Kernel/portable/MemMang/heap_4.c)):
  32 KB. Tasks, queues and the mutex are created once at start-up, nothing
  is freed. In the simulator the heap never dropped below 20 920 bytes free,
  so about 11.8 KB is used.
- Static buffers: the logger's block pool (8 KB), FatFS's file system and
  file objects (about 1.1 KB), the UART ring buffers (512 bytes).
- Total RAM in use: about 43 KB of 128 KB (`./run.sh build` prints it).

## When something goes badly wrong

[rtos_hooks.c](../firmware/app/rtos_hooks.c) handles three fatal errors:
a failed `configASSERT`, a task overflowing its stack
(`configCHECK_FOR_STACK_OVERFLOW 2`: checked at every task switch), and a
full heap. Each one switches off interrupts, prints `FATAL: ...` straight to
the UART (bypassing the ring buffer, which needs interrupts), and blinks LD2
fast forever. **A fast-blinking LED means: open a terminal and read the
FATAL line.** (`screen /dev/tty.usbmodem* 115200` shows it as plain text
among the binary frames.) The tests check that no FATAL appears.

## Exercises

1. Swap `PRIO_LOGGER` and `PRIO_SENSOR`, and add a 5 ms busy loop (one
   that does not call `vTaskDelay`) after each block write in the logger.
   Predict the STATUS numbers first, then run `./run.sh demo`.
2. Make the sample queue 2 deep instead of 16, and make the fusion task
   take 3 ms (busy loop). What do `queue_drops` and `fusion_empty` do?
3. Shrink `STACK_FUSION` until the firmware stops with
   `FATAL: stack overflow in task 'fusion'`. How close was the STATUS
   frame's "never used" number to the real margin? (It may also crash
   without the message: an overflow can wreck other memory before FreeRTOS
   checks, at the next task switch. That is why stacks get a safety margin.)
