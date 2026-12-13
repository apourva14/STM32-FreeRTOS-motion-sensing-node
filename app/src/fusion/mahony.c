/*
 * mahony.c - See mahony.h. Portable C, unit-tested on the host.
 */
#include "mahony.h"

#include <math.h>

#define RAD2DEG 57.29577951f

static void normalise_quat(mahony_t *f)
{
    const float n = sqrtf(f->q0 * f->q0 + f->q1 * f->q1 + f->q2 * f->q2 + f->q3 * f->q3);
    if (n > 0.0f) {
        const float inv = 1.0f / n;
        f->q0 *= inv;
        f->q1 *= inv;
        f->q2 *= inv;
        f->q3 *= inv;
    }
}

void mahony_init(mahony_t *f, float kp, float ki)
{
    f->q0 = 1.0f;
    f->q1 = f->q2 = f->q3 = 0.0f;
    f->kp = kp;
    f->ki = ki;
    f->bx = f->by = f->bz = 0.0f;
}

void mahony_init_from_accel(mahony_t *f, float ax, float ay, float az)
{
    const float roll = atan2f(ay, az);
    const float pitch = atan2f(-ax, sqrtf(ay * ay + az * az));
    const float cr = cosf(roll * 0.5f), sr = sinf(roll * 0.5f);
    const float cp = cosf(pitch * 0.5f), sp = sinf(pitch * 0.5f);
    /* ZYX Euler -> quaternion with yaw = 0 */
    f->q0 = cr * cp;
    f->q1 = sr * cp;
    f->q2 = cr * sp;
    f->q3 = -sr * sp;
    normalise_quat(f);
}

void mahony_update(mahony_t *f, float gx, float gy, float gz,
                   float ax, float ay, float az, float dt)
{
    const float an = sqrtf(ax * ax + ay * ay + az * az);
    if (an > 0.0f) {
        ax /= an;
        ay /= an;
        az /= an;

        /* Gravity direction predicted by the current estimate: the third row
         * of the rotation matrix (body frame). */
        const float vx = 2.0f * (f->q1 * f->q3 - f->q0 * f->q2);
        const float vy = 2.0f * (f->q0 * f->q1 + f->q2 * f->q3);
        const float vz = f->q0 * f->q0 - f->q1 * f->q1 - f->q2 * f->q2 + f->q3 * f->q3;

        /* Error = measured x predicted (axis and size of the misalignment). */
        const float ex = ay * vz - az * vy;
        const float ey = az * vx - ax * vz;
        const float ez = ax * vy - ay * vx;

        if (f->ki > 0.0f) {
            f->bx += f->ki * ex * dt;
            f->by += f->ki * ey * dt;
            f->bz += f->ki * ez * dt;
            gx += f->bx;
            gy += f->by;
            gz += f->bz;
        }
        gx += f->kp * ex;
        gy += f->kp * ey;
        gz += f->kp * ez;
    }

    /* Integrate q' = 0.5 * q (x) (0, w). */
    gx *= 0.5f * dt;
    gy *= 0.5f * dt;
    gz *= 0.5f * dt;
    const float qa = f->q0, qb = f->q1, qc = f->q2, qd = f->q3;
    f->q0 += -qb * gx - qc * gy - qd * gz;
    f->q1 += qa * gx + qc * gz - qd * gy;
    f->q2 += qa * gy - qb * gz + qd * gx;
    f->q3 += qa * gz + qb * gy - qc * gx;
    normalise_quat(f);
}

void mahony_get_euler_deg(const mahony_t *f, float *roll, float *pitch, float *yaw)
{
    const float q0 = f->q0, q1 = f->q1, q2 = f->q2, q3 = f->q3;
    float s = -2.0f * (q1 * q3 - q0 * q2);
    if (s > 1.0f) s = 1.0f;          /* guard asinf against rounding */
    if (s < -1.0f) s = -1.0f;
    *roll = atan2f(q0 * q1 + q2 * q3, 0.5f - q1 * q1 - q2 * q2) * RAD2DEG;
    *pitch = asinf(s) * RAD2DEG;
    *yaw = atan2f(q1 * q2 + q0 * q3, 0.5f - q2 * q2 - q3 * q3) * RAD2DEG;
}
