# Phase 1 walkthrough: bare-metal bring-up

> First time here? Do [getting-started.md](getting-started.md) first, so you
> have seen the firmware run. Look up unfamiliar words in the
> [glossary](glossary.md).

> **Reading this on `main`?** Phase 2 changed a few things described here:
> FreeRTOS now owns SysTick (so `systick.c` is gone; TIM2 counts time,
> [timebase.c](../firmware/drivers/timebase.c)), `main.c` creates tasks
> instead of looping, and the output is binary telemetry instead of text.
> To see the code exactly as described on this page, check out the tag
> (below). [phase2.md](phase2.md) describes what changed.

This page explains what each Phase 1 step adds and why, in the order the
code was written. Every step has a git tag, so you can check out one step at
a time and read only what changed:

```sh
git checkout phase1-step1      # then step2 ... step5
git diff phase1-step3 phase1-step4 --stat   # what step 4 added
git checkout main              # back to the latest
```

"Bare metal" means no HAL and no RTOS: the code writes the chip's registers
directly, using only the register names from the CMSIS headers in
`firmware/cmsis/`. Keep the reference manual open while reading:
**RM0390** (STM32F446 reference manual). The code comments name the chapter
for each peripheral.

---

## Step 1: startup code, linker script, blink (`phase1-step1`)

**Files:** [startup.c](../firmware/startup/startup.c),
[boot.ld](../firmware/startup/boot.ld), [gpio.c](../firmware/drivers/gpio.c).

What happens at reset, before `main()` runs:

1. The CPU reads two words from the start of flash (0x08000000). The first
   word is the initial stack pointer and the second is the address of
   `Reset_Handler`. This start of flash is the **vector table**: the stack
   pointer, then one function address per exception and interrupt.
   `g_vector_table` in startup.c is that table; the linker script puts it
   first with `KEEP(*(.isr_vector))`.
2. `Reset_Handler` turns on the FPU, because the compiler is allowed to use
   float instructions anywhere. It then copies initialised globals
   (`.data`) from flash to RAM and zeroes the uninitialised ones (`.bss`).
   C assumes both have been done before `main()`.
3. It calls `main()`.

The linker script decides where everything goes. `.data` has two
addresses: where it is stored (flash, `AT > FLASH`) and where the code uses
it (RAM). The symbols `_sidata`, `_sdata` and `_edata` tell `Reset_Handler`
what to copy, and where from and to.

Every interrupt handler in the vector table is a **weak alias** of
`Default_Handler`. If you write a function called `USART2_IRQHandler`, yours
replaces the alias automatically. If you misspell the name, the interrupt
lands in `Default_Handler`, which loops forever. A debugger stopped there
usually means a typo.

**Try it:** open `build/app.map` and find `g_vector_table` (0x08000000),
`.data`, `.bss` and `_estack`.

## Step 2: clock tree and SysTick (`phase1-step2`)

**Files:** [clock.c](../firmware/drivers/clock.c),
`systick.c` (at the `phase1-step5` tag: `git show phase1-step5:firmware/drivers/systick.c`),
[docs/clocks.md](clocks.md).

After reset the chip runs from the internal 16 MHz oscillator (HSI). Step 2
starts the PLL (a frequency multiplier) and switches the CPU to 84 MHz.
The order matters:

1. Set the **flash wait states** first. Flash cannot answer as fast as an
   84 MHz CPU asks, so the CPU must wait 2 extra cycles per read. Switching
   the clock before setting this makes the CPU read garbage from flash and
   crash.
2. Configure the PLL (M, N, P, Q), switch it on, and wait for "PLL ready".
3. Set the bus dividers. APB1 is limited to 45 MHz, so it uses /2 = 42 MHz.
4. Switch the system clock to the PLL and wait until the hardware confirms.

Every "wait for" has a timeout, so a broken clock gives an error message
instead of a silent hang.

**SysTick** is a 24-bit down-counter built into every Cortex-M. Loaded with
84 000 − 1, it reaches zero once per millisecond and runs
`SysTick_Handler`, which increments a counter. `millis()` reads that
counter. `delay_ms()` compares `millis() - start`; the unsigned subtraction
gives the right answer even when the counter wraps around after 49 days.

All the numbers (BRR, SPI divider, SysTick reload) come from the clock tree,
which is why [clocks.md](clocks.md) lists them in one place.

## Step 3: interrupt-driven UART with ring buffers (`phase1-step3`)

**Files:** [uart.c](../firmware/drivers/uart.c),
[ringbuf.c](../firmware/lib/ringbuf.c), [syscalls.c](../firmware/startup/syscalls.c).

USART2 is wired to the ST-LINK, which shows up on the Mac as a USB serial
port. At 115200 baud one character takes about 87 µs, which is 7300 CPU
cycles. Waiting for each one would waste the CPU, so:

- **Sending:** `uart2_write()` puts the bytes in a TX ring buffer and turns
  on the "TX empty" interrupt. Each time the UART can take a byte, the
  interrupt handler moves one from the buffer to the data register. When the
  buffer is empty, the handler turns the interrupt off again.
- **Receiving:** every received byte raises an interrupt, and the handler
  puts it in an RX ring buffer. `main` takes bytes out when it has time.

A **ring buffer** is an array plus two indices: `head` (where the producer
writes next) and `tail` (where the consumer reads next). With exactly one
producer and one consumer (an interrupt and `main`), it needs no locks:
each side writes only its own index. Two details make it safe:

- The indices are `volatile`, so the compiler re-reads them every time.
- A **compiler barrier** makes sure the byte is stored before `head`
  moves. Otherwise the compiler could reorder the two, and the reader could
  see the new `head` before the data.

`printf()` comes from newlib (the C library). It formats the text and
calls `_write()`, which we provide in uart.c, and that calls
`uart2_write()`. syscalls.c has empty versions of the other "operating
system" functions newlib expects.

## Step 4: SPI and the IMU, polling (`phase1-step4`)

**Files:** [spi.c](../firmware/drivers/spi.c),
[icm42688.c](../firmware/drivers/icm42688.c).

SPI sends and receives at the same time: for every byte out, one byte
comes in. To read a register of the ICM-42688-P:

```
CS low
send 0x75 | 0x80   (WHO_AM_I address; bit 7 = 1 means read)  -> receive junk
send 0x00          (dummy, only to make the clock run)        -> receive 0x47
CS high
```

Reading 14 bytes in a row from address 0x1D (a "burst") gets temperature,
accelerometer and gyroscope in one go. The address goes up by one after
each byte, so this needs one address byte and 14 dummy bytes.

The data comes high byte first ("big-endian"); `be16()` puts the two bytes
back together and the cast to `int16_t` makes it signed. To get physical
units, divide by the sensitivity for the chosen range: 4096 counts per g at
±8 g, and 32.8 counts per °/s at ±1000 °/s (datasheet tables).

Things that commonly go wrong on real hardware, and what you would see:

| Symptom | Likely cause |
|---|---|
| WHO_AM_I reads 0x00 or 0xFF | MISO not connected, IMU not powered, or CS not wired |
| WHO_AM_I is some other constant | wrong SPI mode, or MOSI/MISO swapped |
| Values stuck at one number | sensors not switched on (PWR_MGMT0) |
| Gyro noisy for the first ~30 ms | normal: gyro start-up time |

## Step 5: data-ready interrupt + DMA (`phase1-step5`)

**Files:** [exti.c](../firmware/drivers/exti.c),
[dma.c](../firmware/drivers/dma.c),
[imu_stream.c](../firmware/drivers/imu_stream.c).

Polling reads a sample when `main` gets round to it, so samples get lost or
read twice. Now the IMU decides: each new sample (1000 per second) pulses
its INT1 pin, and the hardware does the rest.

```
INT1 ↑ on PC7
  └─ EXTI line 7 → EXTI9_5_IRQHandler            (CPU, about 1 µs)
       CS low, start DMA2 stream 0 (RX) and stream 3 (TX)
  └─ DMA + SPI move 15 bytes                      (no CPU, about 46 µs)
  └─ DMA2 stream 0 "transfer complete" → DMA2_Stream0_IRQHandler  (CPU)
       CS high, publish the buffer, count the sample
```

- **EXTI:** the SYSCFG register `EXTICR` selects which port feeds EXTI line 7
  (port C). Lines 5 to 9 share one interrupt handler. The "pending" bit is
  cleared by writing 1 to it.
- **DMA:** a stream copies bytes when the peripheral asks for them. SPI1
  RX asks DMA2 stream 0 and SPI1 TX asks stream 3, both on channel 3 (fixed
  by the chip; see the request-mapping table in RM0390). The RX stream is
  started before the TX stream, so it is ready before the first byte
  arrives.
- **Double buffer:** the DMA fills one buffer while `main` may be reading
  the other. When a transfer finishes, the two buffers swap roles.
  `imu_stream_latest()` masks interrupts during its short copy, so the swap
  cannot happen halfway through the copy.
- **Priorities** (lower number = more urgent): DMA complete 5, EXTI 6,
  USART2 7, SysTick 15. CS stays low until the DMA handler runs, so that
  handler gets the highest priority.
- **Debug pins:** PC8 toggles when the EXTI handler starts and PC9 when the
  DMA is done. On a logic analyzer they show the latency and the transfer
  time. [measurements.md](measurements.md) lists what to measure.

---

## How the simulation fits in

[renode/phase1.robot](../renode/phase1.robot) runs the real `app.elf` and
checks it from the outside: the LED, the registers, the UART output, and the
IMU values after "tilting" the simulated IMU. Each test is a few lines and
worth reading. Renode has no ICM-42688-P, so
[renode/models/ICM42688P.cs](../renode/models/ICM42688P.cs) is a small model
written for this project. It models only the registers this firmware uses.

The simulation does **not** show:

- **Timing.** In Renode an SPI transfer takes zero time.
- **Electrical problems.** Wiring, pull-ups, signal quality.
- **Some hardware rules.** For example, the model does not check the
  SPI mode, the DMA channel number, or the `SYSCFG_EXTICR` routing (Renode's
  STM32F4 connects pin N of every port to EXTI line N).

The real board is the final check for all three.

## Still to do on the real board

- [ ] Flash, see the banner and `imu: ICM-42688-P found (WHO_AM_I = 0x47)`.
- [ ] Tilt the board and check that about 1 g moves between axes; check that
      rotating it shows up on the gyro.
- [ ] Fill in every row of [measurements.md](measurements.md).
- [ ] Optional: output SYSCLK / 4 on PA8 (MCO1) and measure 21 MHz
      ([clocks.md](clocks.md)).
