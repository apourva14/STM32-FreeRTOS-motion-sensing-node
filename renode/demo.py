#!/usr/bin/env python3
"""demo.py - The guided Phase 2 demo: move the simulated board, watch the result.

    ./run.sh demo            (runs this inside Docker)

What it does:
  1. writes a Renode script (build/demo.resc) that starts the normal board
     (renode/nucleo_f446re.resc), records everything the firmware sends on
     USART2 into build/uart.bin, and moves the simulated IMU step by step
     (renode/motion.py);
  2. runs Renode with it (about a minute);
  3. decodes build/uart.bin with host/telemetry.py and prints what the
     board reported during each step;
  4. shows the log file the firmware wrote to the simulated SD card.

Afterwards, draw it:  python3 host/telemetry_plot.py build/uart.bin --save build/demo.png
"""

import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT, "renode"))
sys.path.insert(0, os.path.join(ROOT, "host"))

import motion  # noqa: E402
import telemetry as tlm  # noqa: E402
import log2csv  # noqa: E402

BUILD = os.path.join(ROOT, "build")
UART = os.path.join(BUILD, "uart.bin")
SDIMG = os.path.join(BUILD, "sd.img")


def story():
    """The demo: a list of (caption, Renode commands). Times add up."""
    m = motion.Motion()
    return [
        ("The board lies flat. The tasks start; the filter finds 'level' (roll = pitch = 0).",
         m.hold(2.0)),
        ("Tilt the nose UP by 30 degrees in one second, then hold it there.",
         m.move(1.0, pitch=30) + m.hold(1.5)),
        ("Put it back down flat.",
         m.move(1.0, pitch=0) + m.hold(1.0)),
        ("Roll it 45 degrees to the RIGHT (right side down), hold, and back.",
         m.move(1.0, roll=45) + m.hold(1.5) + m.move(1.0, roll=0) + m.hold(0.5)),
        ("Turn it flat on the table by 90 degrees, like turning a page: only yaw changes.",
         m.move(2.0, yaw=90) + m.hold(1.0)),
    ]


def make_script(steps):
    lines = [
        "include @%s/renode/nucleo_f446re.resc" % ROOT,
        "sysbus.usart2 CreateFileBackend @%s true" % UART,
    ]
    for caption, cmds in steps:
        lines.append('log "%s"' % caption.replace('"', "'"))
        lines += cmds
    lines.append("quit")
    path = os.path.join(BUILD, "demo.resc")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    return path


def fresh_sd_card():
    if os.path.exists(SDIMG):
        os.remove(SDIMG)
    subprocess.run(["truncate", "-s", "1G", SDIMG], check=True)
    subprocess.run(["mkfs.vfat", "-F", "32", "-n", "MOTIONNODE", SDIMG],
                   check=True, stdout=subprocess.DEVNULL)


def show(frames, start, end):
    """Print what the board reported between start and end (seconds)."""
    shown = 0.0
    for f in frames:
        t = f.t_us / 1e6
        if not (start <= t < end):
            continue
        if f.type == tlm.TYPE_TEXT:
            print("   [%5.2f s] board says: %s" % (t, f.data))
        elif f.type == tlm.TYPE_STATE and t >= shown:
            d = f.data
            print("   [%5.2f s] roll %+6.1f   pitch %+6.1f   yaw %+6.1f deg    gyro %+6.1f %+6.1f %+6.1f dps"
                  % ((t,) + tuple(tlm.tidy(v) for v in (d["roll"], d["pitch"], d["yaw"]) + tuple(d["gyro"]))))
            shown = t + 0.5
        elif f.type == tlm.TYPE_STATUS:
            s = f.data
            print("   [%5.2f s] status: IMU %d samples/s, fusion %d/s, CPU %.1f%%, SD %d blocks written"
                  % (t, s["imu_rate"], s["fusion_rate"], s["cpu_permille"] / 10, s["sd_blocks"]))


def main():
    os.makedirs(BUILD, exist_ok=True)
    steps = story()
    script = make_script(steps)
    fresh_sd_card()
    if os.path.exists(UART):
        os.remove(UART)

    total = sum(float(c.split('"')[1]) for _, cmds in steps for c in cmds if c.startswith("emulation RunFor"))
    print(">> Simulating %.0f seconds of the board's life (takes about a minute)..." % total, flush=True)
    r = subprocess.run(["renode", "--disable-gui", "--console", "-e", "include @%s" % script],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0 or not os.path.exists(UART):
        print(r.stdout[-3000:])
        sys.exit("Renode failed (output above).")

    dec = tlm.Decoder()
    with open(UART, "rb") as f:
        frames = dec.feed(f.read())

    t = 0.0
    for caption, cmds in steps:
        dur = sum(float(c.split('"')[1]) for c in cmds if c.startswith("emulation RunFor"))
        print("\n>> [%.1f-%.1f s] %s" % (t, t + dur, caption))
        show(frames, t, t + dur)
        t += dur

    print("\n>> Telemetry link: %s." % dec.stats())

    print("\n>> The SD card (a FAT32 disk image, build/sd.img) now holds:", flush=True)
    names = subprocess.run(["mdir", "-b", "-i", SDIMG, "::"], stdout=subprocess.PIPE,
                           text=True, check=True).stdout.split()
    print("   " + "  ".join(n.split("/")[-1] for n in names))
    # Copy the file out of the image and convert it (paths relative to the
    # project folder, so they read the same in Docker and on the Mac).
    os.chdir(ROOT)
    subprocess.run(["mcopy", "-o", "-i", "build/sd.img", "::LOG00000.BIN", "build/"], check=True)
    print("   ", end="", flush=True)
    log2csv.main(["log2csv", "build/LOG00000.BIN", "build/LOG00000.csv"])
    print(">> The last second is missing on purpose: the simulation stopped like a power cut,\n"
          ">> after the last once-per-second f_sync().")
    print("\n>> Draw it on your Mac:  python3 host/telemetry_plot.py build/uart.bin --save build/demo.png")


if __name__ == "__main__":
    main()
