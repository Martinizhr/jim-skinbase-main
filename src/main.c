/*
 * Phase-shifted PWM test for the custom R7FA6T1AD3CFM board.
 *
 *   RH = P400 = GTIOC6A  (logic analyzer CH14)
 *   LH = P401 = GTIOC6B  (logic analyzer CH15)
 *
 * RH and LH carry the SAME duty cycle, with RH delayed by half a period (180 deg
 * out of phase) -- i.e. two interleaved pulses, NOT a complementary pair.
 *
 * Both pins are GTIOC6A/B of the one GPT channel (6), so a single counter drives
 * them. GPT one-shot pulse mode (saw-wave, runs every period) lets each output's
 * rising and falling edge be placed independently:
 *   GTIOCA (RH) pulse = [GTCCRC, GTCCRD],  GTIOCB (LH) pulse = [GTCCRE, GTCCRF].
 * We place LH at [1, 1+D] and RH at [1+T/2, 1+T/2+D] (T/2 = 20 counts = 180 deg).
 *
 * Clocking: GPT counts PCLKD (= 20 MHz). 40-count period -> 500 kHz. Duty D in
 * counts = period * pct / 100 (e.g. 10% = 4 counts).
 *
 * Duty is capped at 45%: at >= 50% the two same-duty pulses would overlap, and
 * staying under 45% keeps a margin (and is why no dead time is needed).
 */
#include "hal_data.h"
#include "r_gpt.h"
#include "r_iic_master.h"
#include "r_sci_uart.h"
#include "vector_data.h"
#include <stdio.h>
#include <string.h>

#define PWM_PERIOD_COUNTS    (240U)                    /* 120 MHz / 240 = 500 kHz */
#define PWM_PHASE_OFFSET     (PWM_PERIOD_COUNTS / 2U)  /* 180 deg = 120 counts   */
#define PWM_BASE_OFFSET      (1U)                      /* keep edges off count 0 */
#define PWM_MAX_DUTY_PCT     (45U)                     /* hard duty ceiling      */
#define PWM_MAX_DUTY_PM      (PWM_MAX_DUTY_PCT * 10U)  /* same, in per-mille (450) */
#define PWM_STEP_MS          (10U)                     /* time at each duty step */

/* Duty in per-mille of full scale (0..1000) -> counts, rounded to nearest. At a
 * 240-count period (500 kHz @ 120 MHz) this resolves ~0.42% steps. */
#define PWM_DUTY_COUNTS_PM(pm) (((PWM_PERIOD_COUNTS * (pm)) + 500U) / 1000U)

#define GPT_LEADING          (GPT_IO_PIN_ONE_SHOT_LEADING_EDGE)
#define GPT_TRAILING         (GPT_IO_PIN_ONE_SHOT_TRAILING_EDGE)

static gpt_instance_ctrl_t g_pwm_ctrl;

static const gpt_extended_cfg_t g_pwm_ext =
{
    /* Both outputs start low and toggle at their compare matches, producing one
     * pulse per period. gtior_setting left 0 so FSP configures toggle-mode GTIOR
     * for one-shot pulse mode. */
    .gtioca            = { .output_enabled = true, .stop_level = GPT_PIN_LEVEL_HIGH },
    .gtiocb            = { .output_enabled = true, .stop_level = GPT_PIN_LEVEL_HIGH },
    .start_source      = GPT_SOURCE_NONE,
    .stop_source       = GPT_SOURCE_NONE,
    .clear_source      = GPT_SOURCE_NONE,
    .capture_a_source  = GPT_SOURCE_NONE,
    .capture_b_source  = GPT_SOURCE_NONE,
    .count_up_source   = GPT_SOURCE_NONE,
    .count_down_source = GPT_SOURCE_NONE,
    .capture_filter_gtioca = GPT_CAPTURE_FILTER_NONE,
    .capture_filter_gtiocb = GPT_CAPTURE_FILTER_NONE,
    .capture_a_ipl     = BSP_IRQ_DISABLED,
    .capture_b_ipl     = BSP_IRQ_DISABLED,
    .capture_a_irq     = FSP_INVALID_VECTOR,
    .capture_b_irq     = FSP_INVALID_VECTOR,
    .p_pwm_cfg         = NULL,            /* no dead time */
    .gtior_setting.gtior = 0U,
};

static const timer_cfg_t g_pwm_cfg =
{
    .mode              = TIMER_MODE_ONE_SHOT_PULSE,
    .period_counts     = PWM_PERIOD_COUNTS,
    .duty_cycle_counts = PWM_BASE_OFFSET,    /* placeholder; edges set below */
    .source_div        = TIMER_SOURCE_DIV_1, /* PCLKD / 1 */
    .channel           = 6,
    .cycle_end_ipl     = BSP_IRQ_DISABLED,
    .cycle_end_irq     = FSP_INVALID_VECTOR,
    .p_callback        = NULL,
    .p_context         = NULL,
    .p_extend          = &g_pwm_ext,
};

/* ------------------------------------------------------------------------- *
 * PWM-to-DC output on P500 = GTIOC11A (GPT channel 11), logic analyzer CH0.
 *
 * 1 kHz PWM whose duty ramps 0% -> 100% in 0.1% steps, one step per period, then
 * wraps. Fed to an RC low-pass it produces a rising DC ramp (a PWM DAC). The
 * per-period step is done in the GPT11 cycle-end (overflow) interrupt so it is
 * exactly one jump per wave, independent of the main loop.
 *
 *   PCLKD = 20 MHz -> period 20000 counts = 1 kHz.
 *   0.1% of 20000 = 20 counts per step; 0..20000 = 0..100%.
 * ------------------------------------------------------------------------- */
#define DAC_PERIOD_COUNTS    (120000U) /* 120 MHz / 120000 = 1 kHz */

static gpt_instance_ctrl_t g_dac_ctrl;
static volatile uint32_t   g_dac_duty = 0U;

void pwm_dac_overflow_cb(timer_callback_args_t * p_args);

static const gpt_extended_cfg_t g_dac_ext =
{
    .gtioca            = { .output_enabled = true,  .stop_level = GPT_PIN_LEVEL_LOW },
    .gtiocb            = { .output_enabled = false, .stop_level = GPT_PIN_LEVEL_LOW },
    .start_source      = GPT_SOURCE_NONE,
    .stop_source       = GPT_SOURCE_NONE,
    .clear_source      = GPT_SOURCE_NONE,
    .capture_a_source  = GPT_SOURCE_NONE,
    .capture_b_source  = GPT_SOURCE_NONE,
    .count_up_source   = GPT_SOURCE_NONE,
    .count_down_source = GPT_SOURCE_NONE,
    .capture_filter_gtioca = GPT_CAPTURE_FILTER_NONE,
    .capture_filter_gtiocb = GPT_CAPTURE_FILTER_NONE,
    .capture_a_ipl     = BSP_IRQ_DISABLED,
    .capture_b_ipl     = BSP_IRQ_DISABLED,
    .capture_a_irq     = FSP_INVALID_VECTOR,
    .capture_b_irq     = FSP_INVALID_VECTOR,
    .p_pwm_cfg         = NULL,
    .gtior_setting.gtior = 0U,
};

static const timer_cfg_t g_dac_cfg =
{
    .mode              = TIMER_MODE_PWM,             /* saw-wave, duty = GTCCRA/period */
    .period_counts     = DAC_PERIOD_COUNTS,
    .duty_cycle_counts = 0U,                         /* start at 0% */
    .source_div        = TIMER_SOURCE_DIV_1,
    .channel           = 11,
    .cycle_end_ipl     = (12),                       /* overflow interrupt enabled */
    .cycle_end_irq     = VECTOR_NUMBER_GPT11_COUNTER_OVERFLOW,
    .p_callback        = pwm_dac_overflow_cb,
    .p_context         = NULL,
    .p_extend          = &g_dac_ext,
};

/* ------------------------------------------------------------------------- *
 * PiPWM duty measurement: P104 = GTIOC1B, measured with GPT1 input capture.
 *
 * The incoming PWM from the Pi clears the GPT1 counter on every rising edge, so:
 *   capture A (rising) = period counts,  capture B (falling) = high-time counts.
 * duty = high / period. GPT1 is a 32-bit counter at PCLKD/1 (20 MHz, 50 ns), so
 * any PiPWM frequency fits without a prescaler. The capture sources OR together
 * the "_WHILE_GTIOCA_LOW/HIGH" variants so the (unconnected) GTIOC1A level is
 * irrelevant. Duty is computed continuously, independent of PiEN.
 * ------------------------------------------------------------------------- */
/* PiPWM duty -> HV-PSU control voltage -> PWM-DAC duty. The PiPWM input range
 * maps linearly to the HV-PSU control voltage 0..(mode max). The PWM-DAC produces
 * that voltage as a duty cycle, where DAC 100% = HV_PSU_FULL_MV (5.0 V). The
 * range is MODE-DEPENDENT (PiTreatEn): Bipolar uses PiPWM 50-85% -> 0-2.5 V (DAC
 * 0-50%); Monopolar uses PiPWM 50-100% -> 0-3.5 V (DAC 0-70%), hard-capped at
 * 3.5 V (the bench upper stress limit). */
#define PIPWM_MIN_PERMILLE        (500U)   /* PiPWM 50% -> 0 V (both modes) */
#define HV_PSU_FULL_MV            (5000U)  /* PWM-DAC 100% duty = 5.0 V */
#define BIPOLAR_PIPWM_MAX_PERMILLE  (850U)  /* Bipolar:  PiPWM 85%  -> ... */
#define BIPOLAR_HV_MAX_MV           (2500U) /*           ... 2.5 V (DAC 50%) */
#define MONOPOLAR_PIPWM_MAX_PERMILLE (1000U) /* Monopolar: PiPWM 100% -> ... */
#define MONOPOLAR_HV_MAX_MV         (3500U) /*           ... 3.5 V (DAC 70%) */
#define PIPWM_STALE_TICKS    (50U)    /* 50 ms with no edge -> duty treated as 0 */

#define CAP_RISE  ((gpt_source_t) (GPT_SOURCE_GTIOCB_RISING_WHILE_GTIOCA_LOW  \
                                 | GPT_SOURCE_GTIOCB_RISING_WHILE_GTIOCA_HIGH))
#define CAP_FALL  ((gpt_source_t) (GPT_SOURCE_GTIOCB_FALLING_WHILE_GTIOCA_LOW \
                                 | GPT_SOURCE_GTIOCB_FALLING_WHILE_GTIOCA_HIGH))

static gpt_instance_ctrl_t g_cap_ctrl;

void pipwm_capture_cb(timer_callback_args_t * p_args);

static const gpt_extended_cfg_t g_cap_ext =
{
    .gtioca            = { .output_enabled = false, .stop_level = GPT_PIN_LEVEL_LOW },
    .gtiocb            = { .output_enabled = false, .stop_level = GPT_PIN_LEVEL_LOW },
    .start_source      = GPT_SOURCE_NONE,
    .stop_source       = GPT_SOURCE_NONE,
    .clear_source      = CAP_RISE,   /* reset counter each rising edge -> period */
    .capture_a_source  = CAP_RISE,   /* GTCCRA = period (rising-to-rising)       */
    .capture_b_source  = CAP_FALL,   /* GTCCRB = high time (rising-to-falling)   */
    .count_up_source   = GPT_SOURCE_NONE,
    .count_down_source = GPT_SOURCE_NONE,
    .capture_filter_gtioca = GPT_CAPTURE_FILTER_NONE,
    .capture_filter_gtiocb = GPT_CAPTURE_FILTER_NONE,
    .capture_a_ipl     = 13,
    .capture_b_ipl     = 13,
    .capture_a_irq     = VECTOR_NUMBER_GPT1_CAPTURE_COMPARE_A,
    .capture_b_irq     = VECTOR_NUMBER_GPT1_CAPTURE_COMPARE_B,
    .p_pwm_cfg         = NULL,
    .gtior_setting.gtior = 0U,
};

static const timer_cfg_t g_cap_cfg =
{
    .mode              = TIMER_MODE_PERIODIC,   /* free counter, cleared on rising */
    .period_counts     = 0xFFFFFFFFU,
    .duty_cycle_counts = 0U,
    .source_div        = TIMER_SOURCE_DIV_1,
    .channel           = 1,
    .cycle_end_ipl     = BSP_IRQ_DISABLED,
    .cycle_end_irq     = FSP_INVALID_VECTOR,
    .p_callback        = pipwm_capture_cb,
    .p_context         = NULL,
    .p_extend          = &g_cap_ext,
};

/* Debug snapshots (readable over J-Link). */
volatile uint32_t g_pipwm_period   = 0U;   /* last period in counts            */
volatile uint32_t g_pipwm_high     = 0U;   /* last high time in counts         */
volatile uint32_t g_pipwm_permille = 0U;   /* measured duty, 0..1000 (per-mille) */
static volatile uint32_t g_pipwm_stale = PIPWM_STALE_TICKS; /* ticks since edge */

void pipwm_capture_cb(timer_callback_args_t * p_args)
{
    if (TIMER_EVENT_CAPTURE_B == p_args->event)
    {
        /* Falling edge: counter holds the high time (since the last rising). */
        g_pipwm_high = p_args->capture;
    }
    else if (TIMER_EVENT_CAPTURE_A == p_args->event)
    {
        /* Rising edge: counter holds the full period, then resets. */
        uint32_t period = p_args->capture;
        g_pipwm_period = period;
        if (period > 0U)
        {
            uint32_t high = g_pipwm_high;
            if (high > period)
            {
                high = period;
            }
            g_pipwm_permille = (uint32_t) (((uint64_t) high * 1000U) / period);
        }
        g_pipwm_stale = 0U;
    }
}

/* Footswitch, Temp_OS, Sounder mirrors + PiEN/PiTreatEn run on this 1 kHz tick. */
static void footswitch_tick(void);
static void temp_os_tick(void);
static void sounder_tick(void);
static void pien_tick(void);
static void treaten_tick(void);
static void power_chain_tick(void);
static void pwm_set_duty(uint32_t duty_pm);  /* LH/RH duty in per-mille (0..1000) */

/* ------------------------------------------------------------------------- *
 * Calibration curve: LH/RH phase-PWM duty vs HV-PSU control voltage.
 *
 * As the HV-PSU voltage rises the LH/RH duty must drop to keep the RF output
 * stable (avoid skipping). Each treatment mode (PiTreatEn) has its own bench
 * calibration; duty is in per-mille of full scale. Values between points are
 * linearly interpolated, held flat past the table ends.
 * ------------------------------------------------------------------------- */
typedef struct { uint16_t hv_mv; uint16_t duty_pm; } lhrh_point_t;

/* Bipolar (PiTreatEn LOW): 45% -> 30% over 0..2.5 V. */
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

/* Monopolar (PiTreatEn HIGH): 35% -> 22% over 0..3.5 V. */
static const lhrh_point_t g_lhrh_curve_monopolar[] =
{
    {    0U, 350U },   /* <= 1.5 V -> 35.0% */
    { 1500U, 350U },
    { 2000U, 300U },   /* 2.0 V -> 30.0% */
    { 3000U, 300U },   /* 3.0 V -> 30.0% */
    { 3500U, 220U },   /* >= 3.5 V -> 22.0% (stress limit) */
};

/* Linearly interpolate the LH/RH duty (per-mille) for a given HV-PSU mV, using
 * the calibration curve for the active mode (monopolar != 0 -> Monopolar). */
static uint32_t lhrh_duty_pm(uint32_t hv_mv, uint8_t monopolar)
{
    const lhrh_point_t * t = monopolar ? g_lhrh_curve_monopolar : g_lhrh_curve_bipolar;
    uint32_t n = monopolar ? (sizeof(g_lhrh_curve_monopolar) / sizeof(t[0]))
                           : (sizeof(g_lhrh_curve_bipolar)  / sizeof(t[0]));

    if (hv_mv <= t[0].hv_mv)      { return t[0].duty_pm; }
    if (hv_mv >= t[n - 1U].hv_mv) { return t[n - 1U].duty_pm; }
    for (uint32_t i = 1U; i < n; i++)
    {
        if (hv_mv <= t[i].hv_mv)
        {
            int32_t v0 = t[i - 1U].hv_mv, v1 = t[i].hv_mv;
            int32_t d0 = t[i - 1U].duty_pm, d1 = t[i].duty_pm;
            return (uint32_t) (d0 + ((d1 - d0) * ((int32_t) hv_mv - v0)) / (v1 - v0));
        }
    }
    return t[n - 1U].duty_pm;
}

/* Debug snapshots of the derived levels (readable over J-Link). g_treaten is the
 * active mode (1 = Monopolar); defined here because the 1 kHz callback below uses
 * it to pick the per-mode mapping. It is updated each tick by treaten_tick(). */
volatile uint8_t  g_treaten      = 0U;    /* 1 = Monopolar (P111 LOW; Pi-inverted) */
volatile uint32_t g_hv_mv        = 0U;    /* HV-PSU control voltage (mV)    */
volatile uint32_t g_lhrh_duty_pm = 450U;  /* applied LH/RH duty (per-mille) */

/* Fires once per 1 kHz period. Derives the HV-PSU voltage from the measured
 * PiPWM duty, sets the PWM-DAC duty (that voltage) and the LH/RH duty (from the
 * calibration curve), then runs the polled mirrors and PiEN / PiTreatEn. */
void pwm_dac_overflow_cb(timer_callback_args_t * p_args)
{
    (void) p_args;

    /* PiPWM staleness: if no rising edge for PIPWM_STALE_TICKS ms, force duty 0
     * (safe -> DAC off) so a stopped/disconnected PiPWM doesn't hold a level. */
    if (g_pipwm_stale < PIPWM_STALE_TICKS)
    {
        g_pipwm_stale++;
    }
    else
    {
        g_pipwm_permille = 0U;
    }

    /* PiPWM -> HV-PSU control voltage, using the active mode's input range and
     * max (Bipolar 50-85% -> 0-2.5 V; Monopolar 50-100% -> 0-3.5 V). g_treaten is
     * 1 in Monopolar (P111 LOW); it lags one tick, which is harmless. */
    uint32_t pm_max = g_treaten ? MONOPOLAR_PIPWM_MAX_PERMILLE : BIPOLAR_PIPWM_MAX_PERMILLE;
    uint32_t hv_max = g_treaten ? MONOPOLAR_HV_MAX_MV          : BIPOLAR_HV_MAX_MV;
    uint32_t pm = g_pipwm_permille;
    if (pm < PIPWM_MIN_PERMILLE) { pm = PIPWM_MIN_PERMILLE; }
    if (pm > pm_max)             { pm = pm_max; }
    uint32_t hv_mv = ((pm - PIPWM_MIN_PERMILLE) * hv_max)
                     / (pm_max - PIPWM_MIN_PERMILLE);
    g_hv_mv = hv_mv;

    /* PWM-DAC duty = that voltage as a fraction of full scale (DAC 100% = 5 V). */
    g_dac_duty = (uint32_t) (((uint64_t) hv_mv * DAC_PERIOD_COUNTS) / HV_PSU_FULL_MV);
    R_GPT_DutyCycleSet(&g_dac_ctrl, g_dac_duty, GPT_IO_PIN_GTIOCA);

    /* LH/RH duty from this mode's stability calibration curve for this HV voltage. */
    g_lhrh_duty_pm = lhrh_duty_pm(hv_mv, g_treaten);
    pwm_set_duty(g_lhrh_duty_pm);

    footswitch_tick();
    temp_os_tick();
    sounder_tick();
    pien_tick();
    treaten_tick();
    power_chain_tick();   /* permit (PiEN + footswitch) -> SD/HVDC/signal sequence */
}

/* ------------------------------------------------------------------------- *
 * Footswitch -> Pi forwarding with debounce: P410 (low = depressed) -> P207.
 *
 * Polled and debounced inside the 1 kHz PWM-DAC ISR, so no separate timer or
 * external interrupt is needed. A change is forwarded to Pi_Footswitch only
 * after the input holds the new level for FS_DEBOUNCE_TICKS consecutive 1 ms
 * samples, which rejects mechanical switch bounce. Straight-mirror polarity:
 * pressed (P410 low) -> P207 low.
 * ------------------------------------------------------------------------- */
#define FS_DEBOUNCE_TICKS  (20U)    /* 20 * 1 ms = 20 ms stable before accepting */

static bsp_io_level_t g_fs_state;   /* current debounced level (== P207) */
static uint8_t        g_fs_count;   /* consecutive samples at the new level */

/* Establish the initial debounced state from the live pin. Call before the
 * 1 kHz ISR starts running. */
static void footswitch_init(void)
{
    R_IOPORT_PinRead(&g_ioport_ctrl, FOOTSWITCH, &g_fs_state);
    R_IOPORT_PinWrite(&g_ioport_ctrl, PI_FOOTSWITCH, g_fs_state);
    g_fs_count = 0U;
}

static void footswitch_tick(void)
{
    bsp_io_level_t raw;
    R_IOPORT_PinRead(&g_ioport_ctrl, FOOTSWITCH, &raw);
    if (raw == g_fs_state)
    {
        g_fs_count = 0U;                 /* steady; nothing pending */
    }
    else if (++g_fs_count >= FS_DEBOUNCE_TICKS)
    {
        g_fs_state = raw;                /* new level held long enough -> accept */
        g_fs_count = 0U;
        R_IOPORT_PinWrite(&g_ioport_ctrl, PI_FOOTSWITCH, raw);
    }
}

/* ------------------------------------------------------------------------- *
 * LM75BD temperature sensor over I2C, and Temp_OS -> Pi forwarding.
 *
 * The LM75BD sits on IIC channel 1 (SCL1_A = P205, SDA1_A = P206) at 7-bit
 * address 0x48 (A2:A0 all tied to GND -> base address 1001_000). Its OS
 * (over-temperature shutdown) output is open-drain, wired to Temp_OS = P409 and
 * mirrored to Pi_Temp_OS = P112 (LA CH12). OS defaults to active-LOW comparator
 * mode, so the cool/idle level is HIGH.
 *
 * We program the sensor at boot: comparator mode, active-low, 1-fault queue, and
 * the over-temp trip points Tos=60 C / Thyst=55 C (5 C hysteresis). The
 * temperature is read periodically from the main loop; the
 * OS->P112 mirror runs on the 1 kHz tick (clean comparator output -> no
 * debounce needed, just a straight mirror like the footswitch).
 * ------------------------------------------------------------------------- */
#define LM75_ADDR            (0x48U)  /* 1001 A2 A1 A0, all address pins to GND */

/* Register pointer bytes. */
#define LM75_REG_TEMP        (0x00U)
#define LM75_REG_CONF        (0x01U)
#define LM75_REG_THYST       (0x02U)
#define LM75_REG_TOS         (0x03U)

/* Configuration byte: B0 shutdown=0, B1 comp/int=0 (comparator), B2 OS_POL=0
 * (active low), B3:B4 fault queue=00 (1 fault). 0x00 = our intended setup. */
#define LM75_CONF_VALUE      (0x00U)

/* Tos/Thyst are 9-bit two's-complement, 0.5 C/LSB, left-justified in 16 bits
 * (value << 7). Over-temp trip = Tos, clears at Thyst (comparator mode). */
#define LM75_DEGC_TO_REG(c)  ((uint16_t) ((((int16_t) ((c) * 2)) & 0x1FF) << 7))
#define LM75_TOS_DEGC        (50)     /* OS asserts (low) above 50 C (production) */
#define LM75_THYST_DEGC      (45)     /* OS releases (high) below 45 C; 5 C hyst */

static iic_master_instance_ctrl_t g_lm75_ctrl;

static const iic_master_extended_cfg_t g_lm75_ext =
{
    .timeout_mode    = IIC_MASTER_TIMEOUT_MODE_SHORT,
    .timeout_scl_low = IIC_MASTER_TIMEOUT_SCL_LOW_ENABLED,
    /* PCLKB = ICLK/2 = 60 MHz at 120 MHz. IICphi = PCLKB/2^cks = 60M/16 = 3.75 MHz
     * (cks=4). rate ~= IICphi/((BRH+1)+(BRL+1)) = 3.75M/(18+19) = 101 kHz
     * (tHIGH~4.8us, tLOW~5.1us, BRL>BRH -> I2C-spec compliant). */
    .clock_settings  = { .cks_value = 4U, .brh_value = 17U, .brl_value = 18U },
};

void lm75_i2c_callback(i2c_master_callback_args_t * p_args);

static const i2c_master_cfg_t g_lm75_cfg =
{
    .channel     = 1,
    .rate        = I2C_MASTER_RATE_STANDARD,   /* 100 kHz */
    .slave       = LM75_ADDR,
    .addr_mode   = I2C_MASTER_ADDR_MODE_7BIT,
    .ipl         = 12,
    .rxi_irq     = VECTOR_NUMBER_IIC1_RXI,
    .txi_irq     = VECTOR_NUMBER_IIC1_TXI,
    .tei_irq     = VECTOR_NUMBER_IIC1_TEI,
    .eri_irq     = VECTOR_NUMBER_IIC1_ERI,
    .p_transfer_tx = NULL,
    .p_transfer_rx = NULL,
    .p_callback  = lm75_i2c_callback,
    .p_context   = NULL,
    .p_extend    = &g_lm75_ext,
};

/* I2C completion handshake: the driver is non-blocking, so each transfer is
 * followed by a spin on g_i2c_done (set in the callback). */
static volatile bool               g_i2c_done  = false;
static volatile i2c_master_event_t g_i2c_event = I2C_MASTER_EVENT_ABORTED;

/* Debug snapshots, readable over J-Link to confirm the link works. */
volatile int16_t  g_lm75_temp_c10  = 0;        /* temperature in 0.1 C units   */
volatile uint16_t g_lm75_temp_raw  = 0;        /* raw 16-bit Temp register      */
volatile uint8_t  g_lm75_conf_rb   = 0xFFU;    /* Conf register read back       */
volatile uint16_t g_lm75_tos_rb    = 0xFFFFU;  /* Tos register read back        */
volatile int32_t  g_lm75_err       = 0;        /* last fsp_err_t (0 = OK)        */

void lm75_i2c_callback(i2c_master_callback_args_t * p_args)
{
    g_i2c_event = p_args->event;
    g_i2c_done  = true;
}

/* Bounded spin until the in-flight transfer finishes; return false on abort/NACK
 * or timeout. The guard stops an I2C interrupt/config fault from stalling the main
 * loop forever: on timeout it aborts the transfer, bumps a counter and bails. */
#define LM75_WAIT_GUARD  (2000000U)      /* ~tens of ms at 120 MHz; just a backstop */
volatile uint32_t g_lm75_timeouts = 0U;  /* count of I2C waits that timed out */

static bool lm75_wait(void)
{
    for (uint32_t guard = 0U; !g_i2c_done; guard++)
    {
        if (guard >= LM75_WAIT_GUARD)
        {
            (void) R_IIC_MASTER_Abort(&g_lm75_ctrl);
            g_i2c_done = true;
            g_lm75_timeouts++;
            return false;
        }
        /* spin; transfer is driven by the IIC1 interrupts */
    }
    return (I2C_MASTER_EVENT_ABORTED != g_i2c_event);
}

/* Write a register pointer + payload bytes (payload may be 0 length). */
static bool lm75_write(const uint8_t * p_bytes, uint32_t len)
{
    g_i2c_done = false;
    if (FSP_SUCCESS != R_IIC_MASTER_Write(&g_lm75_ctrl, (uint8_t *) p_bytes, len, false))
    {
        return false;
    }
    return lm75_wait();
}

/* Set the register pointer (restart) then read len bytes into buf. */
static bool lm75_read_reg(uint8_t reg, uint8_t * buf, uint32_t len)
{
    g_i2c_done = false;
    if (FSP_SUCCESS != R_IIC_MASTER_Write(&g_lm75_ctrl, &reg, 1U, true)) /* restart */
    {
        return false;
    }
    if (!lm75_wait())
    {
        return false;
    }
    g_i2c_done = false;
    if (FSP_SUCCESS != R_IIC_MASTER_Read(&g_lm75_ctrl, buf, len, false))
    {
        return false;
    }
    return lm75_wait();
}

/* Program the OS output behaviour and trip points. Returns true on success. */
static bool lm75_configure(void)
{
    uint8_t conf[2]  = { LM75_REG_CONF, LM75_CONF_VALUE };
    uint16_t tos     = LM75_DEGC_TO_REG(LM75_TOS_DEGC);
    uint16_t thyst   = LM75_DEGC_TO_REG(LM75_THYST_DEGC);
    uint8_t tos_b[3]   = { LM75_REG_TOS,   (uint8_t) (tos   >> 8), (uint8_t) (tos   & 0xFFU) };
    uint8_t thyst_b[3] = { LM75_REG_THYST, (uint8_t) (thyst >> 8), (uint8_t) (thyst & 0xFFU) };

    bool ok = lm75_write(conf, sizeof(conf));
    ok = ok && lm75_write(tos_b, sizeof(tos_b));
    ok = ok && lm75_write(thyst_b, sizeof(thyst_b));

    /* Read back Conf and Tos so the configuration can be verified over J-Link. */
    uint8_t rb1 = 0xFFU;
    if (ok && lm75_read_reg(LM75_REG_CONF, &rb1, 1U))
    {
        g_lm75_conf_rb = rb1;
    }
    uint8_t rb2[2] = { 0xFFU, 0xFFU };
    if (ok && lm75_read_reg(LM75_REG_TOS, rb2, 2U))
    {
        g_lm75_tos_rb = (uint16_t) ((rb2[0] << 8) | rb2[1]);
    }
    return ok;
}

/* Read the Temp register and update the debug snapshots. */
static void lm75_read_temperature(void)
{
    uint8_t t[2];
    if (lm75_read_reg(LM75_REG_TEMP, t, 2U))
    {
        uint16_t raw = (uint16_t) ((t[0] << 8) | t[1]);
        g_lm75_temp_raw = raw;
        /* 11-bit left-justified two's complement, 0.125 C/LSB. Scale to 0.1 C:
         * (raw >> 5) * 0.125 = (raw >> 5) * 125 / 1000 -> *1.25 then /10. */
        int16_t counts = (int16_t) ((int16_t) raw >> 5); /* signed, 0.125 C units */
        g_lm75_temp_c10 = (int16_t) ((counts * 125) / 100);
    }
}

/* Debug snapshots of the mirror (readable over J-Link; RAM is reliable). */
volatile uint8_t g_temp_os_in  = 0xFFU;  /* last level read from P409 (Temp_OS) */
volatile uint8_t g_temp_os_out = 0xFFU;  /* last level written to P112           */

/* Inverted-mirror the LM75 OS output (P409) onto Pi_Temp_OS (P112). The LM75 OS is
 * active-low (cool = HIGH, over-temp = LOW), but the real Pi expects Temp_OS
 * active-HIGH (cool = LOW, over-temp = HIGH) -- verified on hardware: with the
 * device cool the straight mirror drove P112 HIGH and the Pi falsely warned. So
 * P112 = !P409. The OS is a clean comparator output with built-in hysteresis, so
 * no debounce is needed. */
static void temp_os_tick(void)
{
    bsp_io_level_t os;
    R_IOPORT_PinRead(&g_ioport_ctrl, TEMP_OS, &os);
    bsp_io_level_t pi = (BSP_IO_LEVEL_HIGH == os) ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH;
    R_IOPORT_PinWrite(&g_ioport_ctrl, PI_TEMP_OS, pi);
    g_temp_os_in  = (uint8_t) os;
    g_temp_os_out = (uint8_t) pi;
}

/* ------------------------------------------------------------------------- *
 * PiSounder -> Sounder forwarding: P101 (from the Raspberry Pi) -> P407 (buzzer).
 *
 * The Pi commands the sounder on PiSounder (P101, LA CH10); we straight-mirror
 * that level onto the Sounder output (P407, drives the buzzer) on the 1 kHz
 * tick. No debounce -- the Pi's command line is clean and added latency on an
 * audible enable is undesirable. Polarity is a straight copy (the Pi defines
 * the active level).
 *
 * NOTE: this forwards a LEVEL/ENABLE -- correct for an active (self-oscillating)
 * buzzer or a simple on/off enable. A 1 kHz poll cannot reproduce an audio-rate
 * tone, so if the Pi instead drives a waveform for a passive buzzer this needs a
 * different scheme (e.g. gate a GPT-generated tone on P407 with the P101 enable).
 * ------------------------------------------------------------------------- */
volatile uint8_t g_sounder = 0xFFU;   /* last level mirrored P101 -> P407 */

static void sounder_tick(void)
{
    bsp_io_level_t s;
    R_IOPORT_PinRead(&g_ioport_ctrl, PI_SOUNDER, &s);
    R_IOPORT_PinWrite(&g_ioport_ctrl, SOUNDER, s);
    g_sounder = (uint8_t) s;
}

/* ------------------------------------------------------------------------- *
 * Signal output enable: re-muxes the three treatment pins between their GPT
 * peripheral function and a plain GPIO output driven LOW. The GPT counters keep
 * running in both states (only the pin mux changes), so the GPT11 1 kHz heartbeat
 * ISR -- and every mirror that rides it -- never stops. signals_set_enabled() is
 * driven only by the power-chain sequencer (power_chain_tick), which gates on the
 * treatment permit = PiEN high AND footswitch pressed. pien_tick just samples
 * PiEN; footswitch/Temp_OS/Sounder mirrors and RLY are independent of the gating.
 * ------------------------------------------------------------------------- */
#define SIG_CFG_GPT_AB  ((uint32_t) IOPORT_CFG_DRIVE_MID | (uint32_t) IOPORT_CFG_PERIPHERAL_PIN \
                         | (uint32_t) IOPORT_PERIPHERAL_GPT1)
#define SIG_CFG_GPT_DAC ((uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_GPT1)
#define SIG_CFG_LOW_AB  ((uint32_t) IOPORT_CFG_DRIVE_MID | (uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT \
                         | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW)
#define SIG_CFG_LOW_DAC ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW)

volatile uint8_t g_pien            = 0U;  /* last PiEN level read          */
volatile uint8_t g_signals_enabled = 0U;  /* 1 = LH/RH/DAC driving, 0 = low */
static bsp_io_level_t g_pien_state = BSP_IO_LEVEL_LOW;

static void signals_set_enabled(bool en)
{
    if (en)
    {
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_00, SIG_CFG_GPT_AB);  /* P400 RH */
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_01, SIG_CFG_GPT_AB);  /* P401 LH */
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_05_PIN_00, SIG_CFG_GPT_DAC); /* P500 DAC */
    }
    else
    {
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_00, SIG_CFG_LOW_AB);
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_01, SIG_CFG_LOW_AB);
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_05_PIN_00, SIG_CFG_LOW_DAC);
    }
    g_signals_enabled = en ? 1U : 0U;
}

static void pien_tick(void)
{
    bsp_io_level_t lvl;
    R_IOPORT_PinRead(&g_ioport_ctrl, PI_EN, &lvl);
    g_pien       = (uint8_t) lvl;
    g_pien_state = lvl;   /* the power-chain sequencer consumes this + the footswitch */
}

/* ------------------------------------------------------------------------- *
 * PiTreatEn (P111) -> treatment mode + RLY (P408).
 * POLARITY (the Pi drives P111 inverted from the first spec, matching its UI):
 *   **P111 HIGH = Bipolar, P111 LOW = Monopolar.**
 * RLY is the electrical INVERSE of P111 (hardware requirement, per the Pi side):
 *   Bipolar (P111 high) -> RLY LOW;  Monopolar (P111 low) -> RLY HIGH.
 * Straight (no debounce) on the 1 kHz tick. Always active (not gated by PiEN).
 * ------------------------------------------------------------------------- */
/* g_treaten is defined earlier (the 1 kHz callback needs it); just g_rly here. */
volatile uint8_t g_rly     = 0U;   /* last RLY output (inverse) */

static void treaten_tick(void)
{
    bsp_io_level_t t;
    R_IOPORT_PinRead(&g_ioport_ctrl, PI_TREAT_EN, &t);
    bsp_io_level_t r = (BSP_IO_LEVEL_HIGH == t) ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH;
    R_IOPORT_PinWrite(&g_ioport_ctrl, RLY, r);             /* RLY = inverse(P111) */
    g_treaten = (BSP_IO_LEVEL_LOW == t) ? 1U : 0U;         /* 1 = Monopolar (P111 LOW) */
    g_rly     = (uint8_t) r;
}

/* ------------------------------------------------------------------------- *
 * Treatment permit + SD/HVDC power-chain sequencer (safety interlock).
 *
 * Treatment (LH/RH + PWM-DAC) is permitted ONLY when PiEN is HIGH AND the
 * footswitch is pressed (debounced g_fs_state LOW) -- PiEN alone is not enough.
 * A permit brings the power chain up in sequence, then enables the outputs:
 *     SD=run -> 100 ms -> HVDC=on -> 100 ms -> signals_set_enabled(true).
 * Dropping the permit (footswitch release or PiEN low) tears it down: signals off
 * immediately, then HVDC=off after 100 ms, then SD=shutdown after 100 ms. A permit
 * lost mid power-up aborts into the same power-down path. Runs on the 1 kHz tick
 * (1 ms/count) so the settles are precise and non-blocking. Safe boot = OFF
 * (SD shutdown, HVDC off, signals GPIO-low).
 *   SD (P102):   LOW = run,  HIGH = shutdown (safe)
 *   HVDC (P014): HIGH = on,  LOW  = off (safe)
 * ------------------------------------------------------------------------- */
#define PS_SETTLE_TICKS  (100U)   /* 100 * 1 ms = 100 ms between sequence steps */

enum { PS_OFF = 0, PS_UP_SD, PS_UP_HVDC, PS_ON, PS_DOWN_HVDC, PS_DOWN_SD };

volatile uint8_t g_treatment_permit = 0U; /* PiEN high AND footswitch pressed   */
volatile uint8_t g_ps_state         = PS_OFF;
volatile uint8_t g_sd               = 1U; /* P102 level: 1=shutdown(high) 0=run(low) */
volatile uint8_t g_hvdc             = 0U; /* P014 level: 1=on(high) 0=off(low)  */
static   uint16_t g_ps_timer        = 0U;

static void sd_set(uint8_t run)   /* run != 0 -> P102 LOW (run) */
{
    R_IOPORT_PinWrite(&g_ioport_ctrl, SD, run ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH);
    g_sd = run ? 0U : 1U;
}

static void hvdc_set(uint8_t on)  /* on != 0 -> P014 HIGH (on) */
{
    R_IOPORT_PinWrite(&g_ioport_ctrl, HVDC, on ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
    g_hvdc = on ? 1U : 0U;
}

static void power_chain_tick(void)
{
    uint8_t permit = ((BSP_IO_LEVEL_HIGH == g_pien_state) &&
                      (BSP_IO_LEVEL_LOW  == g_fs_state)) ? 1U : 0U;
    g_treatment_permit = permit;

    switch (g_ps_state)
    {
        case PS_OFF:
            if (permit) { sd_set(1U); g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_UP_SD; }
            break;

        case PS_UP_SD:
            if (!permit) { g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_DOWN_HVDC; }
            else if (--g_ps_timer == 0U) { hvdc_set(1U); g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_UP_HVDC; }
            break;

        case PS_UP_HVDC:
            if (!permit) { g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_DOWN_HVDC; }
            else if (--g_ps_timer == 0U) { signals_set_enabled(true); g_ps_state = PS_ON; }
            break;

        case PS_ON:
            if (!permit) { signals_set_enabled(false); g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_DOWN_HVDC; }
            break;

        case PS_DOWN_HVDC:   /* signals already off */
            if (--g_ps_timer == 0U) { hvdc_set(0U); g_ps_timer = PS_SETTLE_TICKS; g_ps_state = PS_DOWN_SD; }
            break;

        case PS_DOWN_SD:
            if (--g_ps_timer == 0U) { sd_set(0U); g_ps_state = PS_OFF; }
            break;

        default:
            g_ps_state = PS_OFF;
            break;
    }
}

/* Set both outputs to the same duty (per-mille of full scale); LH at phase 0,
 * RH at phase 180 deg. Capped at PWM_MAX_DUTY_PM so the two pulses never overlap. */
static void pwm_set_duty(uint32_t duty_pm)
{
    if (duty_pm > PWM_MAX_DUTY_PM)
    {
        duty_pm = PWM_MAX_DUTY_PM;
    }
    uint32_t d = PWM_DUTY_COUNTS_PM(duty_pm);

    /* LH (GTIOC6B): pulse [BASE, BASE + d]. */
    R_GPT_DutyCycleSet(&g_pwm_ctrl, PWM_BASE_OFFSET,     GPT_IO_PIN_GTIOCB | GPT_LEADING);
    R_GPT_DutyCycleSet(&g_pwm_ctrl, PWM_BASE_OFFSET + d, GPT_IO_PIN_GTIOCB | GPT_TRAILING);

    /* RH (GTIOC6A): same width, shifted half a period. */
    R_GPT_DutyCycleSet(&g_pwm_ctrl, PWM_BASE_OFFSET + PWM_PHASE_OFFSET,     GPT_IO_PIN_GTIOCA | GPT_LEADING);
    R_GPT_DutyCycleSet(&g_pwm_ctrl, PWM_BASE_OFFSET + PWM_PHASE_OFFSET + d, GPT_IO_PIN_GTIOCA | GPT_TRAILING);
}

/* ------------------------------------------------------------------------- *
 * SCI2 UART debug console: P302 = TXD2, P301 = RXD2 -> TRS3232ECDR -> RS-232.
 *
 * Mirrors the J-Link debug state (the pi_state.sh / temp_watch values) as a
 * periodic ASCII status line at 115200-8N1, so it can be read on a serial
 * terminal via the RS-232 / USB-serial adapter -- no debugger needed. TX-only in
 * practice (RX wired but unused). Output is integer-formatted (no float printf).
 * ------------------------------------------------------------------------- */
#define UART_BAUD            (115200U)

static sci_uart_instance_ctrl_t g_uart_ctrl;
static baud_setting_t           g_uart_baud;   /* filled at runtime by BaudCalculate */
static volatile bool            g_uart_tx_done = true;

void uart_callback(uart_callback_args_t * p_args);

static const sci_uart_extended_cfg_t g_uart_ext =
{
    .clock            = SCI_UART_CLOCK_INT,
    .rx_edge_start    = SCI_UART_START_BIT_FALLING_EDGE,
    .noise_cancel     = SCI_UART_NOISE_CANCELLATION_DISABLE,
    .p_baud_setting   = &g_uart_baud,
    .rx_fifo_trigger  = SCI_UART_RX_FIFO_TRIGGER_MAX,
    .flow_control_pin = (bsp_io_port_pin_t) 0xFFFFU,   /* no flow control */
    .flow_control     = SCI_UART_FLOW_CONTROL_RTS,
    .rs485_setting    = { .enable = SCI_UART_RS485_DISABLE,
                          .polarity = SCI_UART_RS485_DE_POLARITY_HIGH,
                          .de_control_pin = (bsp_io_port_pin_t) 0xFFFFU },
};

static const uart_cfg_t g_uart_cfg =
{
    .channel   = 2,
    .data_bits = UART_DATA_BITS_8,
    .parity    = UART_PARITY_OFF,
    .stop_bits = UART_STOP_BITS_1,
    .rxi_ipl = 12, .rxi_irq = VECTOR_NUMBER_SCI2_RXI,
    .txi_ipl = 12, .txi_irq = VECTOR_NUMBER_SCI2_TXI,
    .tei_ipl = 12, .tei_irq = VECTOR_NUMBER_SCI2_TEI,
    .eri_ipl = 12, .eri_irq = VECTOR_NUMBER_SCI2_ERI,
    .p_transfer_rx = NULL,
    .p_transfer_tx = NULL,
    .p_callback    = uart_callback,
    .p_context     = NULL,
    .p_extend      = &g_uart_ext,
};

void uart_callback(uart_callback_args_t * p_args)
{
    if (UART_EVENT_TX_COMPLETE == p_args->event)
    {
        g_uart_tx_done = true;
    }
}

/* Blocking write: the driver is interrupt-driven, so spin until TX_COMPLETE
 * (with a guard so a misconfig can't hang the main loop forever). */
static void uart_write(const char * s, uint32_t len)
{
    g_uart_tx_done = false;
    if (FSP_SUCCESS != R_SCI_UART_Write(&g_uart_ctrl, (uint8_t const *) s, len))
    {
        g_uart_tx_done = true;
        return;
    }
    for (uint32_t guard = 0U; (!g_uart_tx_done) && (guard < 5000000U); guard++)
    {
        /* wait for the transmit-complete callback */
    }
}

/* Build and send one status line mirroring the J-Link debug globals. */
static void uart_status_line(void)
{
    char buf[224];
    uint32_t pp = g_pipwm_permille;       /* 0..1000 = 0..100.0% */
    uint32_t dp = g_dac_duty / 120U;      /* DAC duty per-mille (120000 cnt = 1000) */
    uint32_t lp = g_lhrh_duty_pm;         /* LH/RH per-mille */
    int16_t  t10 = g_lm75_temp_c10;       /* 0.1 C */
    int      ti = t10 / 10;
    int      tf = t10 % 10; if (tf < 0) { tf = -tf; }

    int n = snprintf(buf, sizeof(buf),
        "PiEN=%u FS=%u PERMIT=%u PS=%u SD=%u HVDC=%u sig=%u mode=%s | "
        "PiPWM=%lu.%lu%% HV=%lumV DAC=%lu.%lu%% LH/RH=%lu.%lu%% RLY=%u | T=%d.%dC SND=%u OS=%u\r\n",
        (unsigned) g_pien, (unsigned) g_fs_state,
        (unsigned) g_treatment_permit, (unsigned) g_ps_state,
        (unsigned) g_sd, (unsigned) g_hvdc,
        (unsigned) g_signals_enabled,
        g_treaten ? "MONO" : "BIPO",
        (unsigned long) (pp / 10U), (unsigned long) (pp % 10U),
        (unsigned long) g_hv_mv,
        (unsigned long) (dp / 10U), (unsigned long) (dp % 10U),
        (unsigned long) (lp / 10U), (unsigned long) (lp % 10U),
        (unsigned) g_rly,
        ti, tf,
        (unsigned) g_sounder, (unsigned) g_temp_os_in);

    if (n > 0)
    {
        uart_write(buf, (uint32_t) ((n < (int) sizeof(buf)) ? n : (int) sizeof(buf) - 1));
    }
}

int main(void)
{
    /* Apply pin muxing (P400/P401 -> GTIOC6, P106 -> output). */
    R_IOPORT_Open(&g_ioport_ctrl, &g_bsp_pin_cfg);

    R_GPT_Open(&g_pwm_ctrl, &g_pwm_cfg);
    pwm_set_duty(PWM_MAX_DUTY_PM);  /* safe 45% (curve at 0 V) before the ISR runs */
    R_GPT_Start(&g_pwm_ctrl);

    /* Footswitch debounce baseline must be set before the 1 kHz ISR starts. */
    footswitch_init();

    /* LM75BD over I2C (IIC ch1, P205/P206): open the bus and program the OS
     * output (comparator mode, active low) and trip points. Mirror P409->P112
     * baseline before the 1 kHz ISR starts. */
    g_lm75_err = (int32_t) R_IIC_MASTER_Open(&g_lm75_ctrl, &g_lm75_cfg);
    if (FSP_SUCCESS == g_lm75_err)
    {
        (void) lm75_configure();
    }
    temp_os_tick();

    /* PiPWM duty measurement on P104 = GTIOC1B (GPT1 input capture). Runs always
     * so the duty is available regardless of PiEN. R_GPT_Enable is REQUIRED here:
     * it programs the clear/capture event sources (GTCSR/GTICASR/GTICBSR) from the
     * extended cfg -- R_GPT_Open/Start alone leave them zero, so without Enable the
     * counter never clears and no edge ever triggers a capture. */
    R_GPT_Open(&g_cap_ctrl, &g_cap_cfg);
    R_GPT_Enable(&g_cap_ctrl);
    R_GPT_Start(&g_cap_ctrl);

    /* PiEN baseline. The power-chain sequencer (power_chain_tick, in the 1 kHz ISR)
     * owns gating from here: treatment stays OFF (safe boot -- SD shutdown, HVDC
     * off, signals GPIO-low) until PiEN is high AND the footswitch is pressed. */
    {
        bsp_io_level_t pien;
        R_IOPORT_PinRead(&g_ioport_ctrl, PI_EN, &pien);
        g_pien_state = pien;
        g_pien       = (uint8_t) pien;
    }

    /* PWM-DAC (GPT11). Its 1 kHz overflow ISR sets the DAC duty from the measured
     * PiPWM duty, runs the footswitch/Temp_OS/Sounder mirrors, and handles PiEN
     * (signal gating) and PiTreatEn -> RLY. */
    R_GPT_Open(&g_dac_ctrl, &g_dac_cfg);
    R_GPT_Start(&g_dac_ctrl);

    /* SCI2 UART debug console on P302(TX)/P301(RX) -> RS-232. Compute the 115200
     * baud divider for the live SCI clock, open, and print a banner. */
    /* bitrate_modulation = false: at 120 MHz PCLKA the non-modulated BGDM setting
     * hits 115200 within ~0.16%, and avoids the per-bit timing dither that a fixed-
     * rate receiver (FTDI) mis-samples as garbage. */
    R_SCI_UART_BaudCalculate(UART_BAUD, false, 5000U, &g_uart_baud);
    R_SCI_UART_Open(&g_uart_ctrl, &g_uart_cfg);
    uart_write("\r\nRA6T1 debug console (SCI2 @ 115200) up\r\n", 41U);

    /* The 1 kHz ISR now drives the LH/RH and PWM-DAC duty from PiPWM + the
     * calibration curve. The main loop blinks the FAULT_LED heartbeat, reads the
     * LM75 temperature ~every 500 ms, and emits a UART status line ~every 250 ms. */
    uint32_t i = 0U;
    uint32_t temp_div = 0U;
    uint32_t uart_div = 0U;
    while (1)
    {
        R_IOPORT_PinWrite(&g_ioport_ctrl, FAULT_LED,
                          (i & 1U) ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
        R_BSP_SoftwareDelay(PWM_STEP_MS, BSP_DELAY_UNITS_MILLISECONDS);
        i++;

        if ((FSP_SUCCESS == g_lm75_err) && (++temp_div >= 50U))
        {
            temp_div = 0U;
            lm75_read_temperature();
        }

        if (++uart_div >= 25U)
        {
            uart_div = 0U;
            uart_status_line();
        }
    }

    return 0;
}
