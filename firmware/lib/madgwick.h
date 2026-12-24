/*
 * madgwick.h - Madgwick orientation filter, 6-axis (gyro + accelerometer).
 *
 * Paper: S. Madgwick, "An efficient orientation filter for inertial and
 * inertial/magnetic sensor arrays", 2010. This is the IMU-only version
 * (section 3, without the magnetometer).
 *
 * The idea in plain words:
 *   - The gyroscope says how fast we are turning. Adding up (integrating)
 *     those turns gives the orientation. It reacts instantly and smoothly,
 *     but tiny errors add up: the result slowly drifts away.
 *   - The accelerometer, when the board is not accelerating, measures
 *     gravity: it says which way is down. That never drifts, but it is noisy
 *     and gets confused whenever the board is shaken or accelerating.
 *   - So: follow the gyro, and at every step nudge the result a little
 *     toward what gravity says. "beta" sets how strong the nudge is.
 *     Bigger beta: corrects drift faster, but lets more accelerometer noise
 *     through. Typical: 0.03 - 0.1.
 *
 * Note: with only gyro + accelerometer, roll and pitch are corrected by
 * gravity, but yaw (heading, rotation around the vertical) is NOT: gravity
 * looks the same whichever way you face. Yaw comes from the gyro alone and
 * drifts slowly. Correcting yaw needs a magnetometer or, on PPBv2, the
 * dual-antenna GNSS heading.
 *
 * Orientation is stored as a quaternion q = (q0, q1, q2, q3) with
 * q0^2 + q1^2 + q2^2 + q3^2 = 1. Four numbers instead of three angles,
 * because angles break down when pitch reaches +-90 degrees ("gimbal lock");
 * quaternions never do. The host tool converts them to roll/pitch/yaw for
 * display.
 */
#ifndef MADGWICK_H
#define MADGWICK_H

typedef struct {
    float q[4];    /* orientation, starts as (1, 0, 0, 0) = "no rotation" */
    float beta;    /* correction gain */
} madgwick_t;

void madgwick_init(madgwick_t *f, float beta);

/* One filter step.
 *   gx, gy, gz  gyroscope in RADIANS per second (not degrees!)
 *   ax, ay, az  accelerometer, any unit (it is normalised; g is fine)
 *   dt          time since the previous step, seconds
 * If the accelerometer reads all zeros (free fall, or no data), only the
 * gyro is used for this step. */
void madgwick_update_imu(madgwick_t *f, float gx, float gy, float gz,
                         float ax, float ay, float az, float dt);

#endif /* MADGWICK_H */
