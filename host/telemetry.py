#!/usr/bin/env python3
"""telemetry.py - Read the motion node's binary telemetry.

The firmware sends frames (firmware/lib/telemetry.h, docs/telemetry.md):

    [type:1][seq:2][t_us:4][payload][crc16:2]     all little-endian

each one COBS-encoded and followed by a 0x00 byte. This file undoes that:

    bytes --split at 0x00--> COBS decode --> check CRC --> parse payload

and keeps count of what went wrong (corrupt frames, lost frames).

Use it as a program:

    python3 host/telemetry.py /dev/tty.usbmodem1203   # a real board
    python3 host/telemetry.py tcp://localhost:3456     # the simulator (./run.sh sim)
    python3 host/telemetry.py build/uart.bin           # a recorded file

    python3 host/telemetry.py /dev/tty.usbmodem1203 --measure 60
        # Phase 2 step 6: timing and CPU load over 60 seconds

or as a library (host/telemetry_plot.py, renode/demo.py and the tests do).
Only the Python standard library is needed, except pyserial for a real
serial port (pip3 install pyserial).
"""

import math
import socket
import struct
import sys
import time

TYPE_STATE = 1
TYPE_STATUS = 2
TYPE_TEXT = 3

HEADER = struct.Struct("<BHI")           # type, seq, t_us
STATE = struct.Struct("<4f3f3f")         # q0..q3, accel xyz (g), gyro xyz (dps)
STATUS = struct.Struct("<HH9IBBHI9H4H")  # see parse_status()


# ---- The two algorithms ------------------------------------------------------

def crc16_ccitt_false(data, crc=0xFFFF):
    """CRC-16/CCITT-FALSE: polynomial 0x1021, start 0xFFFF (firmware/lib/crc16.c)."""
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


def cobs_decode(data):
    """Undo COBS (firmware/lib/cobs.c). Returns None if the data is invalid."""
    out = bytearray()
    i = 0
    while i < len(data):
        code = data[i]              # 1 + number of non-zero bytes that follow
        if code == 0 or i + code > len(data):
            return None
        out += data[i + 1:i + code]
        i += code
        # Each block stood for "these bytes, then a 0x00", except a full
        # block (code 255) and the very last block.
        if code != 0xFF and i < len(data):
            out.append(0)
    return bytes(out)


# ---- Frames ------------------------------------------------------------------

def quat_to_euler(q):
    """Quaternion -> (roll, pitch, yaw) in degrees, aerospace order (Z-Y-X)."""
    q0, q1, q2, q3 = q
    roll = math.atan2(q0 * q1 + q2 * q3, 0.5 - q1 * q1 - q2 * q2)
    s = max(-1.0, min(1.0, -2.0 * (q1 * q3 - q0 * q2)))
    pitch = math.asin(s)
    yaw = math.atan2(q1 * q2 + q0 * q3, 0.5 - q2 * q2 - q3 * q3)
    return tuple(math.degrees(a) for a in (roll, pitch, yaw))


def tidy(x, digits=1):
    """Round for printing. "+ 0.0" turns -0.0 into 0.0, so -0.04 prints as
    "+0.0" and not as "-0.0" (both are real floating-point values)."""
    return round(x, digits) + 0.0


def parse_status(p):
    v = STATUS.unpack(p)
    names = ("imu_rate", "fusion_rate", "imu_missed", "dma_errors", "sensor_overruns",
             "sensor_timeouts", "queue_drops", "log_drops", "fusion_empty", "sd_blocks",
             "sd_errors", "flags", "reserved", "cpu_permille", "heap_free_min",
             "lat_min", "lat_mean", "lat_max",
             "sensor_min", "sensor_mean", "sensor_max",
             "fusion_min", "fusion_mean", "fusion_max",
             "stack_sensor", "stack_fusion", "stack_telemetry", "stack_logger")
    s = dict(zip(names, v))
    s["imu_ok"] = bool(s["flags"] & 1)
    s["sd_ok"] = bool(s["flags"] & 2)
    return s


class Frame:
    """One decoded frame. .data depends on .type:
    STATE: dict q, accel, gyro, roll, pitch, yaw; STATUS: dict (parse_status);
    TEXT: str."""

    def __init__(self, ftype, seq, t_us, data):
        self.type, self.seq, self.t_us, self.data = ftype, seq, t_us, data

    def __str__(self):
        t = "%10.3f s" % (self.t_us / 1e6)
        if self.type == TYPE_TEXT:
            return "%s  TEXT    %s" % (t, self.data)
        if self.type == TYPE_STATE:
            d = self.data
            return ("%s  STATE   roll %+7.1f  pitch %+7.1f  yaw %+7.1f deg | "
                    "acc %+.2f %+.2f %+.2f g | gyr %+6.1f %+6.1f %+6.1f dps"
                    % ((t, tidy(d["roll"]), tidy(d["pitch"]), tidy(d["yaw"]))
                       + tuple(tidy(v, 2) for v in d["accel"]) + tuple(tidy(v) for v in d["gyro"])))
        if self.type == TYPE_STATUS:
            s = self.data
            return ("%s  STATUS  imu %d/s  fusion %d/s  cpu %.1f%%  latency %d/%d/%d us  "
                    "sensor period %d/%d/%d us  fusion period %d/%d/%d us  "
                    "sd %s %d blocks  drops q%d log%d  heap %d B"
                    % (t, s["imu_rate"], s["fusion_rate"], s["cpu_permille"] / 10.0,
                       s["lat_min"], s["lat_mean"], s["lat_max"],
                       s["sensor_min"], s["sensor_mean"], s["sensor_max"],
                       s["fusion_min"], s["fusion_mean"], s["fusion_max"],
                       "ok" if s["sd_ok"] else "off", s["sd_blocks"],
                       s["queue_drops"], s["log_drops"], s["heap_free_min"]))
        return "%s  type %d (unknown)" % (t, self.type)


def parse_frame(raw):
    """raw = one decoded frame including its CRC. Returns a Frame, or None if the
    CRC is wrong or the frame is malformed."""
    if len(raw) < HEADER.size + 2:
        return None
    body, crc = raw[:-2], struct.unpack("<H", raw[-2:])[0]
    if crc16_ccitt_false(body) != crc:
        return None
    ftype, seq, t_us = HEADER.unpack(body[:HEADER.size])
    p = body[HEADER.size:]
    try:
        if ftype == TYPE_STATE:
            v = STATE.unpack(p)
            q = v[0:4]
            roll, pitch, yaw = quat_to_euler(q)
            data = {"q": q, "accel": v[4:7], "gyro": v[7:10],
                    "roll": roll, "pitch": pitch, "yaw": yaw}
        elif ftype == TYPE_STATUS:
            data = parse_status(p)
        elif ftype == TYPE_TEXT:
            data = p.decode("ascii", "replace").rstrip("\n")
        else:
            data = bytes(p)
    except struct.error:
        return None
    return Frame(ftype, seq, t_us, data)


class Decoder:
    """Feed it bytes in any pieces; it returns whole frames and keeps counts.

    good     frames that passed the CRC check
    corrupt  pieces between two 0x00 that were not a valid frame. The plain
             text the board prints at start-up, before the frames begin, is
             counted in .text_bytes instead.
    lost     frames missing according to the sequence numbers
    """

    def __init__(self):
        self.buf = bytearray()
        self.good = self.corrupt = self.lost = 0
        self.text_bytes = 0
        self.last_seq = None

    def feed(self, data):
        self.buf += data
        frames = []
        while True:
            end = self.buf.find(0)
            if end < 0:
                break
            chunk = bytes(self.buf[:end])
            del self.buf[:end + 1]
            if not chunk:
                continue
            frame = self._decode(chunk)
            if frame is not None:
                frames.append(frame)
        return frames

    def _decode(self, chunk):
        frame = self._try(chunk)
        # The plain start-up text (ending in "\r\n") comes before the first
        # 0x00, so it is glued to the front of the first frame. If that
        # chunk is not a frame, cut the text off: after the first "\n"
        # that leaves a valid frame (frames can contain "\n" too).
        if frame is None and self.good == 0:
            cut = chunk.find(b"\n")
            while frame is None and cut >= 0:
                frame = self._try(chunk[cut + 1:])
                if frame is not None:
                    self.text_bytes += cut + 1
                cut = chunk.find(b"\n", cut + 1)
        if frame is None:
            self.corrupt += 1
            return None
        if self.last_seq is not None:
            self.lost += (frame.seq - self.last_seq - 1) & 0xFFFF
        self.last_seq = frame.seq
        self.good += 1
        return frame

    @staticmethod
    def _try(chunk):
        raw = cobs_decode(chunk)
        return parse_frame(raw) if raw else None

    def stats(self):
        return "%d frames ok, %d corrupt, %d lost" % (self.good, self.corrupt, self.lost)


# ---- Where the bytes come from -----------------------------------------------

def open_source(name):
    """Returns a function read() -> bytes ('' at the end of a file).
    name: a serial port, tcp://host:port, or a file."""
    if name.startswith("tcp://"):
        host, port = name[6:].rsplit(":", 1)
        sock = None
        for _ in range(50):          # the simulator may still be starting
            try:
                sock = socket.create_connection((host, int(port)), timeout=2)
                break
            except OSError:
                time.sleep(0.2)
        if sock is None:
            sys.exit("cannot connect to %s (is ./run.sh sim running?)" % name)
        sock.settimeout(0.1)

        def read_tcp():
            try:
                data = sock.recv(4096)
            except socket.timeout:
                return None          # nothing yet
            return data              # b"" = the other side closed
        return read_tcp
    if name.startswith("/dev/") or name.upper().startswith("COM"):
        try:
            import serial  # pyserial
        except ImportError:
            sys.exit("reading a serial port needs pyserial: pip3 install pyserial")
        port = serial.Serial(name, 115200, timeout=0.1)
        return lambda: port.read(4096) or None
    f = open(name, "rb")
    return lambda: f.read(4096)


def frames_from(name):
    """Yields (decoder, frame) for everything that arrives from name."""
    read = open_source(name)
    dec = Decoder()
    while True:
        data = read()
        if data is None:     # nothing yet (serial/TCP): keep waiting
            continue
        if data == b"":      # end of file / connection closed
            return
        for f in dec.feed(data):
            yield dec, f


def measure(source, seconds):
    """Phase 2, step 6: combine `seconds` STATUS frames (one per second) into
    one result: the smallest minimum, the mean of the means, the largest
    maximum. The first STATUS frame is skipped: it includes start-up."""
    rows = []
    for dec, f in frames_from(source):
        if f.type != TYPE_STATUS:
            continue
        rows.append(f.data)
        if len(rows) == seconds + 1:
            break
        print("\r%d / %d s" % (len(rows) - 1, seconds), end="", flush=True)
    print()
    rows = rows[1:]
    if not rows:
        sys.exit("no STATUS frames received")

    def mmm(name, label, nominal):
        lo = min(r[name + "_min"] for r in rows)
        mean = sum(r[name + "_mean"] for r in rows) / len(rows)
        hi = max(r[name + "_max"] for r in rows)
        jitter = max(abs(lo - nominal), abs(hi - nominal)) if nominal else hi - lo
        print("%-26s min %5d   mean %7.1f   max %5d us   worst-case jitter %4d us"
              % (label + ":", lo, mean, hi, jitter))

    print("over %d s, %d samples, %d fusion runs:" % (len(rows), sum(r["imu_rate"] for r in rows),
                                                      sum(r["fusion_rate"] for r in rows)))
    mmm("sensor", "sensor task period", 1000)
    mmm("fusion", "fusion task period", 2500)
    mmm("lat", "latency edge -> task", 0)
    cpu = [r["cpu_permille"] / 10.0 for r in rows]
    print("%-26s mean %.1f %%   max %.1f %%" % ("CPU load:", sum(cpu) / len(cpu), max(cpu)))
    last = rows[-1]
    print("%-26s missed %d, overruns %d, queue drops %d, log drops %d, sd errors %d"
          % ("counters at the end:", last["imu_missed"], last["sensor_overruns"],
             last["queue_drops"], last["log_drops"], last["sd_errors"]))
    print("%-26s sensor %d, fusion %d, telemetry %d, logger %d bytes; heap never below %d bytes"
          % ("stack never used:", last["stack_sensor"], last["stack_fusion"],
             last["stack_telemetry"], last["stack_logger"], last["heap_free_min"]))
    return 0


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        return 1
    if "--measure" in argv:
        seconds = int(argv[argv.index("--measure") + 1])
        return measure([a for a in args if a != str(seconds)][0], seconds)
    show_state_every = 50    # 100 STATE frames/s: print 2 per second
    n_state = 0
    dec = None
    try:
        for dec, f in frames_from(args[0]):
            if f.type == TYPE_STATE:
                n_state += 1
                if n_state % show_state_every:
                    continue
            print(f, flush=True)
    except KeyboardInterrupt:
        pass
    if dec is not None:
        print("--", dec.stats())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
