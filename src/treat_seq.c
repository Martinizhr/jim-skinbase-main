/*
 * Treatment sequencer: see treat_seq.h. No hardware access in this file.
 */
#include "treat_seq.h"

#define HV_SLEW_STEP_UV  ((HV_PSU_FULL_MV * 1000U) / HV_SLEW_FULL_SCALE_MS)  /* per tick */

/* ------------------------------------------------------------------------- *
 * Bipolar LH/RH duty against the HV command (D5: unchanged from the July 2026
 * bench calibration, 45 % -> 30 % over 0..2.5 V). Linear between the points,
 * flat past the ends. Monopolar no longer has a table (D1).
 * ------------------------------------------------------------------------- */
typedef struct { uint16_t hv_mv; uint16_t duty_pm; } lhrh_point_t;

static const lhrh_point_t g_lhrh_curve_bipolar[] =
{
    {    0U, 450U },   /* <= 0.9 V -> 45.0% */
    {  900U, 450U },
    { 1000U, 420U },   /* 1.0 V -> 42.0% */
    { 1100U, 400U },   /* 1.1 V -> 40.0% */
    { 1500U, 350U },   /* 1.5 V -> 35.0% */
    { 2000U, 300U },   /* 2.0 V -> 30.0% */
    { 2500U, 300U },   /* >= 2.5 V -> 30.0% */
};

uint32_t seq_lhrh_duty_pm(uint32_t hv_mv, bool mode_mono)
{
    uint32_t duty = MONO_LHRH_DUTY_PM;

    if (!mode_mono)
    {
        const lhrh_point_t * t = g_lhrh_curve_bipolar;
        uint32_t             n = sizeof(g_lhrh_curve_bipolar) / sizeof(t[0]);

        duty = t[n - 1U].duty_pm;
        if (hv_mv <= t[0].hv_mv)
        {
            duty = t[0].duty_pm;
        }
        else
        {
            for (uint32_t i = 1U; i < n; i++)
            {
                if (hv_mv <= t[i].hv_mv)
                {
                    int32_t v0 = t[i - 1U].hv_mv, v1 = t[i].hv_mv;
                    int32_t d0 = t[i - 1U].duty_pm, d1 = t[i].duty_pm;
                    duty = (uint32_t) (d0 + ((d1 - d0) * ((int32_t) hv_mv - v0)) / (v1 - v0));
                    break;
                }
            }
        }
    }

    return (duty > LHRH_MAX_DUTY_PM) ? LHRH_MAX_DUTY_PM : duty;
}

uint32_t seq_hv_target_mv(uint32_t pipwm_permille, bool mode_mono)
{
    uint32_t pm_max = mode_mono ? MONOPOLAR_PIPWM_MAX_PERMILLE : BIPOLAR_PIPWM_MAX_PERMILLE;
    uint32_t hv_max = mode_mono ? MONOPOLAR_HV_ACTIVE_MAX_MV   : BIPOLAR_HV_MAX_MV;
    uint32_t pm     = pipwm_permille;

    if (pm < PIPWM_MIN_PERMILLE) { pm = PIPWM_MIN_PERMILLE; }
    if (pm > pm_max)             { pm = pm_max; }

    return ((pm - PIPWM_MIN_PERMILLE) * hv_max) / (pm_max - PIPWM_MIN_PERMILLE);
}

void debounce_init(debounce_t * d, bool state)
{
    d->state = state;
    d->count = 0U;
}

bool debounce_step(debounce_t * d, bool raw, uint32_t ticks_to_true, uint32_t ticks_to_false)
{
    if (raw == d->state)
    {
        d->count = 0U;                       /* steady; nothing pending */
    }
    else if (++d->count >= (raw ? ticks_to_true : ticks_to_false))
    {
        d->state = raw;                      /* new level held long enough */
        d->count = 0U;
    }
    else
    {
        /* still waiting */
    }

    return d->state;
}

bool seq_pipwm_period_ok(uint32_t period_counts, uint32_t counts_per_second)
{
    return (period_counts >= (counts_per_second / PIPWM_FREQ_MAX_HZ)) &&
           (period_counts <= (counts_per_second / PIPWM_FREQ_MIN_HZ));
}

void seq_init(seq_t * s, bool mode_mono)
{
    s->out.state         = SEQ_LOCKOUT;      /* S5: the pause also runs at boot */
    s->out.last_stop     = SEQ_STOP_BOOT;
    s->out.permit        = false;
    s->out.armed         = false;            /* S6: fresh press after a reset   */
    s->out.mode_mono     = mode_mono;
    s->out.sd_run        = false;
    s->out.drive_on      = false;
    s->out.hvdc_on       = false;
    s->out.lhrh_duty_pm  = seq_lhrh_duty_pm(0U, mode_mono);
    s->out.hv_target_mv  = 0U;
    s->out.hv_applied_mv = 0U;
    s->out.hv_ceiling_mv = mode_mono ? MONOPOLAR_HV_ACTIVE_MAX_MV : BIPOLAR_HV_MAX_MV;
    s->out.lockout_ms    = T_RESTART_LOCKOUT_MS;
    s->timer_ms          = 0U;
    s->hv_applied_uv     = 0U;
    s->drive_was_on      = false;
}

/* S4/S6: drive off, HV command to 0 without slew, HVDC off, all in this tick.
 * SD follows after the settle time. */
static void seq_stop(seq_t * s, seq_stop_t reason)
{
    s->out.drive_on  = false;
    s->out.hvdc_on   = false;
    s->hv_applied_uv = 0U;
    s->out.last_stop = reason;
    s->out.armed     = false;            /* bench note 4: fresh press after every stop */
    s->timer_ms      = T_SD_SETTLE_MS;
    s->out.state     = SEQ_STOP_SD;

    /* S5/O8: restart pause after every stop in which the drive had been switched
     * on, whether or not HVDC came on (it is not known that HVDC controls
     * anything). A minimum pause, not a discharge guarantee. */
    if (s->drive_was_on)
    {
        s->out.lockout_ms = T_RESTART_LOCKOUT_MS;   /* counted from the stop */
        s->drive_was_on   = false;
    }
}

const seq_out_t * seq_tick(seq_t * s, const seq_in_t * in)
{
    seq_out_t * o = &s->out;

    /* A press counts only if it BEGINS while nothing forbids a start: the
     * footswitch must be seen released with no fault and no restart pause running
     * (S6; bench note 4). Every stop, the pause and a fault take that away again,
     * so a footswitch that is held through any of them never starts RF by itself. */
    if (in->fault || (o->lockout_ms > 0U))
    {
        o->armed = false;
    }
    else if (!in->fs_pressed)
    {
        o->armed = true;
    }
    else
    {
        /* pressed: keeps whatever it had */
    }

    o->permit = in->pien && in->fs_pressed && in->pipwm_valid && (!in->fault) && o->armed;

    /* Why the permit is gone, most important first (only used when stopping). */
    seq_stop_t reason = SEQ_STOP_NONE;
    if      (in->fault)                      { reason = SEQ_STOP_FAULT; }
    else if (!in->pien)                      { reason = SEQ_STOP_PIEN; }
    else if (!in->fs_pressed)                { reason = SEQ_STOP_FOOTSWITCH; }
    else if (!in->pipwm_valid)               { reason = SEQ_STOP_PIPWM; }
    else if (in->mode_mono != o->mode_mono)  { reason = SEQ_STOP_MODE; }   /* S3 */
    else                                     { /* permit present */ }

    if (o->lockout_ms > 0U)
    {
        o->lockout_ms--;
    }

    bool was_running = (SEQ_RUN == o->state);

    switch (o->state)
    {
        case SEQ_LOCKOUT:
        case SEQ_OFF:
            o->mode_mono = in->mode_mono;   /* S3: the relay moves only here, all is off */
            if (o->lockout_ms > 0U)
            {
                o->state = SEQ_LOCKOUT;                             /* S5: pause, no start */
            }
            else if (o->permit)
            {
                o->sd_run       = true;                             /* S1(a) */
                s->drive_was_on = false;
                s->timer_ms    = T_SD_SETTLE_MS;                    /* S1(b) */
                o->state       = SEQ_SD_SETTLE;
            }
            else
            {
                o->state = SEQ_OFF;
            }
            break;

        case SEQ_SD_SETTLE:
            if (SEQ_STOP_NONE != reason)
            {
                seq_stop(s, reason);
            }
            else if (--s->timer_ms == 0U)
            {
                o->drive_on     = true;                             /* S1(c): HV still 0 */
                s->drive_was_on = true;
                s->timer_ms = T_DRIVE_BEFORE_HV_MS;                 /* S1(d) */
                o->state    = SEQ_DRIVE_ONLY;
            }
            else
            {
                /* settling */
            }
            break;

        case SEQ_DRIVE_ONLY:
            if (SEQ_STOP_NONE != reason)
            {
                seq_stop(s, reason);
            }
            else if (--s->timer_ms == 0U)
            {
                o->hvdc_on     = true;                              /* S1(e) */
                o->state       = SEQ_RUN;                           /* S1(f): slew from 0 */
            }
            else
            {
                /* drive running alone */
            }
            break;

        case SEQ_RUN:
            if (SEQ_STOP_NONE != reason)
            {
                seq_stop(s, reason);
            }
            break;

        case SEQ_STOP_SD:
            if (--s->timer_ms == 0U)
            {
                o->sd_run = false;
                o->state  = (o->lockout_ms > 0U) ? SEQ_LOCKOUT : SEQ_OFF;
            }
            break;

        default:
            seq_stop(s, SEQ_STOP_FAULT);
            break;
    }

    /* HV command for the latched mode. The target is what the Pi asks for; the
     * applied value moves toward it by at most one slew step per tick (V4) and is
     * forced to 0 whenever the sequence is not in RUN. The first step comes one
     * tick after HVDC switches on. */
    o->hv_ceiling_mv = o->mode_mono ? MONOPOLAR_HV_ACTIVE_MAX_MV : BIPOLAR_HV_MAX_MV;
    o->hv_target_mv  = in->pipwm_valid ? seq_hv_target_mv(in->pipwm_permille, o->mode_mono) : 0U;

    if (was_running && (SEQ_RUN == o->state))
    {
        uint32_t target_uv = o->hv_target_mv * 1000U;
        if (s->hv_applied_uv < target_uv)
        {
            uint32_t gap = target_uv - s->hv_applied_uv;
            s->hv_applied_uv += (gap > HV_SLEW_STEP_UV) ? HV_SLEW_STEP_UV : gap;
        }
        else
        {
            uint32_t gap = s->hv_applied_uv - target_uv;
            s->hv_applied_uv -= (gap > HV_SLEW_STEP_UV) ? HV_SLEW_STEP_UV : gap;
        }
    }
    else
    {
        s->hv_applied_uv = 0U;
    }
    o->hv_applied_mv = s->hv_applied_uv / 1000U;

    o->lhrh_duty_pm = seq_lhrh_duty_pm(o->hv_applied_mv, o->mode_mono);

    return o;
}

const char * seq_state_name(seq_state_t state)
{
    static const char * const names[] = { "OFF", "LOCKOUT", "SD_SETTLE", "DRIVE", "RUN", "STOP_SD" };

    return ((unsigned) state < (sizeof(names) / sizeof(names[0]))) ? names[state] : "?";
}

const char * seq_stop_name(seq_stop_t stop)
{
    static const char * const names[] = { "none", "boot", "footswitch", "PiEN", "PiPWM", "mode", "fault" };

    return ((unsigned) stop < (sizeof(names) / sizeof(names[0]))) ? names[stop] : "?";
}
