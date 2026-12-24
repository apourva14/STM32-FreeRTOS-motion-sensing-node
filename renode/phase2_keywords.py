"""phase2_keywords.py - Python keywords for renode/phase2.robot.

Robot Framework turns each function here into a keyword: move_imu becomes
"Move IMU", telemetry_should_be_clean becomes "Telemetry Should Be Clean".
They move the simulated IMU (renode/motion.py) and check the recorded
telemetry (host/telemetry.py) and SD card image (host/log2csv.py), with
error messages that say what was expected and what was found.
"""

import os
import subprocess
import sys

from robot.libraries.BuiltIn import BuiltIn

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "host"))

import log2csv  # noqa: E402
import motion  # noqa: E402
import telemetry as tlm  # noqa: E402

_motion = motion.Motion()


def _execute(commands):
    for c in commands:
        BuiltIn().run_keyword("Execute Command", c)


# ---- Setting things up --------------------------------------------------------

def fresh_sd_card(image):
    """Make an empty 1 GiB FAT32 card image (see renode/nucleo_f446re.resc)."""
    if os.path.exists(image):
        os.remove(image)
    subprocess.run(["truncate", "-s", "1G", image], check=True)
    subprocess.run(["mkfs.vfat", "-F", "32", "-n", "MOTIONNODE", image],
                   check=True, stdout=subprocess.DEVNULL)


def reset_motion():
    """The board lies flat and still again (call at the start of a test)."""
    global _motion
    _motion = motion.Motion()


# ---- Moving the simulated board -------------------------------------------

def hold_imu(seconds):
    """Keep still and let the simulation run."""
    _execute(_motion.hold(float(seconds)))


def move_imu(seconds, roll=None, pitch=None, yaw=None):
    """Turn smoothly to the given angles (degrees) while the simulation runs."""
    f = lambda v: None if v is None else float(v)
    _execute(_motion.move(float(seconds), roll=f(roll), pitch=f(pitch), yaw=f(yaw)))


def set_raw_imu(ax, ay, az, gx, gy, gz):
    """Set the six sensor values directly (no consistency between them)."""
    for prop, v in zip(("AccelerationX", "AccelerationY", "AccelerationZ",
                        "AngularRateX", "AngularRateY", "AngularRateZ"),
                       (ax, ay, az, gx, gy, gz)):
        BuiltIn().run_keyword("Execute Command", "%s %s %s" % (motion.IMU, prop, v))


# ---- Checking the telemetry ---------------------------------------------------

def _frames(path):
    dec = tlm.Decoder()
    with open(path, "rb") as f:
        frames = dec.feed(f.read())
    return dec, frames


def telemetry_should_be_clean(path, min_frames=100):
    """Every frame decodes, the CRC is right, no sequence numbers are missing."""
    dec, frames = _frames(path)
    if dec.good < int(min_frames) or dec.corrupt or dec.lost:
        raise AssertionError("telemetry: %s (expected at least %s frames, none corrupt or lost)"
                             % (dec.stats(), min_frames))
    if b"FATAL" in open(path, "rb").read():
        raise AssertionError("the firmware reported a FATAL error")


def telemetry_should_contain_text(path, text):
    _, frames = _frames(path)
    texts = [f.data for f in frames if f.type == tlm.TYPE_TEXT]
    if not any(text in t for t in texts):
        raise AssertionError("no TEXT frame contains %r; got %r" % (text, texts))


def every_status_should_show(path, imu_rate=1000, fusion_rate=400):
    """Every STATUS frame (one per second): the expected rates (+-1) and no
    errors or drops anywhere, and each task has stack left."""
    _, frames = _frames(path)
    status = [f.data for f in frames if f.type == tlm.TYPE_STATUS]
    if not status:
        raise AssertionError("no STATUS frames")
    for i, s in enumerate(status):
        problems = []
        if abs(s["imu_rate"] - int(imu_rate)) > 1:
            problems.append("imu_rate %d" % s["imu_rate"])
        if abs(s["fusion_rate"] - int(fusion_rate)) > 1:
            problems.append("fusion_rate %d" % s["fusion_rate"])
        for k in ("imu_missed", "dma_errors", "sensor_overruns", "sensor_timeouts",
                  "queue_drops", "log_drops", "fusion_empty", "sd_errors"):
            if s[k]:
                problems.append("%s %d" % (k, s[k]))
        for k in ("stack_sensor", "stack_fusion", "stack_telemetry", "stack_logger"):
            if s[k] < 256:
                problems.append("%s only %d bytes free" % (k, s[k]))
        if not (s["imu_ok"] and s["sd_ok"]):
            problems.append("imu_ok %s sd_ok %s" % (s["imu_ok"], s["sd_ok"]))
        if problems:
            raise AssertionError("STATUS frame %d: %s" % (i + 1, ", ".join(problems)))
    return len(status)


def last_orientation_should_be(path, roll, pitch, yaw, tolerance=1.0):
    """The newest STATE frame: roll, pitch and yaw within tolerance (degrees)."""
    _, frames = _frames(path)
    states = [f.data for f in frames if f.type == tlm.TYPE_STATE]
    if not states:
        raise AssertionError("no STATE frames")
    got = states[-1]
    for name, want in (("roll", roll), ("pitch", pitch), ("yaw", yaw)):
        if abs(got[name] - float(want)) > float(tolerance):
            raise AssertionError("%s is %.2f, expected %s +- %s (roll %.2f pitch %.2f yaw %.2f)"
                                 % (name, got[name], want, tolerance,
                                    got["roll"], got["pitch"], got["yaw"]))


def last_sample_should_be(path, ax, ay, az, gx, gy, gz):
    """The newest STATE frame carries the sample that went into the filter:
    accel within 0.001 g, gyro within 0.05 dps (one count is 1/32.8 dps)."""
    _, frames = _frames(path)
    got = [f.data for f in frames if f.type == tlm.TYPE_STATE][-1]
    want_a = [float(v) for v in (ax, ay, az)]
    want_g = [float(v) for v in (gx, gy, gz)]
    ok = all(abs(a - b) <= 0.001 for a, b in zip(got["accel"], want_a)) and \
        all(abs(a - b) <= 0.05 for a, b in zip(got["gyro"], want_g))
    if not ok:
        raise AssertionError("sample is acc %s gyr %s, expected acc %s gyr %s"
                             % (["%.4f" % v for v in got["accel"]], ["%.2f" % v for v in got["gyro"]],
                                want_a, want_g))


# ---- Checking the SD card -----------------------------------------------------

def sd_log_should_have_samples(image, name, min_samples):
    """Copy the log file out of the card image and check it: the header is
    right, at least min_samples records, and no gaps in the time stamps."""
    out_dir = os.path.dirname(os.path.abspath(image))
    subprocess.run(["mcopy", "-o", "-i", image, "::" + name, out_dir], check=True)
    info, rows = log2csv.read_log(os.path.join(out_dir, name))
    if info["rate"] != 1000:
        raise AssertionError("header says %d samples/s" % info["rate"])
    if len(rows) < int(min_samples):
        raise AssertionError("%s has %d samples, expected at least %s" % (name, len(rows), min_samples))
    gaps = [(a[0], b[0]) for a, b in zip(rows, rows[1:]) if not 0.0009 < b[0] - a[0] < 0.0011]
    if gaps:
        raise AssertionError("%d gaps in the time stamps, first at %.4f -> %.4f s"
                             % (len(gaps), gaps[0][0], gaps[0][1]))
    return len(rows)
