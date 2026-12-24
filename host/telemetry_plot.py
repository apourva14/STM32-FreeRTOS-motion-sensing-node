#!/usr/bin/env python3
"""telemetry_plot.py - Live plot of the board's orientation (roll, pitch, yaw).

    python3 host/telemetry_plot.py /dev/tty.usbmodem1203     # a real board
    python3 host/telemetry_plot.py tcp://localhost:3456      # ./run.sh sim
    python3 host/telemetry_plot.py build/uart.bin --save plot.png   # a recording -> picture

Needs matplotlib (pip3 install matplotlib) and, for a serial port, pyserial.

Tilt the board: roll and pitch follow. Turn it flat on the table: yaw
follows, and slowly drifts, because nothing measures the heading (no
magnetometer). Below the plot: frames received, corrupt and lost, so you
can see straight away if the link is unreliable.
"""

import collections
import sys
import threading

import telemetry as tlm

WINDOW_S = 20.0      # seconds of history shown


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        return 1
    save = None
    if "--save" in argv:
        save = argv[argv.index("--save") + 1]
        args = [a for a in args if a != save]

    import matplotlib
    if save:
        matplotlib.use("Agg")       # no window, just a file
    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation

    # Live: keep the last WINDOW_S seconds (100 STATE frames per second).
    # Saving a recording: keep everything.
    n = None if save else int(WINDOW_S * 100)
    t, roll, pitch, yaw = (collections.deque(maxlen=n) for _ in range(4))
    status = {"text": "waiting for data..."}
    lock = threading.Lock()
    dec_holder = {}

    def reader():
        for dec, f in tlm.frames_from(args[0]):
            dec_holder["d"] = dec
            with lock:
                if f.type == tlm.TYPE_STATE:
                    t.append(f.t_us / 1e6)
                    roll.append(f.data["roll"])
                    pitch.append(f.data["pitch"])
                    yaw.append(f.data["yaw"])
                elif f.type == tlm.TYPE_STATUS:
                    s = f.data
                    status["text"] = ("IMU %d/s   fusion %d/s   CPU %.1f%%   SD %s"
                                      % (s["imu_rate"], s["fusion_rate"],
                                         s["cpu_permille"] / 10.0,
                                         "logging" if s["sd_ok"] else "off"))
                elif f.type == tlm.TYPE_TEXT:
                    print("board:", f.data, flush=True)

    fig, ax = plt.subplots(figsize=(10, 5))
    lines = [ax.plot([], [], label=name, lw=1.6)[0] for name in ("roll", "pitch", "yaw")]
    ax.set_ylim(-180, 180)
    ax.set_yticks(range(-180, 181, 45))
    ax.set_xlabel("board time (s)")
    ax.set_ylabel("angle (degrees)")
    ax.set_title("motion-node orientation")
    ax.grid(alpha=0.3)
    ax.legend(loc="upper left")
    fig.subplots_adjust(bottom=0.2)
    info = fig.text(0.01, 0.02, "", family="monospace", fontsize=9)

    def update(_frame=None):
        with lock:
            if t:
                for line, data in zip(lines, (roll, pitch, yaw)):
                    line.set_data(list(t), list(data))
                if save:
                    ax.set_xlim(0.0, t[-1])
                else:
                    ax.set_xlim(max(0.0, t[-1] - WINDOW_S), max(WINDOW_S, t[-1]))
            dec = dec_holder.get("d")
            info.set_text(status["text"] + ("   |   " + dec.stats() if dec else ""))
        return lines + [info]

    if save:
        reader()                    # a file: read it all, then draw once
        update()
        fig.savefig(save, dpi=120)
        print("saved", save)
        return 0

    threading.Thread(target=reader, daemon=True).start()
    _anim = FuncAnimation(fig, update, interval=100, cache_frame_data=False)
    plt.show()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
