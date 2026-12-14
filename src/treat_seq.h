/*
 * Treatment sequencer for the Rev A transformer (requirements of 2026-12-14).
 *
 * Pure logic, no hardware access: one call per 1 ms tick takes the debounced
 * inputs and returns the levels the outputs must have. main.c applies them to
 * the pins and timers. Because nothing here touches the MCU, the same file is
 * compiled on the PC by tools/host_test.sh and stepped through the start, stop,
 * lockout and fault cases.
 *
 * Requirement IDs (D1, V3, S4, ...) refer to bench/FIRMWARE_REQUIREMENTS_RevA.md
 * (revision 2) and reply IDs (O3, O8, ...) to bench/REPLIES.md, both on the
 * branch origin/bench.
 */
#ifndef TREAT_SEQ_H
#define TREAT_SEQ_H

#include <stdbool.h>
#include <stdint.h>

/* ---- LH/RH duty (per-mille of the 500 kHz period) ----------------------- */
#define MONO_LHRH_DUTY_PM            (400U)  /* D1/D2: fixed 40.0 % (96 counts);
                                              * 350 = 35.0 %, the fallback with more
                                              * switching margin                   */
#define LHRH_MAX_DUTY_PM             (450U)  /* D3: hard ceiling, both modes      */

/* ---- HV command (PWM-DAC) ----------------------------------------------- */
#define HV_PSU_FULL_MV               (5000U) /* PWM-DAC 100 % duty               */
#define PIPWM_MIN_PERMILLE           (500U)  /* Pi PWM 50 % -> 0 V (both modes)  */
#define BIPOLAR_PIPWM_MAX_PERMILLE   (850U)  /* Bipolar: Pi PWM 85 % -> ...      */
#define BIPOLAR_HV_MAX_MV            (2500U) /* V6:      ... 2.5 V               */
#define MONOPOLAR_PIPWM_MAX_PERMILLE (1000U) /* Monopolar: Pi PWM 100 % -> ...   */
#define MONOPOLAR_HV_MAX_MV          (5000U) /* V2: ... 5.0 V (about 213 V bus)  */
#define MONOPOLAR_HV_BRINGUP_MAX_MV  (700U)  /* V3: bring-up, about 30 V bus     */

/* V3: the bring-up ceiling is active unless the build deliberately sets
 * -DHV_MONO_FULL_CEILING=1 (see platformio.ini).
 * CONDITION (bench reply O11): 40 % duty has been measured only up to 150 V of
 * bus. Do not use a full-ceiling build (about 213 V) before the bench side has
 * measured 40 % above 150 V. */
#ifndef HV_MONO_FULL_CEILING
 #define HV_MONO_FULL_CEILING        (0)
#endif
#if HV_MONO_FULL_CEILING
 #define MONOPOLAR_HV_ACTIVE_MAX_MV  (MONOPOLAR_HV_MAX_MV)
#else
 #define MONOPOLAR_HV_ACTIVE_MAX_MV  (MONOPOLAR_HV_BRINGUP_MAX_MV)
#endif

/* V4: slew limit of the HV command, as the time for a full-scale change
 * (0 <-> HV_PSU_FULL_MV). 500 ms = 10 mV per 1 ms tick. */
#define HV_SLEW_FULL_SCALE_MS        (500U)

/* ---- Sequence times (1 tick = 1 ms) ------------------------------------- */
#define T_SD_SETTLE_MS               (100U)  /* SD=run -> drive; stop -> SD=shutdown */
#define T_DRIVE_BEFORE_HV_MS         (20U)   /* S1(d): drive runs before HVDC        */
#define T_RESTART_LOCKOUT_MS         (3000U) /* S5: from the stop, and at boot.
                                              * Expect a change: the bus decay with
                                              * the drive off is not measured yet    */

/* O3 (Martin, 2026-12-14): a footswitch press during the lockout is NOT
 * discarded; treatment starts when the lockout ends if the footswitch is still
 * held. Set to 1 for the other behaviour: a press that begins during the lockout
 * is discarded and a new press is needed. (A footswitch held across a mode
 * change starts again after the lockout in both settings, S3.) */
#ifndef LOCKOUT_DISCARDS_PRESS
 #define LOCKOUT_DISCARDS_PRESS      (0)
#endif

/* ---- Input conditioning (1 tick = 1 ms) --------------------------------- */
#define FS_PRESS_DEBOUNCE_MS         (20U)   /* footswitch press must hold this long */
#define FS_RELEASE_DEBOUNCE_MS       (3U)    /* O4: release is accepted after 3 ms   */
#define MODE_DEBOUNCE_MS             (20U)   /* O9: PiTreatEn, both directions       */

/* O5: a Pi PWM period outside this frequency window is implausible and is
 * treated like a missing PWM. PROVISIONAL, deliberately wide: the Pi's PWM
 * frequency has never been recorded (Q8). Narrow it to about +/-30 % around the
 * measured value once that is known. */
#define PIPWM_FREQ_MIN_HZ            (50U)
#define PIPWM_FREQ_MAX_HZ            (20000U)

typedef enum
{
    SEQ_OFF = 0,        /* everything off, start allowed                       */
    SEQ_LOCKOUT,        /* everything off, start refused until the timer ends  */
    SEQ_SD_SETTLE,      /* SD = run, waiting T_SD_SETTLE_MS                    */
    SEQ_DRIVE_ONLY,     /* LH/RH running, HV command 0, HVDC off               */
    SEQ_RUN,            /* HVDC on, HV command slewing to / following target   */
    SEQ_STOP_SD,        /* drive, HV and HVDC off; SD still run for the settle */
} seq_state_t;

typedef enum
{
    SEQ_STOP_NONE = 0,  /* no stop since power-up other than the boot lockout  */
    SEQ_STOP_BOOT,      /* MCU reset: bus assumed charged                      */
    SEQ_STOP_FOOTSWITCH,
    SEQ_STOP_PIEN,
    SEQ_STOP_PIPWM,     /* Pi PWM missing / stale (V5)                         */
    SEQ_STOP_MODE,      /* PiTreatEn changed while active (S3)                 */
    SEQ_STOP_FAULT,     /* fault input (S6)                                    */
} seq_stop_t;

typedef struct
{
    bool     pien;            /* PiEN high                                     */
    bool     fs_pressed;      /* footswitch pressed (debounced)                */
    bool     pipwm_valid;     /* Pi PWM edges seen within the stale time       */
    uint32_t pipwm_permille;  /* measured Pi PWM duty, 0..1000                 */
    bool     mode_mono;       /* PiTreatEn asks for monopolar                  */
    bool     fault;           /* any fault input active                        */
} seq_in_t;

typedef struct
{
    seq_state_t state;
    seq_stop_t  last_stop;
    bool        permit;        /* all start conditions met this tick           */
    bool        armed;         /* footswitch was seen released since reset/fault */
    bool        mode_mono;     /* relay position: true = monopolar             */
    bool        sd_run;        /* SD line: true = run                          */
    bool        drive_on;      /* LH/RH pulses                                 */
    bool        hvdc_on;       /* HVDC line; PWM-DAC pin follows it            */
    uint32_t    lhrh_duty_pm;  /* LH/RH duty to apply                          */
    uint32_t    hv_target_mv;  /* HV command asked for by the Pi               */
    uint32_t    hv_applied_mv; /* HV command after the slew limiter            */
    uint32_t    hv_ceiling_mv; /* ceiling of the active mode                   */
    uint32_t    lockout_ms;    /* remaining restart lockout                    */
} seq_out_t;

typedef struct
{
    seq_out_t out;
    uint32_t  timer_ms;        /* settle timer of the current state            */
    uint32_t  hv_applied_uv;   /* slew limiter state, microvolts               */
    bool      drive_was_on;    /* LH/RH were switched on in this run (O8)      */
    bool      fs_prev;         /* footswitch state of the previous tick        */
} seq_t;

/* Reset state: everything off, restart lockout running (the bus is assumed
 * charged), fresh footswitch press required. mode_mono is the relay position to
 * start from. */
void seq_init(seq_t * s, bool mode_mono);

/* One 1 ms step. The returned pointer is valid until the next call. */
const seq_out_t * seq_tick(seq_t * s, const seq_in_t * in);

/* Debouncer: the output changes only after the raw input has differed from it
 * for the given number of consecutive ticks (separately for each direction). */
typedef struct
{
    bool     state;
    uint32_t count;
} debounce_t;

void debounce_init(debounce_t * d, bool state);
bool debounce_step(debounce_t * d, bool raw, uint32_t ticks_to_true, uint32_t ticks_to_false);

/* O5: true if a measured Pi PWM period (in timer counts) is inside the
 * plausible frequency window. */
bool seq_pipwm_period_ok(uint32_t period_counts, uint32_t counts_per_second);

/* HV command (mV) for a Pi PWM duty in the given mode; 0 below 50 %. */
uint32_t seq_hv_target_mv(uint32_t pipwm_permille, bool mode_mono);

/* LH/RH duty (per-mille) for the given mode and applied HV command. */
uint32_t seq_lhrh_duty_pm(uint32_t hv_mv, bool mode_mono);

const char * seq_state_name(seq_state_t state);
const char * seq_stop_name(seq_stop_t stop);

#endif /* TREAT_SEQ_H */
