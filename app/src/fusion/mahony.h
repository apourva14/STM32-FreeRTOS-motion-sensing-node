/*
 * mahony.h - Attitude estimation from a 6-axis IMU (Mahony complementary
 * filter on the quaternion).
 *
 * The idea in two lines:
 *   - Integrating the gyroscope gives a smooth orientation that slowly drifts.
 *   - The accelerometer measures gravity, which tells "down" without drift but
 *     is noisy and disturbed by motion.
 * The filter integrates the gyro and continuously steers the estimate so its
 * predicted "down" matches the measured one: a proportional term (kp) for fast
 * correction and an integral term (ki) that learns the gyro bias.
 *
 * Roll and pitch are observable from gravity. Yaw (heading) is not: without a
 * magnetometer it is pure gyro integration and will drift slowly.
 *
 * Reference: R. Mahony, T. Hamel, J.-M. Pflimlin, "Nonlinear Complementary
 * Filters on the Special Orthogonal Group", IEEE TAC 2008.
 *
 * Conventions: right-handed sensor frame, angles in the aerospace ZYX order.
 * With the board flat, gravity reads +1 g on Z and roll = pitch = 0.
 *   roll  = rotation about X, positive when +Y tilts up    (ay > 0)
 *   pitch = rotation about Y, positive when +X tilts down  (ax < 0)
 */
#ifndef MAHONY_H
#define MAHONY_H

typedef struct {
    float q0, q1, q2, q3;    /* orientation quaternion (w, x, y, z) */
    float kp, ki;            /* proportional / integral gains       */
    float bx, by, bz;        /* integral term: estimated gyro bias  */
} mahony_t;

void mahony_init(mahony_t *f, float kp, float ki);

/* Start from the orientation the accelerometer implies (yaw = 0), so the
 * estimate is right immediately instead of converging from "level". */
void mahony_init_from_accel(mahony_t *f, float ax, float ay, float az);

/* One filter step. gx/gy/gz in rad/s; ax/ay/az in any unit (normalised);
 * dt in seconds. An all-zero accelerometer reading skips the correction. */
void mahony_update(mahony_t *f, float gx, float gy, float gz,
                   float ax, float ay, float az, float dt);

/* Euler angles in degrees: roll, pitch in [-180, 180] / [-90, 90],
 * yaw in (-180, 180]. */
void mahony_get_euler_deg(const mahony_t *f, float *roll, float *pitch, float *yaw);

#endif /* MAHONY_H */
