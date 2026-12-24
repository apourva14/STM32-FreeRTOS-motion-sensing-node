# Clock tree (Phase 1)

After reset the STM32F446 runs from **HSI**, its internal 16 MHz RC
oscillator. `clock_init()` in [firmware/drivers/clock.c](../firmware/drivers/clock.c)
multiplies that up with the main PLL:

```
HSI 16 MHz ── /M (8) ──> 2 MHz ── xN (168) ──> VCO 336 MHz ─┬─ /P (4) ──> SYSCLK  84 MHz
                                                           └─ /Q (7) ──> PLL48CLK 48 MHz (USB/SDIO, later)

SYSCLK 84 MHz ─ AHB  /1 ──> HCLK  84 MHz   CPU, SysTick, DMA, GPIO, memory
              ─ APB1 /2 ──> PCLK1 42 MHz   USART2, SPI2 (SD card), I2C   (APB1 max 45 MHz)
              ─ APB2 /1 ──> PCLK2 84 MHz   SPI1 (IMU), SYSCFG, EXTI      (APB2 max 90 MHz)
```

| Setting | Register field | Value | Why |
|---|---|---|---|
| PLL input | `RCC_PLLCFGR.PLLSRC` | HSI | Always present; the Nucleo's HSE depends on solder bridges |
| M | `RCC_PLLCFGR.PLLM` | 8 | VCO input must be 1-2 MHz; 2 MHz gives the lowest jitter |
| N | `RCC_PLLCFGR.PLLN` | 168 | VCO 336 MHz (allowed 100-432 MHz) |
| P | `RCC_PLLCFGR.PLLP` | field 1 = /4 | 336 / 4 = 84 MHz |
| Q | `RCC_PLLCFGR.PLLQ` | 7 | 48 MHz for USB later |
| R | `RCC_PLLCFGR.PLLR` | 2 | Unused output, but 0 and 1 are not allowed |
| Flash wait states | `FLASH_ACR.LATENCY` | 2 | Needed above 60 MHz at 3.3 V; set **before** switching |
| AHB / APB1 / APB2 | `RCC_CFGR.HPRE / PPRE1 / PPRE2` | /1, /2, /1 | Keep APB1 at or below 45 MHz |

## Numbers other code depends on

| Used by | Clock | Formula | Result |
|---|---|---|---|
| SysTick = FreeRTOS tick, 0.5 ms (Phase 2; Phase 1 used 1 ms) | HCLK 84 MHz | `LOAD = configCPU_CLOCK_HZ / configTICK_RATE_HZ - 1 = 84 000 000 / 2000 - 1` (FreeRTOS's port.c sets it) | 41 999 |
| TIM2, 1 µs counter (Phase 2) | 2 × PCLK1 = 84 MHz (APB1 timers run at twice PCLK1 when APB1 is divided) | `PSC = 84 000 000 / 1 000 000 - 1` | 83 |
| USART2, 115200 baud | PCLK1 42 MHz | `BRR = (42 000 000 + 57 600) / 115 200` | 365 (0x16D), error 0.03 % |
| SPI1 (IMU) | PCLK2 84 MHz | `BR = /32` | 2.625 MHz (raise later; the IMU allows 24 MHz) |
| SPI2 (SD card) start-up / after (Phase 2) | PCLK1 42 MHz | `BR = /128`, then `/8` | 328 kHz (the spec wants < 400 kHz), then 5.25 MHz |

## Checks

- [x] Simulation: `RCC_CFGR.SWS` reads "PLL" and `FLASH_ACR.LATENCY` reads 2
  (`renode/phase1.robot`, test *System Clock Runs From The PLL*).
- [x] Simulation: LD2 toggles every 500 ms of simulated time.
- [ ] **Hardware:** measure the LD2 period on PA5 with the logic analyzer.
  Expected 1.000 s ± 1 % (HSI accuracy). Record the result here.
- [ ] **Hardware (optional):** route the PLL output divided by 4 to the MCO1
  pin (PA8, Arduino D7; `RCC_CFGR.MCO1` = PLL, `MCO1PRE` = /4) and measure
  21 MHz directly. (MCO2 would be on PC9, which this project uses as a debug pin.)

## Going to 180 MHz later

Needs, in this order: PWR clock on, voltage scale 1, PLL N=360 (with M=8,
P=/2), **over-drive** on (`PWR_CR.ODEN`, wait `ODRDY`, then `ODSWEN`, wait
`ODSWRDY`), 5 flash wait states, APB1 /4 and APB2 /2, then switch. Read the
PWR and RCC chapters of RM0390 before you try.
