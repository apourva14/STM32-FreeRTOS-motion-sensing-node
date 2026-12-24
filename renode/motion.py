"""motion.py - Move the simulated IMU the way a real board would move.

To make the simulated ICM-42688-P "feel" a movement, two things must agree:
  - the accelerometer shows where gravity is, which depends on the angle;
  - the gyro shows how fast the angle changes.
If they disagree (say, the accelerometer is tilted but the gyro says
nothing moved) the fusion filter sees an impossible board. So this module
works with angles over time and derives both from them.

Angles: roll (about X), pitch (about Y), yaw (about Z), in degrees, the
same as host/telemetry.py shows. A movement is split into steps of 20 ms;
each step becomes Renode Monitor commands:

    sysbus.spi1.imu AccelerationX -0.5      (in g)
    sysbus.spi1.imu AngularRateY 30         (in degrees per second)
    emulation RunFor "0.02"                 (simulate 20 ms)

Used by renode/demo.py and renode/phase2_keywords.py (the tests).
"""

import math

STEP_S = 0.02
IMU = "sysbus.spi1.imu"


class Motion:
    def __init__(self):
        self.roll = self.pitch = self.yaw = 0.0   # degrees
        self.t = 0.0                              # simulated seconds
        self._last = {}                           # last value sent per property

    # ---- what the sensor feels ----------------------------------------------

    def _sensor(self, droll, dpitch, dyaw):
        """Accelerometer (g) and gyro (dps) for the current angles and the
        given angle rates (deg/s)."""
        r, p = math.radians(self.roll), math.radians(self.pitch)
        # Gravity seen from the board (Z-Y-X angles, board Z up when flat).
        acc = (-math.sin(p), math.sin(r) * math.cos(p), math.cos(r) * math.cos(p))
        # Angle rates -> what a gyro on the board measures (body rates).
        gx = droll - dyaw * math.sin(p)
        gy = dpitch * math.cos(r) + dyaw * math.sin(r) * math.cos(p)
        gz = -dpitch * math.sin(r) + dyaw * math.cos(r) * math.cos(p)
        return acc, (gx, gy, gz)

    def _commands(self, acc, gyr, seconds):
        cmds = []
        values = {"AccelerationX": acc[0], "AccelerationY": acc[1], "AccelerationZ": acc[2],
                  "AngularRateX": gyr[0], "AngularRateY": gyr[1], "AngularRateZ": gyr[2]}
        for prop, v in values.items():
            v = round(v, 4)
            if self._last.get(prop) != v:
                cmds.append("%s %s %s" % (IMU, prop, repr(v)))
                self._last[prop] = v
        cmds.append('emulation RunFor "%s"' % repr(round(seconds, 6)))
        self.t += seconds
        return cmds

    # ---- movements -----------------------------------------------------------

    def hold(self, seconds):
        """Keep still for a while."""
        acc, gyr = self._sensor(0, 0, 0)
        return self._commands(acc, gyr, seconds)

    def move(self, seconds, roll=None, pitch=None, yaw=None):
        """Turn smoothly to the given angles (degrees) in the given time.
        Smooth = starts and ends slowly, like a hand would (a cosine curve)."""
        start = (self.roll, self.pitch, self.yaw)
        end = (start[0] if roll is None else roll,
               start[1] if pitch is None else pitch,
               start[2] if yaw is None else yaw)
        steps = max(1, int(round(seconds / STEP_S)))
        dt = seconds / steps
        cmds = []
        for i in range(steps):
            # Middle of this step, as a fraction 0..1 of the movement.
            u = (i + 0.5) / steps
            shape = (1 - math.cos(math.pi * u)) / 2            # 0 -> 1
            slope = math.pi / 2 * math.sin(math.pi * u) / seconds   # d(shape)/dt
            self.roll, self.pitch, self.yaw = (a + (b - a) * shape for a, b in zip(start, end))
            rates = [(b - a) * slope for a, b in zip(start, end)]
            acc, gyr = self._sensor(*rates)
            cmds += self._commands(acc, gyr, dt)
        self.roll, self.pitch, self.yaw = end
        return cmds
