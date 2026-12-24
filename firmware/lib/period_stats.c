/*
 * period_stats.c - See period_stats.h.
 */
#include "period_stats.h"

void period_stats_reset(period_stats_t *s)
{
    s->min_us = UINT32_MAX;
    s->max_us = 0;
    s->sum_us = 0;
    s->count = 0;
}

void period_stats_add(period_stats_t *s, uint32_t value_us)
{
    if (value_us < s->min_us) {
        s->min_us = value_us;
    }
    if (value_us > s->max_us) {
        s->max_us = value_us;
    }
    s->sum_us += value_us;
    s->count++;
}

uint32_t period_stats_mean(const period_stats_t *s)
{
    return (s->count == 0u) ? 0u : (uint32_t)(s->sum_us / s->count);
}
