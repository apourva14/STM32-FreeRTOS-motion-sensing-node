/*
 * period_stats.h - Minimum / maximum / mean of a repeating time interval.
 *
 * Used to measure jitter: a task that should wake every 1000 us records
 * the time of each wake-up; the differences between wake-ups should all be
 * 1000 us. How far the minimum and maximum are from 1000 is the jitter.
 *
 * Pure C: the caller passes in time stamps (microseconds), so this can be
 * unit-tested on the Mac.
 */
#ifndef PERIOD_STATS_H
#define PERIOD_STATS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t min_us;
    uint32_t max_us;
    uint64_t sum_us;
    uint32_t count;
} period_stats_t;

void period_stats_reset(period_stats_t *s);

/* Add one measured value (an interval or a latency), in microseconds. */
void period_stats_add(period_stats_t *s, uint32_t value_us);

/* Mean of the values added so far (0 if none). */
uint32_t period_stats_mean(const period_stats_t *s);

#endif /* PERIOD_STATS_H */
