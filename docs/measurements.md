# Measurements (Phase 1)

Renode shows that the logic is right. It cannot show timing: it does not run
the CPU cycle by cycle, and in simulation an SPI transfer takes zero time.
This page lists the timing numbers to measure on the real board with the
logic analyzer. The **Expected** column is worked out from the code. Fill in
**Measured**, and if the two disagree, find out why. That gap is usually
where you learn the most.

## Setup

- Wiring: the channel plan is in [pinout.md](pinout.md#logic-analyzer-channels-suggested)
  (CH0 SCK, CH1 MOSI, CH2 MISO, CH3 CS, CH4 INT1, CH5 PC8, CH6 PC9, CH7 PA2).
  Connect the analyzer's GND to a Nucleo GND.
- Software: PulseView (from sigrok.org) works with the common $10 8-channel
  analyzers ("fx2lafw" driver).
- Sample rate: use the highest the analyzer supports, usually 24 MHz, which
  is about 42 ns per sample. SCK runs at 2.625 MHz, so each SCK period gets
  about 9 samples. That is enough to decode, but too coarse to measure edges
  to better than about ±42 ns.
- Decoders to add in PulseView:
  - SPI on CH0–CH3, with CPOL = 1, CPHA = 1 (mode 3) and CS active low.
  - UART on CH7 at 115200 baud.
- Firmware: the `phase1-step5` tag. PC8 toggles when the EXTI handler starts.
  PC9 toggles when the DMA transfer has finished
  ([imu_stream.c](../firmware/drivers/imu_stream.c)).

## What to measure

| # | What | How (on the analyzer) | Expected | Measured |
|---|---|---|---|---|
| 1 | LD2 blink period (Step 2) | Move CH7 to PA5 (D13) for this one. Time from one rising edge to the next. | 1.000 s (500 ms on, 500 ms off) | |
| 2 | UART bit time (Step 3) | Width of one bit on CH7 (PA2). | 8.69 µs. BRR = 365 gives 42 MHz / 365 = 115 068 baud, which is 0.11 % slow; that is fine (UART tolerates about 2 %). | |
| 3 | SPI clock (Step 4) | SCK period on CH0. | 381 ns (84 MHz / 32 = 2.625 MHz) | |
| 4 | WHO_AM_I transaction (Step 4) | Decoded SPI at power-up. | MOSI `F5 00`, MISO `xx 47` (0x75 with bit 7 set = 0xF5) | |
| 5 | INT1 period | CH4, rising edge to rising edge. | 1.000 ms (1 kHz ODR). The IMU's own oscillator sets this, so a small error is normal: write down what you see. | |
| 6 | INT1 pulse width | CH4 high time. | about 100 µs (datasheet default pulse length) | |
| 7 | Interrupt latency | CH4 rising edge → first CH5 edge. | well under 1 µs. Hardware interrupt entry is 12 CPU cycles (143 ns at 84 MHz), plus the first lines of the handler. | |
| 8 | INT1 → CS low | CH4 rising → CH3 falling. | a little more than #7 (clear the flag, check busy, then CS low) | |
| 9 | Transfer length | CH3 low time. | ≥ 45.7 µs (15 bytes × 8 bits / 2.625 MHz), plus any gaps between bytes | |
| 10 | Gaps between bytes | SCK idle time between bytes inside one transfer. | small (DMA refills the SPI as soon as TXE is set) | |
| 11 | End to end | CH4 rising → CH6 edge. | about #8 + #9 + DMA interrupt entry: roughly 50 µs | |
| 12 | Jitter | Repeat #7 over a few hundred samples (PulseView's measurement tools, or export to CSV and use a script). Note the minimum and maximum. | small. Only the DMA handler (priority 5) and the short section with interrupts masked in `imu_stream_latest()` can delay the EXTI handler. | |
| 13 | Missed samples | UART output, the `stream: ...` line. | `1000 samples/s, 0 missed, 0 errors` | |

## Questions to answer from the numbers

- How much of each millisecond is SPI busy (#9 / #5)? How fast could SPI
  run before the IMU's limit (24 MHz) or the wiring becomes the problem?
- Does the jitter (#12) change while you type into the terminal (UART
  interrupts)? It should not, because USART2 has a lower priority (7) than
  EXTI (6). If it does, find out why.
- What happens to #13 if you change the SPI divider to /256
  (`SPI_CR1_BR` in [spi.c](../firmware/drivers/spi.c))? Work it out first,
  then measure.

## Notes

Write down anything surprising here: date, firmware commit, and what you saw.
