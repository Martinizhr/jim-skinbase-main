/*
 * Main-board firmware for the custom R7FA6T1AD3CFM board (Skinbase), Rev A
 * transformer sequence (bench/FIRMWARE_REQUIREMENTS_RevA.md revision 2 and
 * bench/REPLIES.md on the branch origin/bench).
 *
 *   RH = P400 = GTIOC6A  (logic analyzer CH14)
 *   LH = P401 = GTIOC6B  (logic analyzer CH15)
 *
 * RH and LH carry the SAME duty cycle, with RH delayed by half a period (180 deg
 * out of phase) -- two interleaved pulses, NOT a complementary pair.
 *
 * Both pins are GTIOC6A/B of the one GPT channel (6), so a single counter drives
 * them. GPT one-shot pulse mode (saw-wave, runs every period) lets each output's
 * rising and falling edge be placed independently:
 *   GTIOCA (RH) pulse = [GTCCRC, GTCCRD],  GTIOCB (LH) pulse = [GTCCRE, GTCCRF].
 * LH is placed at [4, 4+D] and RH at [4+T/2, 4+T/2+D] (T = 240 counts at
 * PCLKD 120 MHz = 500 kHz; T/2 = 120 counts = 180 deg).
 *
 * Duty is capped at 45%: at >= 50% the two same-duty pulses would overlap.
 *
 * WHAT decides when the outputs run is in treat_seq.c (pure logic, tested on the
 * PC). This file reads the pins, calls the sequencer once per 1 ms tick and
 * applies its outputs to the pins and timers.
 */
#include "hal_data.h"
#include "r_gpt.h"
#include "r_iic_master.h"
#include "r_sci_uart.h"
#include "vector_data.h"
#include "treat_seq.h"
#include "drive_wave.h"
#include <stdio.h>
#include <string.h>

#define PWM_CLOCK_HZ          (120000000U)              /* GPT6 counts PCLKD / 1   */
#define PWM_PERIOD_COUNTS    (240U)                    /* 120 MHz / 240 = 500 kHz */
#define PWM_PHASE_OFFSET     (PWM_PERIOD_COUNTS / 2U)  /* 180 deg = 120 counts   */
#define PWM_BASE_OFFSET      (4U)                      /* first LH edge, counts after period start */
#define PWM_STEP_MS          (10U)                     /* main-loop pass time    */

/* Duty in per-mille of full scale (0..1000) -> counts, rounded to nearest. At a
 * 240-count period (500 kHz @ 120 MHz) this resolves ~0.42% steps. */
#define PWM_DUTY_COUNTS_PM(pm) (((PWM_PERIOD_COUNTS * (pm)) + 500U) / 1000U)

static gpt_instance_ctrl_t g_pwm_ctrl;

static const gpt_extended_cfg_t g_pwm_ext =
{
    /* stop_level LOW gives GTIOA/GTIOB = 00011b: output LOW while the counter is
     * stopped and at count start, toggle at each compare match, retained at the
     * period end. That is the configuration of UM figure 22.35, and with the
     * forced buffer transfer in drive_start() the [leading, trailing] window is
     * the HIGH pulse from the very first period (S2).
     * (Up to commit 3ad40f1 this was HIGH: the counter was started once at boot
     * without the forced transfer, which adds one unmatched toggle in the first
     * period, so HIGH was needed to get positive pulses. Do not mix the two.) */
    .gtioca            = { .output_enabled = true, .stop_level = GPT_PIN_LEVEL_LOW },
    .gtiocb            = { .output_enabled = true, .stop_level = GPT_PIN_LEVEL_LOW },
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

#if START_SWEEP_ENABLE
void drive_sweep_cb(timer_callback_args_t * p_args);
#endif

static const timer_cfg_t g_pwm_cfg =
{
    .mode              = TIMER_MODE_ONE_SHOT_PULSE,
    .period_counts     = PWM_PERIOD_COUNTS,
    .duty_cycle_counts = PWM_BASE_OFFSET,    /* placeholder; edges set below */
    .source_div        = TIMER_SOURCE_DIV_1, /* PCLKD / 1 */
    .channel           = 6,
#if START_SWEEP_ENABLE
    /* Period-end interrupt, used only while a swept start is in progress. It must
     * be able to interrupt the 1 ms tick (priority 12), hence priority 2. */
    .cycle_end_ipl     = (2),
    .cycle_end_irq     = VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW,
    .p_callback        = drive_sweep_cb,
#else
    .cycle_end_ipl     = BSP_IRQ_DISABLED,
    .cycle_end_irq     = FSP_INVALID_VECTOR,
    .p_callback        = NULL,
#endif
    .p_context         = NULL,
    .p_extend          = &g_pwm_ext,
};

/* ------------------------------------------------------------------------- *
 * PWM-to-DC output on P500 = GTIOC11A (GPT channel 11), logic analyzer CH0.
 *
 * 1 kHz PWM = the HV-supply control voltage (HV command) after the RC low-pass
 * on the board; 100 % duty = HV_PSU_FULL_MV. The duty is set once per period in
 * the GPT11 cycle-end (overflow) interrupt from the sequencer's slew-limited HV
 * command. That interrupt is also the 1 ms tick for everything else.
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
/* The Pi PWM -> HV command mapping and its ceilings are in treat_seq.h. */
#define PIPWM_STALE_TICKS    (50U)    /* 50 ms with no edge -> Pi PWM invalid (V5) */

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

#define PIPWM_COUNTS_PER_SECOND  (120000000U)   /* GPT1 counts PCLKD / 1 */

volatile uint32_t g_pipwm_bad_periods = 0U;    /* periods outside the frequency window (O5) */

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
        if (seq_pipwm_period_ok(period, PIPWM_COUNTS_PER_SECOND))
        {
            uint32_t high = g_pipwm_high;
            if (high > period)
            {
                high = period;
            }
            g_pipwm_permille = (uint32_t) (((uint64_t) high * 1000U) / period);
            g_pipwm_stale    = 0U;
        }
        else
        {
            /* O5: a period outside the plausible frequency window neither updates
             * the duty nor refreshes the stale timer. If it stays that way for
             * PIPWM_STALE_TICKS the Pi PWM counts as missing (loss of permit). An
             * implausible input therefore never maps to an HV command. */
            g_pipwm_bad_periods++;
        }
    }
    else
    {
        /* other events unused */
    }
}

/* Footswitch, Temp_OS and Sounder mirrors run on the 1 kHz tick, then the
 * sequencer, then its outputs are applied. */
static void footswitch_tick(void);
static void temp_os_tick(void);
static void sounder_tick(void);
static bool fault_inputs(void);
static void outputs_apply(const seq_out_t * o);

static bsp_io_level_t g_fs_state;   /* debounced footswitch level (== P207); LOW = pressed */
static debounce_t     g_fs_db;      /* footswitch debouncer: state true = pressed          */
static debounce_t     g_mode_db;    /* PiTreatEn debouncer: state true = Monopolar asked   */

static seq_t g_seq;                 /* sequencer state; touched only in the tick ISR */

/* Debug snapshots, readable over J-Link and printed on the UART (G1/G2). */
volatile uint8_t  g_pien             = 0U;   /* PiEN level read                       */
volatile uint8_t  g_treaten_in       = 0U;   /* mode asked by PiTreatEn: 1 = Monopolar */
volatile uint8_t  g_treaten          = 0U;   /* mode in use = relay position: 1 = Monopolar */
volatile uint8_t  g_rly              = 0U;   /* RLY pin level (HIGH = Monopolar)      */
volatile uint8_t  g_fault            = 0U;   /* a fault input is active               */
volatile uint8_t  g_treatment_permit = 0U;   /* all start conditions met              */
volatile uint8_t  g_armed            = 0U;   /* footswitch seen released since reset/fault */
volatile uint8_t  g_seq_state        = SEQ_LOCKOUT;   /* seq_state_t                  */
volatile uint8_t  g_stop_reason      = SEQ_STOP_BOOT; /* seq_stop_t of the last stop  */
volatile uint32_t g_lockout_ms       = T_RESTART_LOCKOUT_MS; /* restart lockout left  */
volatile uint8_t  g_sd               = 1U;   /* P102 level: 1 = shutdown (high), 0 = run */
volatile uint8_t  g_hvdc             = 0U;   /* P014 level: 1 = on (high)             */
volatile uint8_t  g_drive_on         = 0U;   /* LH/RH pulses running                  */
volatile uint32_t g_hv_ceiling_mv    = 0U;   /* HV ceiling of the mode in use (mV)    */
volatile uint32_t g_hv_target_mv     = 0U;   /* HV command asked for by the Pi (mV)   */
volatile uint32_t g_hv_mv            = 0U;   /* HV command applied, after the slew limiter (mV) */
volatile uint32_t g_lhrh_duty_pm     = 0U;   /* LH/RH duty selected (per-mille)       */

/* Fires once per 1 kHz period: samples the inputs, runs the sequencer one step
 * and applies its outputs. */
void pwm_dac_overflow_cb(timer_callback_args_t * p_args)
{
    (void) p_args;

    /* Pi PWM staleness: no rising edge for PIPWM_STALE_TICKS ms -> invalid. The
     * sequencer treats that as loss of permit (V5), not just "target 0". */
    bool pipwm_valid = (g_pipwm_stale < PIPWM_STALE_TICKS);
    if (pipwm_valid)
    {
        g_pipwm_stale++;
    }
    else
    {
        g_pipwm_permille = 0U;
    }

    footswitch_tick();
    temp_os_tick();
    sounder_tick();

    bsp_io_level_t pien;
    bsp_io_level_t treat;
    R_IOPORT_PinRead(&g_ioport_ctrl, PI_EN, &pien);
    R_IOPORT_PinRead(&g_ioport_ctrl, PI_TREAT_EN, &treat);

    /* O9: PiTreatEn is debounced (20 ms both ways) so that a glitch on the line
     * cannot cause a stop with lockout. Pi-inverted: P111 LOW = Monopolar. */
    bool mode_mono = debounce_step(&g_mode_db, BSP_IO_LEVEL_LOW == treat, MODE_DEBOUNCE_MS, MODE_DEBOUNCE_MS);

    seq_in_t in =
    {
        .pien           = (BSP_IO_LEVEL_HIGH == pien),
        .fs_pressed     = (BSP_IO_LEVEL_LOW == g_fs_state),
        .pipwm_valid    = pipwm_valid,
        .pipwm_permille = g_pipwm_permille,
        .mode_mono      = mode_mono,
        .fault          = fault_inputs(),
    };

    const seq_out_t * o = seq_tick(&g_seq, &in);
    outputs_apply(o);

    g_pien             = (uint8_t) pien;
    g_treaten_in       = in.mode_mono ? 1U : 0U;
    g_treaten          = o->mode_mono ? 1U : 0U;
    g_fault            = in.fault ? 1U : 0U;
    g_treatment_permit = o->permit ? 1U : 0U;
    g_armed            = o->armed ? 1U : 0U;
    g_seq_state        = (uint8_t) o->state;
    g_stop_reason      = (uint8_t) o->last_stop;
    g_lockout_ms       = o->lockout_ms;
    g_hv_ceiling_mv    = o->hv_ceiling_mv;
    g_hv_target_mv     = o->hv_target_mv;
    g_hv_mv            = o->hv_applied_mv;
    g_lhrh_duty_pm     = o->lhrh_duty_pm;
}

/* ------------------------------------------------------------------------- *
 * Footswitch -> Pi forwarding with debounce: P410 (low = depressed) -> P207.
 *
 * Polled and debounced inside the 1 kHz tick, so no separate timer or external
 * interrupt is needed. The debounce is asymmetric (bench reply O4): a PRESS is
 * accepted after FS_PRESS_DEBOUNCE_MS (20 ms, rejects contact bounce), a RELEASE
 * already after FS_RELEASE_DEBOUNCE_MS (3 ms, against single-sample noise only),
 * because the release is what stops treatment. The same debounced state feeds
 * the sequencer and the Pi_Footswitch mirror (straight polarity: pressed ->
 * P207 low), so the Pi now also sees a release 17 ms earlier than before.
 * ------------------------------------------------------------------------- */

/* Establish the initial debounced state from the live pin. Call before the
 * 1 kHz ISR starts running. */
static void footswitch_init(void)
{
    R_IOPORT_PinRead(&g_ioport_ctrl, FOOTSWITCH, &g_fs_state);
    R_IOPORT_PinWrite(&g_ioport_ctrl, PI_FOOTSWITCH, g_fs_state);
    debounce_init(&g_fs_db, BSP_IO_LEVEL_LOW == g_fs_state);
}

static void footswitch_tick(void)
{
    bsp_io_level_t raw;
    R_IOPORT_PinRead(&g_ioport_ctrl, FOOTSWITCH, &raw);

    bool           pressed = debounce_step(&g_fs_db, BSP_IO_LEVEL_LOW == raw,
                                           FS_PRESS_DEBOUNCE_MS, FS_RELEASE_DEBOUNCE_MS);
    bsp_io_level_t level   = pressed ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH;
    if (level != g_fs_state)
    {
        g_fs_state = level;
        R_IOPORT_PinWrite(&g_ioport_ctrl, PI_FOOTSWITCH, level);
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
 * Applying the sequencer outputs to the hardware.
 *
 * Everything in this section runs only in the 1 kHz tick ISR (and nothing else
 * touches these pins or GPT6 after boot), so no two contexts write the pin
 * function registers at once.
 *
 * P400/P401/P500 are switched between their GPT function and a plain output
 * driven LOW. They boot as plain LOW (pin_data.c).
 * ------------------------------------------------------------------------- */
#define SIG_CFG_GPT_AB  ((uint32_t) IOPORT_CFG_DRIVE_MID | (uint32_t) IOPORT_CFG_PERIPHERAL_PIN \
                         | (uint32_t) IOPORT_PERIPHERAL_GPT1)
#define SIG_CFG_GPT_DAC ((uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_GPT1)
#define SIG_CFG_LOW_AB  ((uint32_t) IOPORT_CFG_DRIVE_MID | (uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT \
                         | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW)
#define SIG_CFG_LOW_DAC ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW)

/* GPT6 compare registers by index in R_GPT0_Type::GTCCR[] (same order as r_gpt.c). */
#define GTCCR_C  (2U)   /* RH leading edge buffer  */
#define GTCCR_E  (3U)   /* LH leading edge buffer  */
#define GTCCR_D  (4U)   /* RH trailing edge buffer */
#define GTCCR_F  (5U)   /* LH trailing edge buffer */

/* A duty change while running is written only while the counter is in the first
 * half of the period, so both trailing-edge buffers are taken over at the same
 * period end (S2). */
#define PWM_SYNC_WINDOW_COUNTS  (PWM_PERIOD_COUNTS / 2U)
#define PWM_SYNC_WAIT_LIMIT     (2000U)   /* loop bound; one period is ~240 CPU cycles */

static bool     g_hw_drive_on = false;
static bool     g_hw_dac_on   = false;
static uint32_t g_hw_duty_pm  = 0U;

volatile uint32_t g_drive_period = PWM_PERIOD_COUNTS;  /* LH/RH period now, in counts (240 = 500 kHz) */

/* Pulse width in counts for a duty at the normal 500 kHz period. */
static uint32_t duty_width(uint32_t duty_pm)
{
    if (duty_pm > LHRH_MAX_DUTY_PM)
    {
        duty_pm = LHRH_MAX_DUTY_PM;       /* D3: the two pulses must never overlap */
    }
    return PWM_DUTY_COUNTS_PM(duty_pm);
}

#if START_SWEEP_ENABLE

/* ------------------------------------------------------------------------- *
 * Swept-frequency start (bench notes 3 and 4; monopolar only; build switch
 * START_SWEEP_ENABLE, default off). The drive starts at START_SWEEP_START_HZ (600 kHz) and the
 * period grows one count at a time to the normal 240 counts within
 * START_SWEEP_MS, with the dead time between the two pulses kept constant.
 *
 * Period (GTPBR) and edge values (GTCCRC/D/F) are all buffered and taken over by
 * the timer at the same period end, so writing them within one period changes
 * frequency, both widths and the half-period offset together (Q14). The writes
 * are done in GPT6's own period-end interrupt, which the timer raises on every
 * START_SWEEP_IRQ_PERIODS-th period only; it is enabled in the NVIC only while a
 * sweep runs. The arithmetic is in drive_wave.c (tested on the PC).
 * ------------------------------------------------------------------------- */
#define SWEEP_TOTAL_COUNTS  (START_SWEEP_MS * (PWM_CLOCK_HZ / 1000U))

_Static_assert(T_DRIVE_BEFORE_HV_MS >= START_SWEEP_MS, "the sweep must end before the HV ramp starts (bench note 4)");

static volatile bool g_sweep_active  = false;
static uint32_t      g_sweep_period  = PWM_PERIOD_COUNTS;   /* touched by the sweep ISR, and by  */
static uint32_t      g_sweep_elapsed = 0U;                  /* drive_start/stop with its IRQ off */
static uint32_t      g_sweep_dead    = 0U;

volatile uint32_t g_sweep_starts = 0U;   /* swept starts begun                         */
volatile uint32_t g_sweep_done   = 0U;   /* swept starts that reached 500 kHz          */
volatile uint32_t g_sweep_late   = 0U;   /* steps that waited for the period end before writing */
volatile uint32_t g_sweep_entry_max = 0U; /* latest point in a period (counts) at which the handler arrived */

/* Counts kept clear before a period end: the four register writes take about 20
 * CPU cycles (1 count = 1 cycle at 120 MHz). */
#define SWEEP_WRITE_MARGIN  (48U)

void drive_sweep_cb(timer_callback_args_t * p_args)
{
    (void) p_args;
    if (!g_sweep_active)
    {
        return;
    }

    R_GPT0_Type * r = g_pwm_ctrl.p_reg;

    g_sweep_elapsed += START_SWEEP_IRQ_PERIODS * g_sweep_period;
    uint32_t target = sweep_period_at(g_sweep_elapsed, sweep_start_period(PWM_CLOCK_HZ),
                                      PWM_PERIOD_COUNTS, SWEEP_TOTAL_COUNTS);

    if (target > g_sweep_period)
    {
        /* One count per step. The four values are computed first and then written
         * back to back, and all four must land inside ONE timer period, because
         * the timer takes them over together at the period end. The interrupt
         * arrives well into its period (the FSP handler alone costs more than half
         * of one), so: if the period is about to end, let it end and write right
         * after the wrap. The wait is shorter than SWEEP_WRITE_MARGIN counts. */
        drive_edges_t e;
        uint32_t      period = g_sweep_period + 1U;
        drive_edges(period, sweep_width(period, g_sweep_dead), PWM_BASE_OFFSET, &e);

        uint32_t cnt = r->GTCNT;
        if (cnt > g_sweep_entry_max)
        {
            g_sweep_entry_max = cnt;
        }
        if (cnt >= (g_sweep_period - SWEEP_WRITE_MARGIN))
        {
            g_sweep_late++;
            while (r->GTCNT >= cnt)
            {
                /* until the counter has wrapped */
            }
        }

        r->GTPBR          = e.period - 1U;
        r->GTCCR[GTCCR_C] = e.rh_lead;
        r->GTCCR[GTCCR_D] = e.rh_trail;
        r->GTCCR[GTCCR_F] = e.lh_trail;          /* lh_lead (GTCCRE) never changes */

        g_sweep_period = period;
        g_drive_period = period;
    }

    if (g_sweep_period >= PWM_PERIOD_COUNTS)
    {
        g_sweep_active = false;                  /* 500 kHz reached: normal operation */
        NVIC_DisableIRQ(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
        g_sweep_done++;
    }
}

#endif /* START_SWEEP_ENABLE */

/* S2 start: counter stopped and at 0, all four edges loaded and forced into the
 * working registers (UM figure 22.36), pins connected while the timer output is
 * still LOW, then the counter is started. The first LH pulse begins
 * PWM_BASE_OFFSET counts later and is complete; RH follows half a period on.
 * With the swept start enabled, a monopolar start loads the sweep's start period and
 * its edges instead and arms the sweep. */
static void drive_start(uint32_t duty_pm, bool mode_mono)
{
    R_GPT0_Type * r = g_pwm_ctrl.p_reg;
    drive_edges_t e;

    drive_edges(PWM_PERIOD_COUNTS, duty_width(duty_pm), PWM_BASE_OFFSET, &e);

    R_GPT_Stop(&g_pwm_ctrl);
    R_GPT_Reset(&g_pwm_ctrl);                              /* GTCNT = 0 */

#if START_SWEEP_ENABLE
    bool sweep = mode_mono;
    if (sweep)
    {
        g_sweep_dead    = sweep_dead_counts(PWM_PERIOD_COUNTS, duty_width(duty_pm));
        g_sweep_period  = sweep_start_period(PWM_CLOCK_HZ);
        g_sweep_elapsed = 0U;
        drive_edges(g_sweep_period, sweep_width(g_sweep_period, g_sweep_dead), PWM_BASE_OFFSET, &e);
    }
    r->GTPR  = e.period - 1U;                              /* period and its buffer, timer stopped */
    r->GTPBR = e.period - 1U;
#else
    (void) mode_mono;
#endif
    g_drive_period = e.period;

    r->GTCCR[GTCCR_E] = e.lh_lead;                         /* LH [lead, trail]            */
    r->GTCCR[GTCCR_F] = e.lh_trail;
    r->GTCCR[GTCCR_C] = e.rh_lead;                         /* RH the same, 180 deg later  */
    r->GTCCR[GTCCR_D] = e.rh_trail;
    r->GTBER |= R_GPT0_GTBER_CCRSWT_Msk;                   /* forced buffer transfer      */

    R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_01, SIG_CFG_GPT_AB);  /* P401 LH */
    R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_00, SIG_CFG_GPT_AB);  /* P400 RH */

#if START_SWEEP_ENABLE
    if (sweep)
    {
        g_sweep_active = true;
        g_sweep_starts++;
        R_BSP_IrqStatusClear(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
        NVIC_ClearPendingIRQ(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
        NVIC_EnableIRQ(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
    }
#endif

    R_GPT_Start(&g_pwm_ctrl);

    g_hw_duty_pm  = duty_pm;
    g_hw_drive_on = true;
}

/* S4 stop: pins to plain LOW first (immediate), then the counter is stopped. A
 * sweep in progress is abandoned. */
static void drive_stop(void)
{
#if START_SWEEP_ENABLE
    NVIC_DisableIRQ(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
    g_sweep_active = false;
#endif
    R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_00, SIG_CFG_LOW_AB);
    R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_04_PIN_01, SIG_CFG_LOW_AB);
    R_GPT_Stop(&g_pwm_ctrl);
    g_hw_drive_on = false;
}

/* S2 duty change while running (bipolar only; the monopolar duty is constant,
 * and the swept start is monopolar only, so the two never meet). */
static void drive_set_duty(uint32_t duty_pm)
{
    R_GPT0_Type * r = g_pwm_ctrl.p_reg;
    drive_edges_t e;

#if START_SWEEP_ENABLE
    if (g_sweep_active)
    {
        return;                                            /* the sweep owns the registers */
    }
#endif
    drive_edges(PWM_PERIOD_COUNTS, duty_width(duty_pm), PWM_BASE_OFFSET, &e);

    for (uint32_t guard = 0U; (r->GTCNT >= PWM_SYNC_WINDOW_COUNTS) && (guard < PWM_SYNC_WAIT_LIMIT); guard++)
    {
        /* wait for the start of a period */
    }
    r->GTCCR[GTCCR_F] = e.lh_trail;
    r->GTCCR[GTCCR_D] = e.rh_trail;

    g_hw_duty_pm = duty_pm;
}

/* ------------------------------------------------------------------------- *
 * Fault inputs (S6, S8).
 *
 * S8: OV_LATCH_PIN is reserved for a future hardware over-voltage latch on the
 * RF board. P105 (LQFP-64 pin 43) is proposed because it is free and carries
 * IRQ0 and GTETRGA, so the latch could later also shut LH/RH off in hardware
 * through the POEG. The active level is not defined yet. With OV_LATCH_ENABLE 0
 * the pin is neither configured nor read (it stays a high-impedance input, its
 * reset state) and no fault is ever reported. To enable: confirm the pin and the
 * level with the hardware, add the pin as an input in pin_data.c, set the switch
 * to 1.
 * ------------------------------------------------------------------------- */
#define OV_LATCH_PIN           (BSP_IO_PORT_01_PIN_05)   /* P105 -- proposal, not wired */
#define OV_LATCH_ACTIVE_LEVEL  (BSP_IO_LEVEL_HIGH)       /* to be defined              */
#define OV_LATCH_ENABLE        (0)

static bool fault_inputs(void)
{
#if OV_LATCH_ENABLE
    bsp_io_level_t ov;
    R_IOPORT_PinRead(&g_ioport_ctrl, OV_LATCH_PIN, &ov);
    return (OV_LATCH_ACTIVE_LEVEL == ov);
#else
    return false;
#endif
}

/* Apply one tick's outputs. Everything that switches off is done first, so a
 * stop (S4) takes the drive, the HV command and HVDC down within microseconds
 * of each other; then the levels; then whatever switches on. */
static void outputs_apply(const seq_out_t * o)
{
    if ((!o->drive_on) && g_hw_drive_on)
    {
        drive_stop();
    }
    if ((!o->hvdc_on) && g_hw_dac_on)
    {
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_05_PIN_00, SIG_CFG_LOW_DAC);   /* P500 low */
        g_hw_dac_on = false;
    }

    /* PWM-DAC duty = the applied HV command as a fraction of full scale. */
    g_dac_duty = (uint32_t) (((uint64_t) o->hv_applied_mv * DAC_PERIOD_COUNTS) / HV_PSU_FULL_MV);
    R_GPT_DutyCycleSet(&g_dac_ctrl, g_dac_duty, GPT_IO_PIN_GTIOCA);

    /* HVDC (P014): HIGH = on.  SD (P102): LOW = run, HIGH = shutdown. */
    R_IOPORT_PinWrite(&g_ioport_ctrl, HVDC, o->hvdc_on ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
    R_IOPORT_PinWrite(&g_ioport_ctrl, SD,   o->sd_run  ? BSP_IO_LEVEL_LOW  : BSP_IO_LEVEL_HIGH);
    g_hvdc = o->hvdc_on ? 1U : 0U;
    g_sd   = o->sd_run  ? 0U : 1U;

    /* RLY (P408): HIGH = Monopolar, LOW = Bipolar (the electrical inverse of
     * PiTreatEn). The sequencer changes mode_mono only with everything off (S3). */
    R_IOPORT_PinWrite(&g_ioport_ctrl, RLY, o->mode_mono ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
    g_rly = o->mode_mono ? 1U : 0U;

    if (o->drive_on && (!g_hw_drive_on))
    {
        drive_start(o->lhrh_duty_pm, o->mode_mono);
    }
    else if (o->drive_on && (o->lhrh_duty_pm != g_hw_duty_pm))
    {
        drive_set_duty(o->lhrh_duty_pm);
    }
    else
    {
        /* drive unchanged */
    }
    if (o->hvdc_on && (!g_hw_dac_on))
    {
        /* The duty written above is still 0 in this tick: the ramp starts next tick. */
        R_IOPORT_PinCfg(&g_ioport_ctrl, BSP_IO_PORT_05_PIN_00, SIG_CFG_GPT_DAC);   /* P500 = GTIOC11A */
        g_hw_dac_on = true;
    }

    g_drive_on = g_hw_drive_on ? 1U : 0U;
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

/* Build and send one status line mirroring the J-Link debug globals (G1). */
static void uart_status_line(void)
{
    static char buf[352];   /* static: the main stack is only 1 KB */
    uint32_t pp = g_pipwm_permille;       /* 0..1000 = 0..100.0% */
    uint32_t dp = g_dac_duty / 120U;      /* DAC duty per-mille (120000 cnt = 1000) */
    uint32_t lp = g_lhrh_duty_pm;         /* LH/RH per-mille */
    int16_t  t10 = g_lm75_temp_c10;       /* 0.1 C */
    int      ti = t10 / 10;
    int      tf = t10 % 10; if (tf < 0) { tf = -tf; }

    int n = snprintf(buf, sizeof(buf),
        "PiEN=%u FS=%u PERMIT=%u ARM=%u SEQ=%s STOP=%s LOCK=%lums SD=%u HVDC=%u drv=%u mode=%s | "
        "PiPWM=%lu.%lu%% CEIL=%lumV HVt=%lumV HV=%lumV DAC=%lu.%lu%% LH/RH=%lu.%lu%% PER=%lu RLY=%u | "
        "T=%d.%dC SND=%u OS=%u\r\n",
        (unsigned) g_pien, (unsigned) g_fs_state,
        (unsigned) g_treatment_permit, (unsigned) g_armed,
        seq_state_name((seq_state_t) g_seq_state), seq_stop_name((seq_stop_t) g_stop_reason),
        (unsigned long) g_lockout_ms,
        (unsigned) g_sd, (unsigned) g_hvdc, (unsigned) g_drive_on,
        g_treaten ? "MONO" : "BIPO",
        (unsigned long) (pp / 10U), (unsigned long) (pp % 10U),
        (unsigned long) g_hv_ceiling_mv, (unsigned long) g_hv_target_mv, (unsigned long) g_hv_mv,
        (unsigned long) (dp / 10U), (unsigned long) (dp % 10U),
        (unsigned long) (lp / 10U), (unsigned long) (lp % 10U),
        (unsigned long) g_drive_period,
        (unsigned) g_rly,
        ti, tf,
        (unsigned) g_sounder, (unsigned) g_temp_os_in);

    if (n > 0)
    {
        uart_write(buf, (uint32_t) ((n < (int) sizeof(buf)) ? n : (int) sizeof(buf) - 1));
    }
}

#ifndef BUILD_GIT
 #define BUILD_GIT "unknown"   /* set by tools/git_rev.py */
#endif

/* Boot banner: which HV ceiling this build has (V3) and the sequence constants. */
static void uart_boot_banner(void)
{
    static char buf[448];   /* static: the main stack is only 1 KB */
    int n = snprintf(buf, sizeof(buf),
        "\r\nRA6T1 debug console (SCI2 @ 115200) up\r\n"
        "Rev A sequence: monopolar HV ceiling %lumV (%s), bipolar %lumV, "
        "mono duty %u.%u%%, slew %ums full scale, drive-before-HV %ums, pause %ums, "
        "swept start %s\r\n"
        "Build: git %s, HV_MONO_FULL_CEILING=%u START_SWEEP_ENABLE=%u "
        "START_SWEEP_START_HZ=%lu START_SWEEP_MS=%u\r\n",
        (unsigned long) MONOPOLAR_HV_ACTIVE_MAX_MV,
        HV_MONO_FULL_CEILING ? "FULL" : "BRING-UP",
        (unsigned long) BIPOLAR_HV_MAX_MV,
        (unsigned) (MONO_LHRH_DUTY_PM / 10U), (unsigned) (MONO_LHRH_DUTY_PM % 10U),
        (unsigned) HV_SLEW_FULL_SCALE_MS, (unsigned) T_DRIVE_BEFORE_HV_MS,
        (unsigned) T_RESTART_LOCKOUT_MS,
        START_SWEEP_ENABLE ? "ON (mono, sweep to 500 kHz)" : "off",
        BUILD_GIT, (unsigned) HV_MONO_FULL_CEILING, (unsigned) START_SWEEP_ENABLE,
        (unsigned long) START_SWEEP_START_HZ, (unsigned) START_SWEEP_MS);

    if (n > 0)
    {
        uart_write(buf, (uint32_t) ((n < (int) sizeof(buf)) ? n : (int) sizeof(buf) - 1));
    }
}

/* ------------------------------------------------------------------------- *
 * Earliest possible safe levels (S7, bench reply "what the pins do in reset").
 *
 * The FSP start-up calls this hook three times. The first call
 * (BSP_WARM_START_RESET) comes a few instructions after the reset vector, before
 * the clocks and before the C runtime are set up -- milliseconds earlier than
 * main(). There we drive the treatment pins to their safe levels with plain port
 * register writes (no pin-function unlock needed, no variables used):
 *     P500 PWM-DAC low (HV command 0), P014 HVDC low, P102 SD high (shutdown),
 *     P400/P401 RH/LH low.
 * R_IOPORT_Open() in main() later applies the same levels from the pin table.
 * While the reset line itself is held (or the MCU is blank or being flashed)
 * no code runs and the pins float: only resistors on the board decide then.
 * ------------------------------------------------------------------------- */
void R_BSP_WarmStart(bsp_warm_start_event_t event)
{
    if (BSP_WARM_START_RESET == event)
    {
        /* PCNTR1 (32-bit): bits 15..0 = direction (1 = output), bits 31..16 =
         * output level. The 32-bit register is used on purpose: its layout is
         * the same in the manual and in the device header, while the 16-bit
         * PODR/PDR names are described inconsistently. Everything else in these
         * registers is 0 after reset, so whole-register writes are correct here. */
        R_PORT5->PCNTR1 = (1UL << 0);                         /* P500 PWM-DAC: output, low */
        R_PORT0->PCNTR1 = (1UL << 14);                        /* P014 HVDC:    output, low */
        R_PORT4->PCNTR1 = (1UL << 0) | (1UL << 1);            /* P400/P401:    output, low */
        R_PORT1->PCNTR1 = (1UL << (16 + 2)) | (1UL << 2);     /* P102 SD:      output, HIGH */
    }
}

int main(void)
{
    /* Apply the pin table. From here SD = shutdown, HVDC = off and LH/RH/PWM-DAC
     * are plain outputs driven LOW (S7). Before this line the pins float. */
    R_IOPORT_Open(&g_ioport_ctrl, &g_bsp_pin_cfg);

    /* LH/RH timer: configured, NOT started. drive_start() starts it for each
     * treatment and drive_stop() stops it again. */
    R_GPT_Open(&g_pwm_ctrl, &g_pwm_cfg);
#if START_SWEEP_ENABLE
    /* Swept start: the period-end interrupt stays off in the NVIC except during a
     * sweep, and the timer raises it on every 8th period only (interrupt skipping:
     * GTITC.IVTC = 01b counts overflows, IVTT = number of periods skipped). */
    NVIC_DisableIRQ(VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW);
    g_pwm_ctrl.p_reg->GTITC = (1UL << R_GPT0_GTITC_IVTC_Pos)
                              | ((START_SWEEP_IRQ_PERIODS - 1UL) << R_GPT0_GTITC_IVTT_Pos);
#endif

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

    /* Sequencer reset state: everything off, restart lockout running, fresh
     * footswitch press required (S5/S6). The relay starts where PiTreatEn points. */
    {
        bsp_io_level_t treat;
        R_IOPORT_PinRead(&g_ioport_ctrl, PI_TREAT_EN, &treat);
        debounce_init(&g_mode_db, BSP_IO_LEVEL_LOW == treat);
        seq_init(&g_seq, BSP_IO_LEVEL_LOW == treat);
    }

    /* PWM-DAC (GPT11). Its 1 kHz overflow ISR is the tick: mirrors, sequencer,
     * outputs. */
    R_GPT_Open(&g_dac_ctrl, &g_dac_cfg);
    R_GPT_Start(&g_dac_ctrl);

    /* SCI2 UART debug console on P302(TX)/P301(RX) -> RS-232. Compute the 115200
     * baud divider for the live SCI clock, open, and print a banner. */
    /* bitrate_modulation = false: at 120 MHz PCLKA the non-modulated BGDM setting
     * hits 115200 within ~0.16%, and avoids the per-bit timing dither that a fixed-
     * rate receiver (FTDI) mis-samples as garbage. */
    R_SCI_UART_BaudCalculate(UART_BAUD, false, 5000U, &g_uart_baud);
    R_SCI_UART_Open(&g_uart_ctrl, &g_uart_cfg);
    uart_boot_banner();

    /* The 1 kHz ISR owns the treatment outputs. The main loop blinks the FAULT_LED heartbeat, reads the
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
