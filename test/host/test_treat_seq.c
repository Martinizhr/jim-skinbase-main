/*
 * PC-side test of the treatment sequencer (src/treat_seq.c). Steps the logic in
 * 1 ms ticks through the cases of section 6 of the Rev A requirements (revision 2,
 * with the bench replies) and prints one result row per check. Run with tools/host_test.sh.
 *
 * This proves the logic and the tick counts only. It does not touch pins or
 * timers; those need the logic analyser.
 */
#include <stdio.h>
#include <string.h>

#include "treat_seq.h"

static seq_t             g_seq;
static seq_in_t          g_in;
static const seq_out_t * g_out;
static seq_out_t         g_prev;
static uint32_t          g_t;          /* ms since the last sim_reset()         */
static int               g_failed;
static int               g_checks;

/* Rules that must hold on every tick, whatever the inputs do. */
static void invariants(void)
{
    const seq_out_t * o = g_out;
    const char      * bad = NULL;

    if (o->hvdc_on && !(o->drive_on && o->sd_run))            { bad = "HVDC on without drive and SD run"; }
    else if (o->drive_on && !o->sd_run)                       { bad = "drive on with SD shutdown"; }
    else if ((o->hv_applied_mv > 0U) && !o->hvdc_on)          { bad = "HV command without HVDC"; }
    else if (o->hv_applied_mv > o->hv_ceiling_mv)             { bad = "HV command above the ceiling"; }
    else if (o->lhrh_duty_pm > LHRH_MAX_DUTY_PM)              { bad = "duty above 45 %"; }
    else if (o->mode_mono && (o->lhrh_duty_pm != MONO_LHRH_DUTY_PM)) { bad = "monopolar duty not fixed"; }
    else if ((o->mode_mono != g_prev.mode_mono) && (g_prev.sd_run || o->sd_run)) { bad = "relay moved while SD = run"; }
    else if ((o->hv_applied_mv > g_prev.hv_applied_mv) &&
             ((o->hv_applied_mv - g_prev.hv_applied_mv) > (HV_PSU_FULL_MV / HV_SLEW_FULL_SCALE_MS)))
                                                              { bad = "HV command rose faster than the slew limit"; }
    else if ((o->hv_applied_mv < g_prev.hv_applied_mv) && o->hvdc_on &&
             ((g_prev.hv_applied_mv - o->hv_applied_mv) > (HV_PSU_FULL_MV / HV_SLEW_FULL_SCALE_MS)))
                                                              { bad = "HV command fell faster than the slew limit while running"; }
    else                                                      { /* fine */ }

    if (bad)
    {
        printf("| INVARIANT | t=%lu ms: %s | **FAIL** |\n", (unsigned long) g_t, bad);
        g_failed++;
    }
}

static void step(uint32_t n)
{
    while (n--)
    {
        g_prev = *g_out;
        g_out  = seq_tick(&g_seq, &g_in);
        g_t++;
        invariants();
    }
}

/* Step until cond(out) is true; returns the number of ticks, or limit+1. */
typedef bool (* cond_t)(const seq_out_t *);
static uint32_t step_until(cond_t cond, uint32_t limit)
{
    for (uint32_t n = 1U; n <= limit; n++)
    {
        step(1U);
        if (cond(g_out)) { return n; }
    }
    return limit + 1U;
}

static bool c_sd_run(const seq_out_t * o)     { return o->sd_run; }
static bool c_sd_off(const seq_out_t * o)     { return !o->sd_run; }
static bool c_drive(const seq_out_t * o)      { return o->drive_on; }
static bool c_hvdc(const seq_out_t * o)       { return o->hvdc_on; }
static bool c_hv_moving(const seq_out_t * o)  { return o->hv_applied_mv > 0U; }
static bool c_at_target(const seq_out_t * o)  { return o->hv_applied_mv == o->hv_target_mv; }
static bool c_run(const seq_out_t * o)        { return SEQ_RUN == o->state; }
static bool c_off(const seq_out_t * o)        { return SEQ_OFF == o->state; }

static void check(const char * id, const char * what, bool ok, long got, long want)
{
    g_checks++;
    if (!ok) { g_failed++; }
    printf("| %s | %s | %ld | %ld | %s |\n", id, what, got, want, ok ? "pass" : "**FAIL**");
}
#define EQ(id, what, got, want)  check(id, what, (long) (got) == (long) (want), (long) (got), (long) (want))

/* Power-up with the given inputs; time restarts at 0. */
static void sim_reset(bool mode_mono)
{
    seq_init(&g_seq, mode_mono);
    g_out  = &g_seq.out;
    g_prev = g_seq.out;
    g_t    = 0U;
}

static void inputs(bool pien, bool fs, bool pwm_valid, uint32_t pm, bool mono, bool fault)
{
    g_in.pien = pien; g_in.fs_pressed = fs; g_in.pipwm_valid = pwm_valid;
    g_in.pipwm_permille = pm; g_in.mode_mono = mono; g_in.fault = fault;
}

/* Boot, wait out the boot lockout with the footswitch released: idle, armed. */
static void to_idle(bool mono, uint32_t pm)
{
    sim_reset(mono);
    inputs(true, false, true, pm, mono, false);
    step(T_RESTART_LOCKOUT_MS + 10U);
}

/* From idle to RUN with the HV command settled at its target. */
static void to_running(bool mono, uint32_t pm)
{
    to_idle(mono, pm);
    g_in.fs_pressed = true;
    (void) step_until(c_run, 1000U);
    (void) step_until(c_at_target, 2000U);
}

int main(void)
{
    uint32_t n;
    uint32_t ceil_mono = MONOPOLAR_HV_ACTIVE_MAX_MV;

    printf("Monopolar ceiling in this build: %lu mV (%s)\n\n", (unsigned long) ceil_mono,
           HV_MONO_FULL_CEILING ? "full, -DHV_MONO_FULL_CEILING=1" : "bring-up default");
    printf("| ID | Check | Got | Expected | Result |\n|---|---|---:|---:|---|\n");

    /* ---- T1 (logic part): duty ---------------------------------------- */
    EQ("T1/D1", "monopolar duty constant (per-mille)",   MONO_LHRH_DUTY_PM,             400);
    EQ("T1/D1", "monopolar duty at 0 mV (per-mille)",    seq_lhrh_duty_pm(0U, true),    400);
    EQ("T1/D1", "monopolar duty at 2000 mV",             seq_lhrh_duty_pm(2000U, true), 400);
    EQ("T1/D1", "monopolar duty at 5000 mV",             seq_lhrh_duty_pm(5000U, true), 400);
    EQ("T1/D1", "monopolar pulse width in timer counts", (240U * seq_lhrh_duty_pm(700U, true) + 500U) / 1000U, 96);
    EQ("D5",    "bipolar duty at 0 mV",                  seq_lhrh_duty_pm(0U, false),    450);
    EQ("D5",    "bipolar duty at 1000 mV",               seq_lhrh_duty_pm(1000U, false), 420);
    EQ("D5",    "bipolar duty at 1500 mV",               seq_lhrh_duty_pm(1500U, false), 350);
    EQ("D5",    "bipolar duty at 2500 mV",               seq_lhrh_duty_pm(2500U, false), 300);
    EQ("V6",    "bipolar HV at Pi PWM 85 % (mV)",        seq_hv_target_mv(850U, false),  2500);
    EQ("V6",    "bipolar HV at Pi PWM 100 % (clamped)",  seq_hv_target_mv(1000U, false), 2500);
    EQ("V1",    "monopolar HV at Pi PWM 50 %",           seq_hv_target_mv(500U, true),   0);
    EQ("V1",    "monopolar HV at Pi PWM 75 %",           seq_hv_target_mv(750U, true),   ceil_mono / 2U);
    EQ("V1",    "monopolar HV at Pi PWM 100 %",          seq_hv_target_mv(1000U, true),  ceil_mono);

    /* ---- T8: bring-up ceiling ----------------------------------------- */
#if !HV_MONO_FULL_CEILING
    EQ("T8/V3", "Pi PWM 100 % -> PWM-DAC duty (%)",
       (seq_hv_target_mv(1000U, true) * 100U) / HV_PSU_FULL_MV, 14);
#endif

    /* ---- T2: start sequence (monopolar, Pi PWM 100 %) ------------------ */
    to_idle(true, 1000U);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);   EQ("T2/S1", "press -> SD = run (ms)", n, 1);
    n = step_until(c_drive, 500U);    EQ("T2/S1", "SD = run -> drive on (ms)", n, T_SD_SETTLE_MS);
    EQ("T2/S1", "HV command while drive runs alone (mV)", g_out->hv_applied_mv, 0);
    EQ("T2/S1", "HVDC while drive runs alone", g_out->hvdc_on, 0);
    n = step_until(c_hvdc, 500U);     EQ("T2/S1", "drive on -> HVDC on (ms)", n, T_DRIVE_BEFORE_HV_MS);
    EQ("T2/S1", "HV command in the tick HVDC switches on (mV)", g_out->hv_applied_mv, 0);
    n = step_until(c_hv_moving, 500U); EQ("T2/S1", "HVDC on -> first HV step (ms)", n, 1);
    EQ("T2/V4", "size of the first HV step (mV)", g_out->hv_applied_mv, 10);

    /* ---- T4: slew up and down ------------------------------------------ */
    n = 1U + step_until(c_at_target, 2000U);
    EQ("T4/V4", "ramp 0 -> ceiling (ms)", n, (ceil_mono * HV_SLEW_FULL_SCALE_MS) / HV_PSU_FULL_MV);
    EQ("T4/V4", "HV command at the end of the ramp (mV)", g_out->hv_applied_mv, ceil_mono);
    g_in.pipwm_permille = 500U;       /* Pi steps to zero: ramp down, not a stop */
    n = step_until(c_at_target, 2000U);
    EQ("T4/V4", "ramp ceiling -> 0 (ms)", n, (ceil_mono * HV_SLEW_FULL_SCALE_MS) / HV_PSU_FULL_MV);
    EQ("T4/V4", "still in RUN after the ramp down", g_out->state, SEQ_RUN);
    g_in.pipwm_permille = 750U;
    step(5U);
    EQ("T4/V4", "5 ms after a step to half scale (mV)", g_out->hv_applied_mv,
       (ceil_mono / 2U < 50U) ? ceil_mono / 2U : 50U);

    /* ---- T3: stop by footswitch ---------------------------------------- */
    to_running(true, 1000U);
    g_in.fs_pressed = false;
    step(1U);
    EQ("T3/S4", "release: drive off in the same tick", g_out->drive_on, 0);
    EQ("T3/S4", "release: HVDC off in the same tick", g_out->hvdc_on, 0);
    EQ("T3/S4", "release: HV command 0 in the same tick (mV)", g_out->hv_applied_mv, 0);
    EQ("T3/S4", "release: SD still run", g_out->sd_run, 1);
    EQ("G1",    "stop reason = footswitch", g_out->last_stop, SEQ_STOP_FOOTSWITCH);
    n = step_until(c_sd_off, 500U);
    EQ("T3/S4", "release -> SD = shutdown (ms)", n, T_SD_SETTLE_MS);
    EQ("T3/S5", "state after the stop = lockout", g_out->state, SEQ_LOCKOUT);

    /* ---- T5: restart pause ---------------------------------------------- */
    EQ("T5/S5", "restart pause constant (ms)", T_RESTART_LOCKOUT_MS, 3000);
    /* a press that begins in the last ms of the pause is still discarded */
    step(T_RESTART_LOCKOUT_MS - T_SD_SETTLE_MS - 2U);
    g_in.fs_pressed = true;
    step(2000U);
    EQ("T5/N4", "press 1 ms before the pause ends, held 2 s: SD = run", g_out->sd_run, 0);
    g_in.fs_pressed = false; step(FS_RELEASE_DEBOUNCE_MS);
    g_in.fs_pressed = true;
    (void) step_until(c_run, 1000U);
    EQ("T5/N4", "fresh press after that -> running", g_out->state, SEQ_RUN);
    g_in.fs_pressed = false;
    step(1U);
    (void) step_until(c_sd_off, 500U);
    /* press again 500 ms after the release, inside the pause: discarded (note 4) */
    step(500U - T_SD_SETTLE_MS);        /* now 500 ms after the release tick     */
    g_in.fs_pressed = true;
    step(T_RESTART_LOCKOUT_MS + 5000U);
    EQ("T5/N4", "press inside the pause, held 8 s: SD = run", g_out->sd_run, 0);
    EQ("T5/N4", "same: drive", g_out->drive_on, 0);
    EQ("T5/N4", "same: state = off (pause over, waiting for a fresh press)", g_out->state, SEQ_OFF);
    g_in.fs_pressed = false; step(FS_RELEASE_DEBOUNCE_MS);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("T5/N4", "release + new press after the pause -> SD = run (ms)", n, 1);
    (void) step_until(c_run, 1000U);
    g_in.fs_pressed = false;
    step(1U);
    step(T_RESTART_LOCKOUT_MS + 500U);  /* wait outside the lockout              */
    EQ("T5/S5", "state 500 ms after the pause ended = off", g_out->state, SEQ_OFF);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("T5/S5", "press after the pause -> SD = run (ms)", n, 1);

    /* O8: a stop before the drive was on starts no lockout ... */
    to_idle(true, 1000U);
    g_in.fs_pressed = true;
    step(50U);                          /* inside the SD settle time             */
    g_in.fs_pressed = false;
    step(1U);
    EQ("S5/O8", "stop before the drive was on: lockout (ms)", g_out->lockout_ms, 0);
    (void) step_until(c_off, 500U);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("S5/O8", "same: next press -> SD = run (ms)", n, 1);

    /* ... a stop with the drive on but before HVDC starts the full lockout */
    to_idle(true, 1000U);
    g_in.fs_pressed = true;
    (void) step_until(c_drive, 500U);
    step(5U);                           /* drive running alone, HVDC still off   */
    EQ("S5/O8", "drive on, HVDC still off", g_out->hvdc_on, 0);
    g_in.fs_pressed = false;
    step(1U);
    EQ("S5/O8", "stop with drive on, before HVDC: lockout (ms)", g_out->lockout_ms, T_RESTART_LOCKOUT_MS);

    /* ---- T6: Pi PWM removed, PiEN dropped, PiTreatEn changed ------------ */
    to_running(true, 1000U);
    g_in.pipwm_valid = false;
    step(1U);
    EQ("T6/V5", "Pi PWM stale: drive off in the same tick", g_out->drive_on, 0);
    EQ("T6/V5", "Pi PWM stale: HVDC off in the same tick", g_out->hvdc_on, 0);
    EQ("T6/V5", "stop reason = PiPWM", g_out->last_stop, SEQ_STOP_PIPWM);

    to_running(true, 1000U);
    g_in.pien = false;
    step(1U);
    EQ("T6/S4", "PiEN low: drive off in the same tick", g_out->drive_on, 0);
    EQ("T6/S4", "PiEN low: HVDC off in the same tick", g_out->hvdc_on, 0);
    EQ("T6/S4", "stop reason = PiEN", g_out->last_stop, SEQ_STOP_PIEN);

    to_running(true, 1000U);
    g_in.mode_mono = false;             /* PiTreatEn flips to bipolar mid-run    */
    g_in.pipwm_permille = 850U;
    step(1U);
    EQ("T6/S3", "mode change: drive off in the same tick", g_out->drive_on, 0);
    EQ("T6/S3", "mode change: HVDC off in the same tick", g_out->hvdc_on, 0);
    EQ("T6/S3", "mode change: relay still monopolar", g_out->mode_mono, 1);
    EQ("T6/S3", "stop reason = mode", g_out->last_stop, SEQ_STOP_MODE);
    step(T_SD_SETTLE_MS - 1U);
    EQ("T6/S3", "relay still monopolar 1 ms before SD = shutdown", g_out->mode_mono, 1);
    step(1U);
    EQ("T6/S3", "SD = shutdown 100 ms after the stop", g_out->sd_run, 0);
    step(1U);
    EQ("T6/S3", "relay switched 1 ms after SD = shutdown", g_out->mode_mono, 0);
    step(T_RESTART_LOCKOUT_MS + 5000U);  /* footswitch still held all the time    */
    EQ("T6/N4", "mode change, footswitch held 8 s: SD = run (no restart by itself)", g_out->sd_run, 0);
    EQ("T6/N4", "same: drive", g_out->drive_on, 0);
    g_in.fs_pressed = false; step(FS_RELEASE_DEBOUNCE_MS);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("T6/N4", "fresh press after the mode change -> SD = run (ms)", n, 1);
    (void) step_until(c_run, 1000U);
    (void) step_until(c_at_target, 2000U);
    EQ("T6/S3", "after the fresh press: bipolar HV command (mV)", g_out->hv_applied_mv, 2500);
    EQ("T6/S3", "after the fresh press: bipolar duty (per-mille)", g_out->lhrh_duty_pm, 300);

    /* ---- T7: reset with the footswitch held ---------------------------- */
    sim_reset(true);
    inputs(true, true, true, 1000U, true, false);
    step(10000U);
    EQ("T7/S6", "10 s after reset, footswitch held: SD = run", g_out->sd_run, 0);
    EQ("T7/S6", "10 s after reset, footswitch held: drive", g_out->drive_on, 0);
    EQ("T7/S6", "stop reason after reset = boot", g_out->last_stop, SEQ_STOP_BOOT);
    g_in.fs_pressed = false; step(30U);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("T7/S6", "release + fresh press -> SD = run (ms)", n, 1);

    /* reset, then a fresh press inside the boot lockout */
    sim_reset(true);
    inputs(true, false, true, 1000U, true, false);
    step(300U);
    g_in.fs_pressed = true;
    step(T_RESTART_LOCKOUT_MS + 5000U);
    EQ("T7/N4", "press 300 ms after reset (inside the boot pause), held: SD = run", g_out->sd_run, 0);
    g_in.fs_pressed = false; step(FS_RELEASE_DEBOUNCE_MS);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("T7/N4", "fresh press after the boot pause -> SD = run (ms)", n, 1);

    /* stop by PiEN with the footswitch held: PiEN back does not restart */
    to_running(true, 1000U);
    g_in.pien = false; step(50U);
    g_in.pien = true;  step(T_RESTART_LOCKOUT_MS + 5000U);
    EQ("N4", "PiEN dropped and restored, footswitch held: drive", g_out->drive_on, 0);
    EQ("N4", "same: SD = run", g_out->sd_run, 0);

    /* stop by a Pi PWM gap with the footswitch held: PWM back does not restart */
    to_running(true, 1000U);
    g_in.pipwm_valid = false; step(50U);
    g_in.pipwm_valid = true;  step(T_RESTART_LOCKOUT_MS + 5000U);
    EQ("N4", "Pi PWM gap, footswitch held: drive", g_out->drive_on, 0);

    /* ---- S6: fault ------------------------------------------------------ */
    to_running(true, 1000U);
    g_in.fault = true;
    step(1U);
    EQ("S6", "fault: drive off in the same tick", g_out->drive_on, 0);
    EQ("S6", "fault: HVDC off in the same tick", g_out->hvdc_on, 0);
    EQ("S6", "fault: HV command 0 in the same tick (mV)", g_out->hv_applied_mv, 0);
    EQ("S6", "stop reason = fault", g_out->last_stop, SEQ_STOP_FAULT);
    g_in.fault = false;                 /* fault clears, footswitch still held   */
    step(10000U);
    EQ("S6", "10 s after the fault cleared, footswitch held: drive", g_out->drive_on, 0);
    EQ("S6", "same: SD = run", g_out->sd_run, 0);
    g_in.fs_pressed = false; step(30U);
    g_in.fs_pressed = true;
    n = step_until(c_sd_run, 500U);
    EQ("S6", "release + fresh press after the fault -> SD = run (ms)", n, 1);

    /* ---- Input conditioning: debounce (O4, O9) and Pi PWM window (O5) ---- */
    {
        debounce_t d;
        uint32_t   k;

        debounce_init(&d, false);                       /* footswitch released  */
        for (k = 1U; (k <= 100U) && !debounce_step(&d, true, FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS); k++) { }
        EQ("O4", "footswitch press accepted after (ms)", k, 20);
        for (k = 1U; (k <= 100U) && debounce_step(&d, false, FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS); k++) { }
        EQ("O4", "footswitch release accepted after (ms)", k, 3);

        debounce_init(&d, true);                        /* pressed, 2 ms glitch  */
        (void) debounce_step(&d, false, FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS);
        (void) debounce_step(&d, false, FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS);
        EQ("O4", "2 ms release glitch ignored (still pressed)",
           debounce_step(&d, true, FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS), 1);

        debounce_init(&d, true);                        /* PiTreatEn: monopolar  */
        for (k = 1U; (k <= 100U) && debounce_step(&d, false, MODE_DEBOUNCE_MS, MODE_DEBOUNCE_MS); k++) { }
        EQ("O9", "PiTreatEn change accepted after (ms)", k, 20);
        debounce_init(&d, true);
        for (k = 0U; k < 19U; k++) { (void) debounce_step(&d, false, MODE_DEBOUNCE_MS, MODE_DEBOUNCE_MS); }
        EQ("O9", "19 ms PiTreatEn glitch ignored", debounce_step(&d, true, MODE_DEBOUNCE_MS, MODE_DEBOUNCE_MS), 1);
    }
    EQ("O5", "Pi PWM 1 kHz plausible",            seq_pipwm_period_ok(120000U, 120000000U), 1);
    EQ("O5", "Pi PWM 50 Hz (lower edge) plausible", seq_pipwm_period_ok(2400000U, 120000000U), 1);
    EQ("O5", "Pi PWM 40 Hz implausible",          seq_pipwm_period_ok(3000000U, 120000000U), 0);
    EQ("O5", "Pi PWM 20 kHz (upper edge) plausible", seq_pipwm_period_ok(6000U, 120000000U), 1);
    EQ("O5", "Pi PWM 50 kHz implausible",         seq_pipwm_period_ok(2400U, 120000000U), 0);
    EQ("O5", "period 0 implausible",              seq_pipwm_period_ok(0U, 120000000U), 0);

    printf("\n%d checks, %d failed (rules checked on every simulated tick included).\n",
           g_checks, g_failed);

    return g_failed ? 1 : 0;
}
