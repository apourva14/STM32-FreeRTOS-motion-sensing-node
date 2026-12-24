#!/usr/bin/env python3
"""log2csv.py - Turn a LOGnnnnn.BIN file from the SD card into a CSV file.

    python3 host/log2csv.py /Volumes/MOTIONNODE/LOG00000.BIN            # -> LOG00000.csv
    python3 host/log2csv.py LOG00000.BIN out.csv

The file format (firmware/app/logger_task.c), all little-endian:

    block 0 (512 bytes): "MNLG", version u16, record size u16,
                         accel counts per g u16, gyro counts per 10 dps u16,
                         samples per second u16, then zeros
    then records of 16 bytes: t_us u32, ax ay az gx gy gz (i16, raw counts)

The CSV has the time in seconds, acceleration in g and rotation in deg/s,
ready for a spreadsheet, Python or MATLAB. It also prints a summary: how
many samples, and whether any are missing (gaps in the time stamps).
"""

import os
import struct
import sys

HEADER = struct.Struct("<4sHHHHH")
RECORD = struct.Struct("<I6h")


def read_log(path):
    """Returns (info dict, list of (t_s, ax, ay, az, gx, gy, gz))."""
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 512:
        raise ValueError("file is shorter than the 512-byte header")
    magic, version, rec_size, acc_lsb, gyr_lsb10, rate = HEADER.unpack_from(data, 0)
    if magic != b"MNLG" or rec_size != RECORD.size:
        raise ValueError("not a motion-node log (magic %r, record size %d)" % (magic, rec_size))
    info = {"version": version, "rate": rate, "acc_lsb": acc_lsb, "gyr_lsb": gyr_lsb10 / 10.0}

    rows = []
    t_prev = None
    t_wraps = 0
    for off in range(512, len(data) - RECORD.size + 1, RECORD.size):
        t_us, ax, ay, az, gx, gy, gz = RECORD.unpack_from(data, off)
        # The microsecond counter is 32 bits: it wraps every 71.6 minutes.
        if t_prev is not None and t_us < t_prev:
            t_wraps += 1
        t_prev = t_us
        t = (t_us + t_wraps * 2 ** 32) / 1e6
        rows.append((t, ax / acc_lsb, ay / acc_lsb, az / acc_lsb,
                     gx / info["gyr_lsb"], gy / info["gyr_lsb"], gz / info["gyr_lsb"]))
    return info, rows


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 1
    src = argv[1]
    dst = argv[2] if len(argv) > 2 else os.path.splitext(os.path.basename(src))[0] + ".csv"
    info, rows = read_log(src)

    with open(dst, "w") as out:
        out.write("t_s,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps\n")
        for r in rows:
            out.write("%.6f,%.5f,%.5f,%.5f,%.3f,%.3f,%.3f\n" % r)

    expected = 1.0 / info["rate"]
    gaps = sum(1 for a, b in zip(rows, rows[1:]) if b[0] - a[0] > 1.5 * expected)
    duration = rows[-1][0] - rows[0][0] if len(rows) > 1 else 0.0
    print("%s: %d samples, %.2f s, %d gaps -> %s" % (src, len(rows), duration, gaps, dst))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
