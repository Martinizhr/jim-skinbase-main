/*
 * LH/RH waveform arithmetic: where the four pulse edges go for a given timer
 * period, and how the period moves during a swept-frequency start.
 *
 * Pure arithmetic, no hardware access, so tools/host_test.sh can check every
 * step of a sweep on the PC. main.c writes the results to GPT6.
 *
 * Swept start (bench notes 3 and 4, Q14): a drive start with the HV bus present
 * overshoots 1.6 to 2 times at 500 kHz. Starting at 600 to 650 kHz, where the
 * tank gives little output, and sweeping down to 500 kHz within a few
 * milliseconds avoids that on the bench. Monopolar only.
 *
 * Bench note 5: the gap between the two pulses MUST stay constant during the
 * sweep (measured: a fixed 40 % leaves about 11 ns switching margin at 650 kHz,
 * a constant gap 59 to 68 ns). Do not change sweep_width() to a percentage.
 */
#ifndef DRIVE_WAVE_H
#define DRIVE_WAVE_H

#include <stdint.h>

/* Build switch of the swept start. DEFAULT ON since 22 December 2026 (owner's
 * decision, bench note 11): on the joined unit a start with the sweep reached
 * 1.03 x the settled output on a charged bus, without it 1.50 x. For the normal
 * start (500 kHz from the first pulse), for comparison only, build with
 * -DSTART_SWEEP_ENABLE=0 (see platformio.ini). */
#ifndef START_SWEEP_ENABLE
 #define START_SWEEP_ENABLE      (1)
#endif

/* Start frequency; the nearest whole timer count is used. Default 600 kHz =
 * 200 counts (bench note 5). 650 kHz (185 counts = 648.6 kHz) is the other
 * bench-tested value: -DSTART_SWEEP_START_HZ=650000U. */
#ifndef START_SWEEP_START_HZ
 #define START_SWEEP_START_HZ    (600000U)
#endif
#define START_SWEEP_MS           (2U)       /* time from the start to the end frequency */

/* The timer raises its period-end interrupt on every Nth period only (the CPU
 * cannot serve every period). One sweep step is at most one count per interrupt. */
#define START_SWEEP_IRQ_PERIODS  (8U)

/* Compare-register values for one period. They are already "edge - 1": the pin
 * moves one count after the compare match. */
typedef struct
{
    uint32_t period;      /* timer counts per period            */
    uint32_t lh_lead;     /* LH rises   (GTCCRE)                */
    uint32_t lh_trail;    /* LH falls   (GTCCRF)                */
    uint32_t rh_lead;     /* RH rises   (GTCCRC)                */
    uint32_t rh_trail;    /* RH falls   (GTCCRD)                */
} drive_edges_t;

/* Edges for two pulses of `width` counts, RH half a period after LH, the first
 * LH edge `base` counts after the period start. On an odd period "half" is
 * rounded down, so one gap between the pulses is one count longer than the other. */
void drive_edges(uint32_t period, uint32_t width, uint32_t base, drive_edges_t * e);

/* Start period of the sweep in counts, for the given timer clock. */
uint32_t sweep_start_period(uint32_t clock_hz);

/* Dead time kept constant during the sweep: the gap between the end of one
 * pulse and the start of the other at the end frequency and the normal duty. */
uint32_t sweep_dead_counts(uint32_t end_period, uint32_t end_width);

/* Pulse width during the sweep for a period: half the period minus the dead time. */
uint32_t sweep_width(uint32_t period, uint32_t dead);

/* Period the sweep should have reached `elapsed_counts` timer counts after the
 * start: linear in period from start_period to end_period over total_counts. */
uint32_t sweep_period_at(uint32_t elapsed_counts, uint32_t start_period, uint32_t end_period,
                         uint32_t total_counts);

#endif /* DRIVE_WAVE_H */
