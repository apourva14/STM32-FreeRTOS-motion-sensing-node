# Glossary

Plain-language meanings of the words used in this project's code and docs.
Grouped by topic; skim it once, then come back when a word is new.

## The chip and its memory

| Word | Meaning |
|---|---|
| **Microcontroller (MCU)** | A whole small computer on one chip: CPU, memory, and built-in hardware helpers (peripherals). Ours is the STM32F446RE. |
| **Cortex-M4** | The CPU design inside the STM32, made by Arm. "M4F" means it has an FPU (hardware for float maths). |
| **Firmware** | The program that runs on the microcontroller. Ours is the code in `firmware/`. |
| **Flash** | Memory that keeps its contents without power. The program lives here (512 KB, starting at address 0x08000000). |
| **RAM** | Fast working memory, erased at power-off. Variables and the stack live here (128 KB, starting at 0x20000000). |
| **Stack** | RAM used for function calls and local variables. It starts at the top of RAM and grows downward. |
| **Peripheral** | A hardware block inside the chip that does one job: GPIO, UART, SPI, DMA, timers... |
| **Register** | A memory address that is connected to hardware instead of storage. Writing to it changes what the hardware does; reading it tells you the hardware's state. Example: writing a 1 to a bit of `GPIOA->BSRR` turns pin PA5 on. |
| **Bit / bit field** | Registers are 32 bits. Each bit, or small group of bits, is a separate setting with its own name, e.g. `SPI_CR1_SPE` (SPI enable). |
| **Reference manual (RM0390)** | ST's big document that describes every register of the STM32F446. The **datasheet** is a different document: it has the pins and electrical limits. |
| **CMSIS headers** | Files from ST and Arm that give every register and bit a name, so the code says `SPI1->CR1` instead of `*(uint32_t *)0x40013000`. They contain names only, no driver code. |
| **Bare metal** | Programming without an operating system, writing to the registers directly. |
| **HAL** | "Hardware Abstraction Layer": ST's ready-made driver library. We don't use it in Phase 1, so you learn what it does underneath. |

## Building

| Word | Meaning |
|---|---|
| **Cross-compiler** | A compiler that runs on your Mac but produces code for a different CPU. Ours is `arm-none-eabi-gcc`. |
| **CMake / Ninja** | CMake reads `CMakeLists.txt` (the list of files and settings) and writes build instructions; Ninja carries them out. |
| **Linker script** (`boot.ld`) | Tells the linker where flash and RAM are, and what to put where. |
| **ELF / BIN / MAP** | `app.elf`: the program plus debug info. `app.bin`: only the raw bytes for flash. `app.map`: a report of the address of every function and variable. |
| **Vector table** | A list at the very start of flash: the starting stack address, then the address of the function to run for reset and for each interrupt. |
| **Reset handler** | The first function that runs after power-on (`Reset_Handler` in startup.c). It prepares memory, then calls `main()`. |
| **.data / .bss** | Global variables. `.data` have a starting value (copied from flash to RAM at reset); `.bss` start at zero (cleared at reset). |
| **newlib / printf** | newlib is the standard C library for small chips. Its `printf` formats text, then calls our `_write()`, which sends the text out of the UART. |

## Clocks and time

| Word | Meaning |
|---|---|
| **Clock** | The steady "tick" signal that drives the CPU and peripherals. A faster clock means more instructions per second. |
| **HSI** | The chip's built-in 16 MHz oscillator. It is used after reset. |
| **PLL** | A circuit that multiplies a clock. We turn 16 MHz into 84 MHz. |
| **SYSCLK / HCLK / PCLK1 / PCLK2** | The main clock (84 MHz) and its copies for the different internal buses. APB1 = PCLK1 = 42 MHz; APB2 = PCLK2 = 84 MHz. |
| **Wait states** | Flash is slower than an 84 MHz CPU, so the CPU must wait 2 extra clock ticks for each flash read. This must be set before speeding up. |
| **SysTick** | A simple timer inside every Cortex-M. We set it to interrupt every 1 ms, and `millis()` counts those. |

## Interrupts

| Word | Meaning |
|---|---|
| **Interrupt** | A hardware signal that makes the CPU stop what it is doing, run a special function, then continue where it was. Instead of checking "is a byte here yet?" again and again, the hardware tells you. |
| **ISR / IRQ handler** | The function that runs for an interrupt, e.g. `USART2_IRQHandler`. The name must match the vector table exactly. |
| **NVIC** | The part of the CPU that manages interrupts: on or off, and which one goes first. |
| **Priority** | When two interrupts happen together, the one with the lower number runs first. It can even interrupt the other. Ours: DMA 5, EXTI 6, UART 7, SysTick 15. |
| **Polling** | The opposite of interrupts: the program keeps checking a flag in a loop. Simple, but the CPU is busy while it waits. |
| **volatile** | A C keyword meaning "this variable can change behind your back (an interrupt can change it), so read it from memory every time". |
| **Critical section** | A short piece of code that runs with interrupts switched off (`__disable_irq()`), so no interrupt can change data halfway through. |
| **Race condition** | A bug where the result depends on the exact timing of an interrupt, so it shows up only sometimes. |

## Pins and buses

| Word | Meaning |
|---|---|
| **GPIO** | General-purpose input/output pin. The firmware can drive it high (3.3 V) or low (0 V), or read it. |
| **PA5, PB6, PC7...** | Pin names: port (A, B, C...) and pin number (0–15). PA5 is the green LED. |
| **Alternate function (AF)** | A pin can be handed to a peripheral instead of being a plain GPIO. For example PB3 with AF5 becomes the SPI1 clock. |
| **Pull-up / pull-down** | A weak internal resistor that keeps a pin high (or low) when nothing is driving it. Without one, an unconnected pin "floats" and reads random values. |
| **UART / USART** | A two-wire serial port (TX sends, RX receives). On the Nucleo, USART2 goes through the USB cable to your computer. |
| **Baud rate** | UART speed in bits per second. Ours is 115200, so one character takes about 87 µs. |
| **SPI** | A fast 4-wire bus: **SCK** (clock, from the master), **MOSI** (master out → device), **MISO** (device → master in), **CS** (chip select, low means "I'm talking to you"). Every byte sent also receives a byte. |
| **Master** | The side that drives the clock and starts transfers. On our SPI bus it is the STM32. |
| **SPI mode** | Whether the clock idles high or low, and on which edge data is read. Both sides must agree. We use mode 3. |
| **Dummy byte** | A byte (0x00) sent only to make the clock run, so the device can send its answer. |
| **Burst read** | Reading several registers in a row in one transfer. The device moves to the next address after each byte. |

## The IMU

| Word | Meaning |
|---|---|
| **IMU** | Inertial measurement unit: an accelerometer plus a gyroscope in one chip. |
| **Accelerometer** | Measures acceleration, including gravity. Lying still it reads 1 g pointing "up", which tells you the tilt. |
| **g** | Earth's gravity, 9.81 m/s². |
| **Gyroscope** | Measures how fast it is rotating around each axis. |
| **dps** | Degrees per second. 360 dps is one full turn per second. |
| **ODR** | Output data rate: how many new samples per second the IMU makes. Ours is 1000 (1 kHz). |
| **Full scale (FS)** | The largest value the sensor can report. ±8 g means anything above 8 g is cut off. A smaller range gives finer steps. |
| **LSB / sensitivity** | The raw number per unit. At ±8 g, 4096 counts mean 1 g, so raw 2048 means 0.5 g. |
| **WHO_AM_I** | A register with a fixed ID value (0x47 for this chip). Reading it is the first test that SPI works. |
| **Data-ready interrupt (INT1)** | A pin on the IMU that pulses each time a new sample is ready. Ours is wired to PC7. |
| **Big-endian** | The high byte comes first. The IMU sends 16-bit values this way; the STM32 stores them the other way round (little-endian), so the code swaps them. |
| **Two's complement / int16_t** | How negative whole numbers are stored. 0xFFFF as an `int16_t` is −1. |

## Data movement

| Word | Meaning |
|---|---|
| **EXTI** | External interrupt controller: turns an edge on a GPIO pin (low→high) into an interrupt. |
| **Edge (rising/falling)** | The moment a signal changes: rising = low to high, falling = high to low. |
| **DMA** | Direct memory access: a hardware helper that copies data between a peripheral and RAM by itself, while the CPU does other things. |
| **DMA stream / channel** | A stream is one of DMA's 8 copy engines. The channel selects which peripheral it listens to. The pairing is fixed by the chip: SPI1 RX = DMA2 stream 0 channel 3. |
| **Transfer complete (TC)** | The flag (and interrupt) a DMA stream raises when it has copied everything. |
| **Ring buffer** | A fixed-size queue that wraps around at the end. Good for passing bytes from an interrupt to `main`. |
| **Double buffer** | Two buffers: hardware fills one while the program reads the other, and then they swap. You never read a half-written one. |

## FreeRTOS

| Word | Meaning |
|---|---|
| **RTOS** | Real-time operating system: a small piece of code that runs several tasks and switches between them, so each meets its deadline. Ours is FreeRTOS. "Real-time" means *on time*, not *fast*. |
| **Task** | One job of the firmware, written as an endless loop that waits, works, and waits again. Each task has its own stack. Ours: sensor, fusion, telemetry, logger, blink. |
| **Scheduler** | The part of FreeRTOS that decides which task runs: always the highest-priority task that is ready. Started by `vTaskStartScheduler()`. |
| **Priority** | How important a task is (0 = least). A higher-priority task that becomes ready takes the CPU from a lower one at once: **preemption**. |
| **Blocked / ready** | A task that waits (for time, a queue, a notification) is blocked and uses no CPU. When what it waits for happens, it becomes ready. |
| **Idle task** | FreeRTOS's own task at priority 0. It runs when no other task can; its share of the time is the free CPU time. |
| **Tick** | FreeRTOS's clock interrupt (SysTick), 2000 times a second here. Delays are counted in ticks. |
| **`xTaskDelayUntil`** | "Wake me N ticks after my last wake-up": a fixed period, unlike `vTaskDelay` ("N ticks from now"), which drifts. |
| **Queue** | A FIFO that copies items from one task (or interrupt) to another, safely. Used for samples, log blocks and text messages. |
| **Task notification** | The lightest way to wake one particular task, e.g. from an interrupt (`vTaskNotifyGiveFromISR`). Counts, so you can tell if several arrived. |
| **FromISR** | FreeRTOS functions with this ending are the ones an interrupt may call. The others may block, which an interrupt must never do. |
| **Mutex** | A lock: only one task at a time may hold it, the others wait. Protects something two tasks must not use at once (here: `vsnprintf`). |
| **Critical section** | A few lines during which task switches and most interrupts are held off (`taskENTER_CRITICAL`), so a multi-word copy cannot be interrupted half-way. Keep them very short. |
| **Heap** | Memory that FreeRTOS hands out when a task or queue is created (`heap_4.c`, 32 KB). |
| **Stack overflow** | A task using more stack than it was given, overwriting other memory. FreeRTOS checks for it at each task switch. |
| **High-water mark** | The least free stack a task has ever had. Near 0 = stack too small. |
| **Assert** | A check that stops the program with a message if something "impossible" happens (`configASSERT`). |
| **CPU load** | The share of time the CPU is busy (not in the idle task). |
| **Rate-monotonic** | The rule "shorter period → higher priority", used to choose ours ([rtos_design.md](rtos_design.md)). |

## Orientation and telemetry

| Word | Meaning |
|---|---|
| **Sensor fusion** | Combining sensors that are each wrong in a different way (gyro drifts, accelerometer is noisy) into one better estimate. |
| **Madgwick filter** | The fusion algorithm used here: follow the gyro, nudge towards gravity. `beta` sets the size of the nudge. |
| **Quaternion** | Four numbers (q0..q3) that describe any 3D rotation. No "gimbal lock" at ±90° pitch, unlike three angles. |
| **Roll / pitch / yaw** | Rotation about X (tilt sideways), Y (nose up/down) and Z (turning flat). Easy to read; computed from the quaternion on the Mac. |
| **Drift** | A slow error that grows over time: yaw drifts because only the gyro measures it. |
| **Frame** | One message in the binary telemetry: type, sequence number, time, payload, CRC ([telemetry.md](telemetry.md)). |
| **COBS** | Consistent Overhead Byte Stuffing: rewrites a frame so it has no 0x00 bytes, so 0x00 can mark frame ends. |
| **CRC** | Cyclic redundancy check: a 16-bit checksum. If one byte is damaged, the CRC no longer matches and the frame is thrown away. |
| **Sequence number** | A counter in every frame. A gap means frames were lost. |
| **Little-endian** | Multi-byte numbers sent low byte first, which is how the Cortex-M stores them. |

## SD card and files

| Word | Meaning |
|---|---|
| **SPI mode (SD)** | SD cards can talk SD's own 4-bit bus or plain SPI. SPI is slower but simple, and needs only 4 wires. |
| **Block / sector** | The unit an SD card reads and writes: 512 bytes. |
| **SDHC / standard capacity** | Cards over 2 GB (SDHC) are addressed by block number. Older, smaller ones are addressed by byte offset. `CMD58` tells which. |
| **FAT32** | The file system on almost every SD card. Mac, Windows and Linux all read it. |
| **FatFS** | A free FAT library for microcontrollers, by ChaN. It calls our `disk_read` / `disk_write`. |
| **`f_sync`** | FatFS: write all bookkeeping to the card now, so the file survives a power cut. |
| **Disk image** | A file that holds the contents of a whole disk. The simulator's SD card is one (`build/sd.img`). |

## Simulation and testing

| Word | Meaning |
|---|---|
| **Renode** | A free simulator that pretends to be the microcontroller (and the IMU), and runs the real `app.elf`. |
| **.repl file** | Renode "platform": which chip, and what is wired to which pin. See `renode/nucleo_f446re.repl`. |
| **.resc file** | Renode script: commands to run, e.g. load the board and the firmware. See `renode/nucleo_f446re.resc` (the guided demo, `renode/demo.py`, writes one for you). |
| **Model** | Code that imitates a piece of hardware in the simulator. `renode/models/ICM42688P.cs` imitates the IMU. |
| **Robot Framework** | The test tool. `renode/phase1.robot` and `renode/phase2.robot` contain the tests in near-English keywords. |
| **Docker / image / container** | Docker runs a ready-made Linux "box" (an image) on your Mac. Running one is a container. Ours holds all the tools, so you don't install them yourself. |

## Measuring real hardware

| Word | Meaning |
|---|---|
| **Nucleo-F446RE** | ST's development board with our chip, an LED, a button, and a built-in **ST-LINK** (programmer + USB serial port). |
| **Flashing** | Copying `app.bin` into the chip's flash memory (`./run.sh flash`). |
| **Logic analyzer** | A device that records several digital signals over time so you can see them on your computer (PulseView). It shows when things happen. |
| **Latency** | The delay from "something happened" to "the code reacted", e.g. from the IMU pulse to the interrupt handler starting. |
| **Jitter** | How much that delay changes from one time to the next. |
| **Debug pin** | A spare pin that the firmware toggles at interesting moments, so a logic analyzer can see them (PC8, PC9). |
