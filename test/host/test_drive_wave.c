/*
 * PC-side test of the LH/RH waveform arithmetic (src/drive_wave.c): the pulse
 * edges for every period of a swept start, and the sweep itself stepped exactly
 * the way the period-end interrupt in main.c steps it. Run with
 * tools/host_test.sh.
 *
 * This proves the arithmetic only. Whether the timer takes period and edges over
 * at the same period end, and how late the interrupt really is, needs the logic
 * analyser (T9).
 */
#include <stdbool.h>
#include <stdio.h>

#include "drive_wave.h"

#define CLOCK_HZ    (120000000U)
#define END_PERIOD  (240U)
#define BASE        (4U)
#define TOTAL       (START_SWEEP_MS * (CLOCK_HZ / 1000U))

static int g_checks;
static int g_failed;

static void check(const char * id, const char * what, bool ok, long got, long want)
{
    g_checks++;
    if (!ok) { g_failed++; }
    printf("| %s | %s | %ld | %ld | %s |\n", id, what, got, want, ok ? "pass" : "**FAIL**");
}
#define EQ(id, what, got, want)  check(id, what, (long) (got) == (long) (want), (long) (got), (long) (want))
#define LE(id, what, got, lim)   check(id, what, (long) (got) <= (long) (lim), (long) (got), (long) (lim))

/* The pin moves one count after the compare match: pulse = [reg + 1, reg + 1). */
typedef struct { long lh_on, lh_off, rh_on, rh_off, gap_lh_rh, gap_rh_lh; } wave_t;

/* Waveform that edge set `e` produces when the timer runs with `period`. */
static bool wave(const drive_edges_t * e, uint32_t period, wave_t * w)
{
    w->lh_on  = (long) e->lh_lead + 1;  w->lh_off = (long) e->lh_trail + 1;
    w->rh_on  = (long) e->rh_lead + 1;  w->rh_off = (long) e->rh_trail + 1;
    w->gap_lh_rh = w->rh_on - w->lh_off;                    /* LH falls -> RH rises        */
    w->gap_rh_lh = ((long) period - w->rh_off) + w->lh_on;  /* RH falls -> LH rises (next) */

    /* every compare value must be reachable inside the period, in order */
    return (w->lh_on > 0) && (w->lh_on < w->lh_off) && (w->lh_off < w->rh_on) &&
           (w->rh_on < w->rh_off) && (w->rh_off <= (long) period - 1);
}

int main(void)
{
    drive_edges_t e;
    wave_t        w;
    uint32_t      start = sweep_start_period(CLOCK_HZ);
    uint32_t      dead  = sweep_dead_counts(END_PERIOD, 96U);     /* 40 % at 500 kHz */

    printf("Swept start: %lu -> %lu counts in %lu ms, interrupt every %lu periods\n\n",
           (unsigned long) start, (unsigned long) END_PERIOD, (unsigned long) START_SWEEP_MS,
           (unsigned long) START_SWEEP_IRQ_PERIODS);
    printf("| ID | Check | Got | Expected | Result |\n|---|---|---:|---:|---|\n");

    /* expected values for the two bench-tested start frequencies */
    const int  f650    = (START_SWEEP_START_HZ == 650000U);
    const long x_start = f650 ? 185 : 200;     /* 648.6 kHz : 600 kHz          */
    const long x_width = f650 ? 68 : 76;       /* half period - 24             */
    const long x_delay = f650 ? 92 : 100;      /* half period, rounded down    */
    const long x_gap2  = f650 ? 25 : 24;       /* odd period: one count more   */

    EQ("T9", "start period (counts; 200 = 600 kHz, 185 = 648.6 kHz)", start, x_start);
    EQ("T9", "dead time kept during the sweep (counts)", dead, 24);
    EQ("T9", "dead time with the 35 % fallback duty (counts)", sweep_dead_counts(END_PERIOD, 84U), 36);

    /* the two ends of the sweep */
    drive_edges(start, sweep_width(start, dead), BASE, &e);
    (void) wave(&e, start, &w);
    EQ("T9", "at the start: pulse width (counts)", w.lh_off - w.lh_on, x_width);
    EQ("T9", "at the start: RH width equals LH width", w.rh_off - w.rh_on, w.lh_off - w.lh_on);
    EQ("T9", "at the start: LH-to-RH delay (counts)", w.rh_on - w.lh_on, x_delay);
    EQ("T9", "at the start: gap LH end -> RH start", w.gap_lh_rh, 24);
    EQ("T9", "at the start: gap RH end -> LH start (odd period: one more)", w.gap_rh_lh, x_gap2);
    drive_edges(END_PERIOD, sweep_width(END_PERIOD, dead), BASE, &e);
    (void) wave(&e, END_PERIOD, &w);
    EQ("T9", "at 240 counts: pulse width (counts) = 40.0 %", w.lh_off - w.lh_on, 96);
    EQ("T9", "at 240 counts: LH-to-RH delay (counts)", w.rh_on - w.lh_on, 120);
    EQ("T9", "at 240 counts: gap LH end -> RH start", w.gap_lh_rh, 24);
    EQ("T9", "at 240 counts: gap RH end -> LH start", w.gap_rh_lh, 24);

    /* every period of the sweep, and the two "split update" cases around it */
    {
        long bad = 0, min_gap = 1000, max_gap = 0, min_split_gap = 1000, bad_split = 0;
        for (uint32_t p = start; p <= END_PERIOD; p++)
        {
            drive_edges(p, sweep_width(p, dead), BASE, &e);
            if (!wave(&e, p, &w) || ((w.rh_off - w.rh_on) != (w.lh_off - w.lh_on)) ||
                ((w.rh_on - w.lh_on) != (long) (p / 2U)))
            {
                bad++;
            }
            if (w.gap_lh_rh < min_gap) { min_gap = w.gap_lh_rh; }
            if (w.gap_rh_lh < min_gap) { min_gap = w.gap_rh_lh; }
            if (w.gap_lh_rh > max_gap) { max_gap = w.gap_lh_rh; }
            if (w.gap_rh_lh > max_gap) { max_gap = w.gap_rh_lh; }

            if (p < END_PERIOD)
            {
                drive_edges_t n;
                wave_t        s;
                drive_edges(p + 1U, sweep_width(p + 1U, dead), BASE, &n);
                /* old edges still in use while the period is already one longer */
                if (!wave(&e, p + 1U, &s)) { bad_split++; }
                if (s.gap_lh_rh < min_split_gap) { min_split_gap = s.gap_lh_rh; }
                if (s.gap_rh_lh < min_split_gap) { min_split_gap = s.gap_rh_lh; }
                /* new edges already in use while the period is still the old one */
                if (!wave(&n, p, &s)) { bad_split++; }
                if (s.gap_lh_rh < min_split_gap) { min_split_gap = s.gap_lh_rh; }
                if (s.gap_rh_lh < min_split_gap) { min_split_gap = s.gap_rh_lh; }
            }
        }
        EQ("T9", "all periods of the sweep with invalid edges, unequal widths or wrong offset", bad, 0);
        EQ("T9", "smallest gap between the pulses over the sweep (counts)", min_gap, 24);
        EQ("T9", "largest gap between the pulses over the sweep (counts)", max_gap, 25);
        EQ("T9", "split updates (period and edges one step apart) with invalid edges", bad_split, 0);
        EQ("T9", "smallest gap in a split update (counts)", min_split_gap, 23);
    }

    /* the sweep, stepped like drive_sweep_cb() in main.c */
    {
        uint32_t period = start, elapsed = 0U, irqs = 0U, steps = 0U, big_steps = 0U;
        long     max_dev = 0;
        while ((period < END_PERIOD) && (irqs < 100000U))
        {
            irqs++;
            elapsed += START_SWEEP_IRQ_PERIODS * period;
            uint32_t target = sweep_period_at(elapsed, start, END_PERIOD, TOTAL);
            if (target > period)
            {
                if ((target - period) > 1U) { big_steps++; }
                period++;                     /* one count per interrupt */
                steps++;
            }
            long ideal = (long) start + (long) (((unsigned long long) (END_PERIOD - start) * elapsed) / TOTAL);
            if (ideal > (long) END_PERIOD) { ideal = END_PERIOD; }
            long dev = ideal - (long) period; if (dev < 0) { dev = -dev; }
            if (dev > max_dev) { max_dev = dev; }
        }
        EQ("T9", "sweep ends at (counts)", period, END_PERIOD);
        EQ("T9", "steps of one count", steps, END_PERIOD - start);
        EQ("T9", "interrupts where the sweep was more than one count behind", big_steps, 0);
        LE("T9", "largest distance from the straight line (counts)", max_dev, 1);
        check("T9", "sweep time (microseconds; wanted 2000 to 2020)",
              ((elapsed / 120U) >= 2000U) && ((elapsed / 120U) <= 2020U), (long) (elapsed / 120U), 2000);
        printf("| T9 | (information) interrupts used for the sweep | %lu | | |\n", (unsigned long) irqs);
    }

    /* normal operation uses the same edge function */
    drive_edges(END_PERIOD, 108U, BASE, &e);                 /* 45 %, the hard ceiling */
    EQ("D3", "45 % at 500 kHz: edges valid", wave(&e, END_PERIOD, &w), 1);
    EQ("D3", "45 % at 500 kHz: smallest gap (counts)", (w.gap_lh_rh < w.gap_rh_lh) ? w.gap_lh_rh : w.gap_rh_lh, 12);

    printf("\n%d waveform checks, %d failed.\n", g_checks, g_failed);

    return g_failed ? 1 : 0;
}
