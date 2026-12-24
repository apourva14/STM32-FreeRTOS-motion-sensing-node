# Where this project fits: the PPBv2 robot

![Where the motion-sensing node fits in PPBv2](media/ppbv2-fit.png)

## PPBv2 in one paragraph

[PPBv2](https://github.com/YiyuanLinXX/PPBv2) (PhytoPatholoBot version 2,
CAIR Lab) is a field robot that drives along crop rows and photographs plants
to measure disease. It has a Farm-ng Amiga base, a dual-antenna RTK GNSS
receiver for its position and heading, a Raspberry Pi 5 that runs the
navigation, and a Jetson AGX Orin that runs the cameras. The two top boxes in
the chart above redraw PPBv2's own module diagram (same names, same colours).

## The problem this project helps with

RTK GNSS gives the robot its position to within a few centimetres, but only
when it can see the satellites. Under tree or vine canopy the signal drops
out, and the robot has to stop.

PPBv2's answer is **visual-inertial odometry (VIO)**: work out how the robot
moved from two sources together.

- **A camera.** How the picture shifts from one frame to the next.
- **An IMU.** The accelerometer and gyroscope this project reads.

The camera is good at slow motion but gets confused by blur and blank views.
The IMU reacts instantly to every bump and turn but drifts over time. Together
they are much better than either one alone. PPBv2's own tests (in
`PPBv2_VIO/README.md`) show this: adding the IMU to stereo vision cut the
position error from 2.9 m to about 1.8 m.

The VIO software is already written (`PPBv2_VIO`, using OpenVINS). The
hardware it needs, **a navigation camera and an IMU**, is listed as "not
started". **This motion-sensing node is meant to be that IMU.**

## How the data would flow

```
ICM-42688-P ──SPI + DMA──► STM32F446 ──USB serial──► Jetson AGX Orin
 (1000 samples/s)          (this firmware)            IMU driver → /vio/imu
                               │                       OpenVINS   → /vio/odom
                               └─trigger─► nav camera  fusion     → pose for the Pi 5
```

1. The IMU measures; the STM32 reads every sample (Phase 1 does this
   already).
2. The STM32 sends the samples to the Jetson over USB in a compact binary
   format (Phase 2).
3. A small ROS 2 program on the Jetson (the "IMU driver", still to be
   written) turns them into ROS messages on the topic `/vio/imu`, which is
   where OpenVINS expects them.
4. OpenVINS combines them with the camera images and publishes how the robot
   moved (`/vio/odom`). That is later fused with wheel odometry and RTK, so
   the robot knows where it is even when RTK drops out.

**Proposed, not decided:** the STM32 could also send the trigger pulse that
makes the navigation camera take each picture. Then the camera and the IMU
are timed by the same clock, which is what "hardware-synchronized
timestamps" means in PPBv2's requirements.

## What PPBv2 asks of the IMU, and where this project is

PPBv2_VIO lists the requirements for `/vio/imu`:

| Requirement | Status here | What closes the gap |
|---|---|---|
| raw gyro + accel, every sample | ✓ Phase 1: 1000 samples/s, none missed (simulation) | measure on the real board ([measurements.md](measurements.md)) |
| range at least ±16 g | ±8 g today | the ICM-42688-P supports ±16 g: change `ACCEL_FS_8G` and `ACCEL_LSB_PER_G` (to 2048) in [icm42688.c](../firmware/drivers/icm42688.c) |
| units rad/s and m/s² | firmware converts to °/s and g | convert in the ROS 2 driver: °/s × π/180, g × 9.81 |
| hardware-synchronized timestamps | not yet | timestamp each sample on the STM32, and trigger (or timestamp) the camera with the same clock |
| ROS 2 Humble driver publishing `/vio/imu` | not yet | host-side program on the Jetson, after Phase 2's telemetry format |
| calibration | not yet | on the robot: Allan variance (IMU noise) and Kalibr (camera to IMU), using PPBv2's `kalibr_to_openvins.py` |

The later phases matter on a field robot too:

- **Phase 2:** the SD-card log is a backup record if the USB link drops.
- **Phase 3:** the A/B bootloader lets you update the firmware on the robot
  through the same USB cable, with no programmer. If the new version is
  broken, it rolls back automatically.
- **Phase 4:** the tests catch mistakes before a field day.

## Credits

The robot photo, module names and colours are from the
[PPBv2 README](https://github.com/YiyuanLinXX/PPBv2), MIT License, © 2025
Yiyuan Lin ([licence text](media/ppbv2/LICENSE-PPBv2.txt)). The IMU
requirements and VIO results are from `PPBv2_VIO/README.md` in that
repository. The chart's source is [media/ppbv2-fit.html](media/ppbv2-fit.html);
re-render instructions are at the top of that file.
