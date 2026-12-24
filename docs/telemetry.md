# Telemetry: the binary frame format

Since Phase 2 the board sends binary frames on USART2 (115200 baud, 8N1:
the ST-LINK USB serial port, or TCP port 3456 in the simulator) instead of
text lines. This page describes them byte by byte.

- Firmware: [lib/telemetry.c](../firmware/lib/telemetry.c) builds the
  frames, and [app/telemetry_task.c](../firmware/app/telemetry_task.c)
  decides what to send.
- Mac side: [host/telemetry.py](../host/telemetry.py) decodes them, and
  [host/telemetry_plot.py](../host/telemetry_plot.py) plots them.

## Why binary, and why COBS + CRC

Text is easy to read but slow to send and to parse. A STATE frame holds 10
floats in 51 bytes. As text with enough digits it would be about 120 bytes,
which at 100 frames per second is more than the 11 520 bytes/s that 115200
baud can carry.

Binary has one problem: the receiver must find where each frame starts.
Any byte value can appear inside the data, so no single value can mark
"frame starts here". The two tools below solve this:

- **COBS** (Consistent Overhead Byte Stuffing) rewrites a frame so that it
  contains no 0x00 byte at all, at a cost of one extra byte per 254. Then
  0x00 can mark the end of every frame. If a byte is lost, the receiver
  throws away at most one frame and is back in step at the next 0x00.
  Algorithm: [lib/cobs.c](../firmware/lib/cobs.c).
- **CRC-16** (a 16-bit checksum) catches frames that arrive damaged: a
  wrong byte, a missing byte, two frames glued together. The variant is
  CRC-16/CCITT-FALSE (polynomial 0x1021, start value 0xFFFF, no
  reflection, no final XOR). Check value: the CRC of the ASCII text
  `123456789` is 0x29B1. Code: [lib/crc16.c](../firmware/lib/crc16.c).

## The frame

Before COBS, every frame is (all numbers little-endian, low byte first):

| Bytes | Field | Meaning |
|---|---|---|
| 1 | `type` | 1 = STATE, 2 = STATUS, 3 = TEXT |
| 2 | `seq` | +1 for every frame sent, all types (wraps at 65535). A gap at the receiver = frames lost. |
| 4 | `t_us` | Board time in microseconds since power-on (TIM2; wraps after 71.6 minutes) |
| n | payload | Depends on `type`, see below |
| 2 | `crc16` | CRC-16/CCITT-FALSE over all bytes before it |

On the wire: `COBS(frame)`, then one `0x00`.

### A worked example

A TEXT frame with seq = 0x0102, t_us = 1 000 000 (0x000F4240) and the text
`hi\n`:

```
frame:  03  02 01  40 42 0F 00  68 69 0A  35 AA
        type seq    t_us         "hi\n"    crc = 0xAA35

wire:   07  03 02 01 40 42 0F  06  68 69 0A 35 AA  00
        |                      |                   end of frame
        |                      "5 bytes, then end" (no more zeros)
        "6 data bytes follow, then a zero"
```

COBS replaced the one 0x00 (the top byte of `t_us`) with a pointer: each
code byte says how far it is to the next zero. The decoder follows the
pointers and puts the zeros back.

## Payloads

### STATE (type 1): 100 per second, 40 bytes

The newest output of the fusion task. `t_us` in the header is the time
stamp of the newest IMU sample that went into it.

| Offset | Type | Field |
|---|---|---|
| 0 | 4 × float32 | quaternion q0 (w), q1 (x), q2 (y), q3 (z) |
| 16 | 3 × float32 | acceleration x, y, z in g (the average that went into the filter) |
| 28 | 3 × float32 | rotation rate x, y, z in degrees per second (same) |

The quaternion says how the board is turned compared with "flat, pointing
along X". The host turns it into roll, pitch and yaw in degrees
(`quat_to_euler` in telemetry.py):

```
roll  = atan2(q0 q1 + q2 q3, 1/2 - q1^2 - q2^2)      rotation about X
pitch = asin(-2 (q1 q3 - q0 q2))                     rotation about Y (nose up = +)
yaw   = atan2(q1 q2 + q0 q3, 1/2 - q2^2 - q3^2)      rotation about Z
```

### STATUS (type 2): once per second, 74 bytes

Health and timing over the last second.

| Offset | Type | Field | Healthy value |
|---|---|---|---|
| 0 | u16 | IMU samples handled by sensor_task in the last second | 1000 |
| 2 | u16 | fusion runs in the last second | 400 |
| 4 | u32 | data-ready pulses while a transfer was still running (`imu_missed`) | 0 |
| 8 | u32 | DMA transfer errors | 0 |
| 12 | u32 | sensor_task woke up too late, a sample was overwritten (`sensor_overruns`) | 0 |
| 16 | u32 | no sample for 20 ms (`sensor_timeouts`) | 0 |
| 20 | u32 | sample queue full (`queue_drops`) | 0 |
| 24 | u32 | no free log block (`log_drops`) | 0 |
| 28 | u32 | fusion woke up with no new samples (`fusion_empty`) | 0 |
| 32 | u32 | 512-byte blocks written to the SD card | +31 per second |
| 36 | u32 | SD write or sync errors | 0 |
| 40 | u8 | flags: bit 0 = IMU streaming, bit 1 = SD logging | 3 |
| 41 | u8 | reserved | 0 |
| 42 | u16 | CPU load in 0.1 % (1000 = fully busy) | small |
| 44 | u32 | smallest free heap ever, bytes | > 0 |
| 48 | 3 × u16 | latency data-ready edge → sensor_task running: min, mean, max (µs) | |
| 54 | 3 × u16 | sensor_task period: min, mean, max (µs) | ~1000 |
| 60 | 3 × u16 | fusion_task period: min, mean, max (µs) | ~2500 |
| 66 | 4 × u16 | stack never used by sensor, fusion, telemetry, logger task (bytes) | > 256 |

The counters (offsets 4 to 36) are totals since power-on. The timing values
(offsets 48 to 65) cover only the last second. Values too big for a u16
are sent as 65535. In the simulator the timing values only show that the
code measures something: real numbers come from the board
([measurements.md](measurements.md)).

### TEXT (type 3): now and then

ASCII text, at most 63 characters plus a final `\n`. Messages like
`imu: ICM-42688-P found (WHO_AM_I = 0x47)` and `sd: logging to
LOG00003.BIN`. Any task can send one with `app_log()`, which works like
`printf`.

The `\n` is there so that the text stays readable in a plain terminal,
which is also how the Renode tests find it.

## Bandwidth

| Frame | Bytes on the wire | Per second | Bytes/s |
|---|---|---|---|
| STATE | 7 + 40 + 2 + 1 (COBS) + 1 (0x00) = 51 | 100 | 5100 |
| STATUS | 7 + 74 + 2 + 1 + 1 = 85 | 1 | 85 |
| TEXT | up to 75 | rare | – |

115200 baud with 10 bits per byte (start + 8 data + stop) is 11 520 bytes/s,
so the link is about 45 % busy.

## Before the frames: start-up text

Right after reset, before the scheduler starts, `main()` prints three
plain text lines (banner, clock, "telemetry: binary frames from here on").
The decoder skips them. They are there so that a plain terminal shows the
board has started.

## Reading it

```sh
python3 host/telemetry.py /dev/tty.usbmodem*              # text, 2 STATE lines/s
python3 host/telemetry.py /dev/tty.usbmodem* --measure 60 # Phase 2 step 6 numbers
python3 host/telemetry_plot.py /dev/tty.usbmodem*         # live plot
python3 host/telemetry_plot.py build/uart.bin --save x.png
```

In the simulator, use `tcp://localhost:3456` instead of the serial port
(`./run.sh sim`, then `./run.sh plot`). A serial port needs pyserial
(`pip3 install pyserial`). The plot also needs matplotlib.

When the decoder ends (Ctrl-C), it prints `N frames ok, C corrupt, L lost`.
On a working link, C and L stay at 0.
