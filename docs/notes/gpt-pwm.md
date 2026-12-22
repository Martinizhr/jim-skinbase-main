# Timers: LH/RH (GPT6), PWM-DAC (GPT11), PiPWM capture (GPT1), swept start

Moved unchanged from `CLAUDE.md`.

- **GPT complementary PWM + dead time (P400/P401 = GTIOC6A/B).** Stock `r_gpt`
  gives GTIOCA and GTIOCB the *same* polarity, not complementary. Two ways to get
  a complementary pair: (a) set a custom `gtior_setting` with GTIOCA=`0x09` /
  GTIOCB=`0x06` (inverse) — works in saw-wave `TIMER_MODE_PWM` but has no dead
  time; or (b) **for dead time, use `TIMER_MODE_TRIANGLE_WAVE_SYMMETRIC_PWM`**
  with `p_pwm_cfg` dead-time counts — the GPT's automatic dead-time function only
  exists in triangle-wave / saw-wave-one-shot modes (UM §22.3.4), and the
  hardware then generates the negative (GTIOCB) phase. In that mode: `period_counts
  = half` the full period (counts up+down), GTIOCA high-time = `(GTPR-GTCCRA)/GTPR`
  (so duty looks inverted — compute `GTCCRA = GTPR*(100-pct)/100`), set duty with
  `DutyCycleSet(..., GPT_IO_PIN_GTIOCA)` only (GTCCRB is auto-managed; writing it
  is prohibited). `r_gpt` is added to the `fsp.py` ra6t1 sublibs. GPT clocks off
  PCLKD (= 20 MHz); 500 kHz validated on the LA, confirming PCLKD/HOCO is truly
  20 MHz (independent of the software-delay calibration above).
- **GPT phase-shifted PWM (two same-duty pulses 180° apart — the CURRENT mode).**
  P400/P401 are GTIOC6A/B of one channel, so to phase-shift them independently use
  **`TIMER_MODE_ONE_SHOT_PULSE`** (saw-wave, runs every period, no ISR). It places
  each output's edges independently: GTIOCA(RH) = `[GTCCRC, GTCCRD]`, GTIOCB(LH) =
  `[GTCCRE, GTCCRF]`, set via `R_GPT_DutyCycleSet(ctrl, count, GPT_IO_PIN_GTIOCx |
  GPT_IO_PIN_ONE_SHOT_LEADING_EDGE/TRAILING_EDGE)` (full `period_counts`, not
  halved). LH pulse `[1, 1+D]`, RH pulse `[1+20, 1+20+D]` (20 = half of 40 = 180°);
  both width `D` so equal duty. Keep duty < 50% (capped at 45%) so the two pulses
  never overlap; no dead time needed. Avoid edge values of 0 or ≥period.
  **Polarity gotcha — two recipes, do not mix them.** In one-shot pulse mode the
  buffers move C→A / D→temp at the period end and temp→A at the first compare
  match (UM §22.3.3.2), and the pin just toggles at each match. (1) **Current
  (`rev-a-transformer`):** `stop_level = LOW`, and every start is done with the
  counter stopped: `R_GPT_Reset`, write GTCCRC/D/E/F directly, set
  `GTBER.CCRSWT` (forced transfer, UM fig. 22.36), switch the pins to the GPT,
  `R_GPT_Start` (`drive_start()` in `main.c`). Output is LOW when stopped and the
  `[leading, trailing]` window is the HIGH pulse from the first period. The counter
  is stopped again in `drive_stop()`. **Not yet LA-verified — if the pulses come
  out inverted (65 % high, overlapping) this is where to look.** (2) **Old (up to
  `3ad40f1`, LA-validated):** counter started once at boot via plain
  `R_GPT_DutyCycleSet` ×4 + `R_GPT_Start` with no forced transfer; that leaves one
  unmatched toggle in the first period, so `stop_level = HIGH` was needed to get
  positive pulses, and the timer's idle level was HIGH (hence it was never
  stopped). Compare values written directly are `edge − 1` (the pin moves one
  count after the match; `R_GPT_DutyCycleSet` did that subtraction itself).
- **PiPWM duty measured by GPT1 input capture (P104 = GTIOC1B).** All GPT channels
  0–12 are 32-bit (`BSP_FEATURE_GPT_32BIT_CHANNEL_MASK`), so a free-running GPT1 at
  PCLKD/1 (50 ns) handles any PiPWM frequency. Recipe: `clear_source =
  capture_a_source =` rising, `capture_b_source =` falling → capture A = period,
  capture B = high-time, duty = high/period (computed in the capture-A ISR). The
  `gpt_source_t` capture sources are **OR-able bitmasks** — OR the
  `_WHILE_GTIOCA_LOW | _WHILE_GTIOCA_HIGH` variants so the unconnected GTIOC1A
  doesn't gate the capture. Two new NVIC slots (5/6 = `gpt_capture_a_isr`/`_b_isr`,
  events `EVENT_GPT1_CAPTURE_COMPARE_A/B`). A staleness counter on the 1 kHz tick
  marks PiPWM invalid if no edge arrives for 50 ms; the sequencer treats that as
  loss of permit (a stop), not just duty 0. Note the Pi sends NO PiPWM at intensity 0.
  **`R_GPT_Enable()` is REQUIRED for capture (the bug that cost an afternoon).**
  The clear/start/stop/capture event sources (GTCSR / GTSSR / GTPSR / GTICASR /
  GTICBSR) are written by `R_GPT_Enable()`, NOT by `R_GPT_Open()`. `Open` + `Start`
  alone leave them all zero, so the counter never clears (free-runs to ~2^31) and
  no edge ever triggers a capture — `g_pipwm_period` freezes and duty reads 0.
  GPT6/GPT11 don't need Enable because they use no event sources. Call sequence for
  a capture channel: `R_GPT_Open` → `R_GPT_Enable` → `R_GPT_Start`. Verify on
  target: `GTICASR` (GPT1 @ `0x40078124`) should read the capture-source bits
  (e.g. `0x3000`), not 0; GPT1 `GTCNT` (`0x40078148`) should stay small (clearing
  each period), not free-run.
- **Treatment outputs: who switches what (Rev A).** The sequencer
  (`treat_seq.c`) decides; `outputs_apply()` in `main.c` executes, **only from the
  GPT11 tick ISR**, so no two contexts touch the pin function registers or GPT6.
  P400/P401 are `R_IOPORT_PinCfg`'d between GPT and plain-LOW **and GPT6 is
  started/stopped with them** (see the polarity gotcha above). P500 is GPT only
  while HVDC is on. **GPT11 never stops** — it is the 1 ms tick for the mirrors and
  the sequencer. P400/P401/P500 **boot GPIO-low** (`pin_data.c`), SD boots HIGH
  (shutdown), HVDC LOW; before `R_IOPORT_Open()` all pins float. P200 (NMI pin) /
  P111 have **no internal pull-down** — drive them or fit external pull-downs.
  Changing a time or a ceiling = one constant in `treat_seq.h`; after any change to
  `treat_seq.c` run `tools/host_test.sh`. Renamed debug globals: `g_ps_state` →
  `g_seq_state`, `g_signals_enabled` → `g_drive_on`; new `g_stop_reason`,
  `g_lockout_ms`, `g_hv_target_mv`, `g_hv_ceiling_mv`, `g_armed` (`g_hv_mv` is now
  the *applied*, slew-limited command).
- **Earliest safe pin levels: `R_BSP_WarmStart(BSP_WARM_START_RESET)` in `main.c`.**
  Runs a dozen instructions after the reset vector (before clocks and C init; no
  globals allowed there) and drives P500/P014/P400/P401 low and P102 high through
  the 32-bit `PCNTR1` (bits 15..0 direction, 31..16 level). Use `PCNTR1`, not the
  16-bit `PODR`/`PDR` names: manual and device header describe those
  inconsistently. Strong definition in `main.c` overrides the weak FSP one.
- **Swept-frequency start (default on since 22 Dec 2026, `-DSTART_SWEEP_ENABLE=0` for the normal start; `drive_wave.c/.h`
  + `drive_sweep_cb()` in `main.c`).** Start 600 kHz = 200 counts by default
  (`START_SWEEP_START_HZ`, overridable with `-D…=650000U`); the 24-count gap
  between the pulses must stay constant (bench note 5, never a fixed percentage). **How it works:** Changing GPT6's frequency glitch-free while
  it runs: the period is buffered (`GTPBR`→`GTPR`) and so are the edges
  (`GTCCRC/D/E/F`); **all are taken over at the same period end**, so write them all
  within one period. An interrupt per period is impossible (200–240 CPU cycles), so
  the GPT6 overflow interrupt uses **interrupt skipping**: `GTITC = IVTC 01b | IVTT 7`
  → every 8th period (GPT6 is a GPT32E, which has `GTITC`; plain GPT32 channels
  8–12 do not). FSP only writes `GTITC` when a `p_pwm_cfg` is given, so it is
  written directly after `R_GPT_Open`. The IRQ is **NVIC slot 11** (added to
  `common_data.c` / `vector_data.h` in the variant → `tools/sync_fsp_support.sh
  save` was run), priority 2 (must preempt the 1 ms tick), and is NVIC-enabled only
  while a sweep runs. **The handler arrives late in a period** (the FSP interrupt path alone costs
  more than half of one; a first version that only wrote "in the first half" never
  stepped and stayed at 600 kHz). So it computes first, and if fewer than 48 counts
  are left it spins until the counter wraps, then writes the four registers back to
  back. Scope-verified on 3.3 V (15 Dec 2026): sweep follows the line, ends at 240.
