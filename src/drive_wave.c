/*
 * LH/RH waveform arithmetic: see drive_wave.h. No hardware access in this file.
 */
#include "drive_wave.h"

void drive_edges(uint32_t period, uint32_t width, uint32_t base, drive_edges_t * e)
{
    uint32_t half = period / 2U;

    e->period   = period;
    e->lh_lead  = base - 1U;
    e->lh_trail = base + width - 1U;
    e->rh_lead  = e->lh_lead  + half;
    e->rh_trail = e->lh_trail + half;
}

uint32_t sweep_start_period(uint32_t clock_hz)
{
    return (clock_hz + (START_SWEEP_START_HZ / 2U)) / START_SWEEP_START_HZ;   /* nearest count */
}

uint32_t sweep_dead_counts(uint32_t end_period, uint32_t end_width)
{
    return (end_period / 2U) - end_width;
}

uint32_t sweep_width(uint32_t period, uint32_t dead)
{
    return (period / 2U) - dead;
}

uint32_t sweep_period_at(uint32_t elapsed_counts, uint32_t start_period, uint32_t end_period,
                         uint32_t total_counts)
{
    if (elapsed_counts >= total_counts)
    {
        return end_period;
    }

    /* (end - start) * elapsed stays far below 2^32: 55 * 240000 = 13.2 million. */
    return start_period + (((end_period - start_period) * elapsed_counts) / total_counts);
}
