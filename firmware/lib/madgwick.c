/*
 * madgwick.c - See madgwick.h. Equation numbers refer to the 2010 report.
 *
 * Everything is float (not double): the Cortex-M4F FPU does single
 * precision in hardware; double would be done in slow software. The "f"
 * suffix on constants (0.5f) keeps the compiler from using double.
 */
#include "madgwick.h"

#include <math.h>

void madgwick_init(madgwick_t *f, float beta)
{
    f->q[0] = 1.0f;
    f->q[1] = 0.0f;
    f->q[2] = 0.0f;
    f->q[3] = 0.0f;
    f->beta = beta;
}

void madgwick_update_imu(madgwick_t *f, float gx, float gy, float gz,
                         float ax, float ay, float az, float dt)
{
    float q0 = f->q[0], q1 = f->q[1], q2 = f->q[2], q3 = f->q[3];

    /* 1. Rate of change of the orientation from the gyroscope alone:
     *    qDot = 0.5 * q (x) (0, gx, gy, gz)    (quaternion product, eq. 11) */
    float qd0 = 0.5f * (-q1 * gx - q2 * gy - q3 * gz);
    float qd1 = 0.5f * ( q0 * gx + q2 * gz - q3 * gy);
    float qd2 = 0.5f * ( q0 * gy - q1 * gz + q3 * gx);
    float qd3 = 0.5f * ( q0 * gz + q1 * gy - q2 * gx);

    /* 2. Correction from the accelerometer (skipped if it reads nothing). */
    const float a_norm = sqrtf(ax * ax + ay * ay + az * az);
    if (a_norm > 0.0f) {
        ax /= a_norm;
        ay /= a_norm;
        az /= a_norm;

        /* f = where our current orientation says gravity should appear in
         * the sensor's frame, minus where the accelerometer actually sees
         * it (eq. 25 with the earth's gravity = (0, 0, 1)). Zero when the
         * two agree. */
        const float f1 = 2.0f * (q1 * q3 - q0 * q2) - ax;
        const float f2 = 2.0f * (q0 * q1 + q2 * q3) - ay;
        const float f3 = 2.0f * (0.5f - q1 * q1 - q2 * q2) - az;

        /* Gradient = J^T * f (eq. 20, J from eq. 26): the direction in
         * which changing q makes the disagreement grow fastest. */
        float s0 = -2.0f * q2 * f1 + 2.0f * q1 * f2;
        float s1 =  2.0f * q3 * f1 + 2.0f * q0 * f2 - 4.0f * q1 * f3;
        float s2 = -2.0f * q0 * f1 + 2.0f * q3 * f2 - 4.0f * q2 * f3;
        float s3 =  2.0f * q1 * f1 + 2.0f * q2 * f2;

        const float s_norm = sqrtf(s0 * s0 + s1 * s1 + s2 * s2 + s3 * s3);
        if (s_norm > 0.0f) {
            s0 /= s_norm;
            s1 /= s_norm;
            s2 /= s_norm;
            s3 /= s_norm;

            /* Step against the gradient, by beta (eq. 43). */
            qd0 -= f->beta * s0;
            qd1 -= f->beta * s1;
            qd2 -= f->beta * s2;
            qd3 -= f->beta * s3;
        }
    }

    /* 3. Integrate: q = q + qDot * dt, then make it unit length again
     *    (small numeric errors would otherwise make it grow or shrink). */
    q0 += qd0 * dt;
    q1 += qd1 * dt;
    q2 += qd2 * dt;
    q3 += qd3 * dt;
    const float q_norm = sqrtf(q0 * q0 + q1 * q1 + q2 * q2 + q3 * q3);
    f->q[0] = q0 / q_norm;
    f->q[1] = q1 / q_norm;
    f->q[2] = q2 / q_norm;
    f->q[3] = q3 / q_norm;
}
