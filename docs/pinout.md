# Pin plan (Nucleo-F446RE)

Check every row against the board manual **UM1724** (Nucleo-64) and the
**STM32F446RE datasheet** (alternate-function table) before wiring. The
"Arduino" column is the label printed next to the header on the Nucleo board,
which is the easiest way to find a pin.

| Function | MCU pin | Arduino label | Mode | Note |
|---|---|---|---|---|
| LED LD2 (green) | PA5 | D13 | GPIO output | On-board LED |
| User button B1 | PC13 | – | GPIO input | On-board, pressed = low (not used in Phase 1) |
| USART2 TX | PA2 | (D1) | AF7 | Wired to the ST-LINK USB serial port; not on the Arduino header by default |
| USART2 RX | PA3 | (D0) | AF7 | Same |
| IMU SPI1 SCK | PB3 | D3 | AF5 | PB3 is also the ST-LINK SWO pin; fine as long as you don't use SWO tracing |
| IMU SPI1 MISO | PB4 | D5 | AF5 | Connect to the breakout's SDO/AD0 |
| IMU SPI1 MOSI | PB5 | D4 | AF5 | Connect to the breakout's SDI/SDA |
| IMU chip select | PB6 | D10 | GPIO output | Driven by firmware: low = selected |
| IMU INT1 (data ready) | PC7 | D9 | GPIO input, EXTI line 7 | Rising edge = new sample |
| SD SPI2 SCK / MISO / MOSI | PB13 / PB14 / PB15 | – (morpho CN10) | AF5 | Phase 2 |
| SD chip select | PB12 | – (morpho CN10) | GPIO output | Phase 2 |
| Timing debug pin 1 | PC8 | – (morpho CN10) | GPIO output | Toggles on each data-ready interrupt |
| Timing debug pin 2 | PC9 | – (morpho CN10) | GPIO output | Toggles on each DMA transfer-complete |

Why SPI1 uses PB3/PB4/PB5 and not the default PA5/PA6/PA7: PA5 is the LED.

## Wiring the ICM-42688-P breakout

Breakouts label their pins differently; match by function:

| Breakout pin | Nucleo |
|---|---|
| VCC / 3V3 | 3V3 (**not** 5V unless the breakout has a regulator) |
| GND | GND |
| SCLK / SCL | PB3 (D3) |
| SDI / SDA | PB5 (D4) |
| SDO / AD0 | PB4 (D5) |
| CS | PB6 (D10) |
| INT1 / INT | PC7 (D9) |

Keep the wires short (under ~15 cm) while you run SPI faster than a few MHz.

## Logic-analyzer channels (suggested)

| Channel | Signal |
|---|---|
| CH0 | PB3 SCK |
| CH1 | PB5 MOSI |
| CH2 | PB4 MISO |
| CH3 | PB6 CS |
| CH4 | PC7 INT1 |
| CH5 | PC8 debug 1 |
| CH6 | PC9 debug 2 |
| CH7 | PA2 USART2 TX |

Also connect a logic-analyzer GND to a Nucleo GND pin.
