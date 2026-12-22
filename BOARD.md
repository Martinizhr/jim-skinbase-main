# BOARD.md — custom R7FA6T1AD3CFM board wiring

Physical pin map for the custom board (RA6T1, **LQFP-64** package, part
R7FA6T1AD3CFM#AA0). This tracks what each MCU pin is connected to and how it is
probed. Update this as more of the board is brought up.

MCU facts: Cortex-M4F, 512 KB flash @ 0x0, 64 KB SRAM @ 0x1FFE0000, core clock
**120 MHz** (PLL ×12 ÷2 from the 20 MHz HOCO; PCLKD 120 MHz, PCLKB/FCLK 60 MHz).
See `CLAUDE.md` for build/flash + clock details.

> **Branch `rev-a-transformer` (December 2026): the treatment sequence below is
> new and has NOT been flashed or measured on a board yet.** Logic is tested on the
> PC only (`tools/host_test.sh`). Everything marked "baseline `3ad40f1`" was measured
> in June/July 2026 with the previous firmware. Requirements:
> `bench/FIRMWARE_REQUIREMENTS_RevA.md` + `bench/REPLIES.md` on branch `origin/bench`; answers and open checks:
> `FIRMWARE_ANSWERS.md`. **Do not flash this branch into a main board that is
> connected to the RF driver until LA checks T1 and T2 have passed.**

## Signal connections

| Signal | MCU pin | LQFP-64 pin | Peripheral / function | Logic-analyzer ch | Notes |
|--------|---------|-------------|-----------------------|-------------------|-------|
| Fault light (LED) | P106 | 42 | GPIO output | CH1 | Active-high LED; used as blink/heartbeat |
| **RH** | **P400** | 1 | **GTIOC6A** (GPT ch6) | **CH14** | Phase-shifted PWM, lags LH by 180°; 5 V-tolerant |
| **LH** | **P401** | 2 | **GTIOC6B** (GPT ch6) | **CH15** | Phase-shifted PWM (same duty as RH); 5 V-tolerant |
| **PWM-DAC** | **P500** | 49 | **GTIOC11A** (GPT ch11) | **CH0** | 1 kHz PWM → RC low-pass = HV command; duty = slew-limited HV command; pin is GPT only while HVDC is on, else driven low |
| **Footswitch** | **P410** | 13 | GPIO input (polled, debounced) | (drive via LA PWM1 for test) | **Low = depressed**; **treatment interlock** (must be pressed to run); internal pull-up; 5 V-tolerant |
| **Pi_Footswitch** | **P207** | 21 | GPIO output | **CH13** | To Raspberry Pi; mirrors the footswitch state |
| **I2C SCL** | **P205** | 23 | **SCL1_A** (IIC ch1) | — | LM75BD clock; 100 kHz; 5 V-tolerant (middle drive) |
| **I2C SDA** | **P206** | 22 | **SDA1_A** (IIC ch1) | — | LM75BD data; needs bus pull-ups; 5 V-tolerant |
| **Temp_OS** | **P409** | 14 | GPIO input | — | LM75BD OS (overtemp) open-drain; **active-low**; pull-up; 5 V-tolerant |
| **Pi_Temp_OS** | **P112** | 37 | GPIO output | **CH12** | To Raspberry Pi; **inverted** mirror of Temp_OS (P409), active-high — cool=LOW, over-temp=HIGH |
| **PiSounder** | **P101** | 47 | GPIO input | **CH10** | Sounder command from Raspberry Pi; drive via LA **PWM2** for test |
| **Sounder** | **P407** | 16 | GPIO output | — | Drives the buzzer; mirrors PiSounder (P101); idle low; 5 V-tolerant |
| **PiTreatEn** | **P111** | 36 | GPIO input | **CH8** | Mode from Pi (Pi-inverted): **HIGH = Bipolar, LOW = Monopolar**. RLY = its electrical inverse |
| **PiEN** | **P200** | 27 | GPIO input | **CH9** | Master enable from Pi: **high = Enabled, low = Disabled**. NMI pin (NMI off) |
| **PiPWM** | **P104** | 44 | **GTIOC1B** (GPT ch1) | **CH11** | PWM from Pi; duty measured by GPT1 input capture; not 5 V-tolerant |
| **RLY** | **P408** | 15 | GPIO output | — (no probe) | Relay; **inverse** of PiTreatEn, but it only changes while everything is off (S3); 5 V-tolerant |
| *(reserved)* OV latch | P105 | 43 | GPIO input (IRQ0 / GTETRGA capable) | — | **Proposal, not wired, not read** (`OV_LATCH_ENABLE 0` in `main.c`): future over-voltage latch from the RF board → fault stop |
| **SD** | **P102** | 46 | GPIO output | — | Power-stage shutdown: **LOW=run, HIGH=shutdown** (safe boot HIGH); 3.3 V only |
| **HVDC** | **P014** | 54 | GPIO output | — | HV DC enable: **HIGH=on, LOW=off** (safe boot LOW); analog pin as GPIO, 3.3 V only |
| **Debug TX** | **P302** | 30 | **TXD2** (SCI ch2) | — | Debug console out → TRS3232ECDR → RS-232; 115200-8N1 |
| **Debug RX** | **P301** | 31 | **RXD2** (SCI ch2) | — | Debug console in (wired, unused) |
| SWDIO | P108 | 33 | SWD data (TMS/SWDIO) | — | J-Link debug |
| SWCLK | P300 | 32 | SWD clock (TCK/SWCLK) | — | J-Link debug |
| VTref | VCC | — | 3.3 V | — | J-Link senses target voltage here |

## Logic analyzer — Kingst LA1016

Channel assignments currently in use (see `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md` for capture how-to):

| LA channel | Probes | Signal |
|------------|--------|--------|
| CH0  | P500 | PWM-DAC (GTIOC11A) |
| CH1  | P106 | Fault LED |
| CH2  | P014 | HVDC (found 22 Dec 2026 by signature) |
| CH3  | P102 | SD (found 22 Dec 2026 by signature) |
| CH4  | P410 | Footswitch input, before the debounce (found 22 Dec 2026) |
| CH5  | P302 | Debug UART TX (found 22 Dec 2026; decodes as the status line) |
| CH6, CH7 | ? | constant high on 22 Dec 2026, not identified |
| CH8  | P111 | PiTreatEn (input from Pi) |
| CH9  | P200 | PiEN (input from Pi) |
| CH10 | P101 | PiSounder (input from Pi; drive via PWM2 to test) |
| CH11 | P104 | PiPWM (input from Pi; GTIOC1B) |
| CH12 | P112 | Pi_Temp_OS (output to Pi) |
| CH13 | P207 | Pi_Footswitch (output to Pi) |
| CH14 | P400 | RH (GTIOC6A) |
| CH15 | P401 | LH (GTIOC6B) |

Checked by signature on the joined unit on 22 December 2026: CH0, CH1 and CH8 to CH15
are as listed. CH14 pulses first and CH15 1000 ns later, which does not fit "RH lags
LH" with the labels above; which of the two wires is on which pin is still open.

The footswitch **input** (P410) has no capture channel; for testing, jumper the
LA's **PWM1** output to P410. Drive it as:
- **Released (idle):** PWM1 `enabled=on`, `output_duty_cycle=100` → constant HIGH.
  Keep PWM1 here by default so the footswitch doesn't read depressed all the time.
  (When PWM1 is `enabled=off` it drives P410 **low**, i.e. reads as pressed.)
- **Pressed:** PWM1 `enabled=off` (or a low duty) → P410 low.

Note: a `sigrok-cli` capture reinitializes the device and **stops PWM1**, so you
cannot drive PWM1 and capture at the same time — verify forwarding with a scope,
with the real footswitch while capturing CH13, or by reading P410/P207 over
J-Link (`PIDR 0x40040086` bit10 = P410, `PODR 0x40040040` bit7 = P207).

> History: the RH/LH pair was initially probed on CH6/CH7 by mistake — the
> correct wiring is **RH=CH14, LH=CH15**.

## Functional blocks brought up

- **Fault LED (P106)** — GPIO blink. Validated 5.00 Hz / 50% on the LA. (That was the first blink program. The present main loop toggles it every pass: every 10.5 ms, measured 22 Dec 2026.)
- **Phase-shifted PWM (GPT channel 6 → P400/P401)** — two interleaved pulses
  that share one duty, with RH delayed 180° from LH (NOT complementary):
  - 500 kHz (PCLKD 120 MHz, **240-count** full cycle → ~0.42 % duty resolution).
  - LH (GTIOC6B) pulse at phase 0; RH (GTIOC6A) the same-width pulse half a
    period later (120-count offset).
  - GPT **one-shot pulse mode** (saw-wave) — lets each output's leading/trailing
    edge be placed independently (LH = GTCCRE/F, RH = GTCCRC/D).
  - **Duty:** Monopolar **fixed 40.0 %** (96 counts; `MONO_LHRH_DUTY_PM` in
    `src/treat_seq.h`; 350 = 35.0 % = 84 counts is the fallback with more
    switching margin). Bipolar follows its
    calibration curve (below). **Hard cap 45 %** (`LHRH_MAX_DUTY_PM`): at ≥50 % the
    two pulses overlap; staying below means no dead time needed.
  - **The timer runs only during treatment** (`drive_start()` / `drive_stop()` in
    `main.c`). Start: counter stopped and cleared, four edge values loaded and
    force-transferred, pins switched to the timer while its output is low, counter
    started → the first LH pulse begins 4 counts later with full width, RH half a
    period after it. Stop: pins to plain low, then the counter stops. `stop_level`
    is **LOW** (UM fig. 22.35). A duty change while running (Bipolar only) is
    written in the first half of a period so both outputs change at the same
    period end. **Unverified on hardware.**
  - **Swept-frequency start (default ON since 22 Dec 2026; `-DSTART_SWEEP_ENABLE=0`
    builds the normal start; monopolar only).** Reason: a start at 500 kHz with the HV bus still charged
    overshoots 1.6–2× (and the bus needs ~54 s to decay); on the bench a start at
    600–650 kHz swept down to 500 kHz does not overshoot. With the sweep built in, a
    monopolar start loads period **200 counts (600 kHz, `START_SWEEP_START_HZ`;
    `-DSTART_SWEEP_START_HZ=650000U` gives 185 counts = 648.6 kHz)** and the period
    grows one count at a time to 240 within `START_SWEEP_MS` = 2 ms. The **gap between
    the two pulses stays 24 counts** (the 500 kHz / 40 % value; a bench requirement,
    note 5 — a fixed percentage leaves only ~11 ns switching margin at 650 kHz), so
    the pulse is 76 counts (38 %) at the start and 96 (40 %) at the end; on odd
    periods one gap is 25 counts. Period (`GTPBR`) and edges are written together in GPT6's period-end
    interrupt (NVIC slot 11, priority 2, raised every 8th period via `GTITC`
    interrupt skipping, enabled only during a sweep) and taken over by the timer at
    the same period end. Arithmetic in `src/drive_wave.c`, PC-tested. `PER=` in the
    status line / `g_drive_period` = current period; `g_sweep_starts`, `g_sweep_done`,
    `g_sweep_late` (steps that waited for a period end before writing; about 6 per sweep measured) for J-Link.
    The HV ramp starts 20 ms after the drive, well after the sweep. Bipolar starts
    are unchanged. **Unverified on hardware (check T9).**
- **PWM-to-DC / PWM DAC (GPT channel 11 → P500)** — 1 kHz saw-wave PWM through an
  RC low-pass = the **HV-PSU control voltage / HV command** (DAC 100 % duty =
  `HV_PSU_FULL_MV` = 5 V, an assumption — the filter and the real voltage were never
  measured). Its duty is set each GPT11 overflow (the 1 kHz "tick" ISR, NVIC IRQ0)
  from the sequencer's **slew-limited** HV command. P500 is switched to the timer
  only while HVDC is on; otherwise it is a plain output driven low.
- **HV command + LH/RH duty (PiPWM → DAC + LH/RH duty).** PiPWM maps linearly to
  the HV command (= PWM-DAC level; DAC 100 % = 5 V). Input range, ceiling and duty
  rule are **per treatment mode** (constants in `src/treat_seq.h`, logic in
  `src/treat_seq.c`). The value the Pi asks for is the *target*; the value applied
  to the DAC follows it through a **slew limiter** (`HV_SLEW_FULL_SCALE_MS` = 500 ms
  for 0↔5 V, i.e. 10 mV per ms, up and down, both modes). Read live with
  `tools/pi_state.sh` or the UART line.

  **Bipolar (PiTreatEn HIGH → RLY LOW): PiPWM 50–85 % → HV 0–2.5 V → DAC 0–50 %.**

  | HV-PSU V | PiPWM duty | PWM-DAC duty | LH/RH duty |
  |---------:|-----------:|------------:|-----------:|
  | 0.0–0.9  | 50–62.6 %  | 0–18 %      | 45 %       |
  | 1.0      | 64.0 %     | 20 %        | 42 %       |
  | 1.1      | 65.4 %     | 22 %        | 40 %       |
  | 1.5      | 71.0 %     | 30 %        | 35 %       |
  | 2.0      | 78.0 %     | 40 %        | 30 %       |
  | 2.5      | 85.0 %     | 50 %        | 30 %       |

  **Monopolar (PiTreatEn LOW → RLY HIGH): PiPWM 50–100 % → HV 0 … ceiling,
  LH/RH fixed 40.0 %** (Rev A transformer; the old voltage-dependent table is gone).

  | Build | Monopolar ceiling | PiPWM 100 % gives | About (42.6 V bus per V) |
  |---|---:|---:|---:|
  | **default (bring-up)** | `MONOPOLAR_HV_BRINGUP_MAX_MV` = **700 mV** | DAC 14 % | 30 V bus |
  | `-DHV_MONO_FULL_CEILING=1` | `MONOPOLAR_HV_MAX_MV` = **5000 mV** | DAC 100 % | 213 V bus |

  **The bring-up switch:** a normal build has the 700 mV ceiling. The 5000 mV ceiling
  (Martin's decision of 14 Dec 2026) is built only by adding
  `-DHV_MONO_FULL_CEILING=1` to `build_flags` in `platformio.ini`. The whole Pi range
  is rescaled to the active ceiling (not clipped). **Condition for the full ceiling:**
  40 % duty is bench-measured only up to 150 V of bus; the bench side must measure it
  above 150 V before a full-ceiling build is used. The active ceiling is printed at
  boot (`BRING-UP` / `FULL`) and in every status line (`CEIL=`).

  **Validated on the LA at 120 MHz, baseline `3ad40f1`** (Pi driving, both modes, ~59 % PiPWM):
  Bipolar → LH/RH **45.0 % @ 500.6 kHz**, DAC 12.7 % @ 1 kHz; Monopolar → LH/RH
  **35.0 % @ 500.7 kHz**, DAC 12.5 % @ 1 kHz. The mode tracks the Pi UI (with the
  inverted P111 polarity) and the LH/RH duty steps per the curve; 500 kHz + exact
  duties confirm the 240-count period and ~0.42 % resolution.
- **Footswitch → Pi forwarding (P410 → P207)** — the footswitch input (P410,
  active-low) is polled inside the 1 kHz tick and debounced **asymmetrically**: a
  press is accepted after 20 ms (`FS_PRESS_DEBOUNCE_MS`, rejects bounce), a release
  after 3 ms (`FS_RELEASE_DEBOUNCE_MS`), because the release stops treatment. The
  same debounced state feeds the sequencer and the Pi_Footswitch mirror (P207,
  straight polarity: pressed → low). Baseline `3ad40f1` used 20 ms both ways
  (LA-verified then); the 3 ms release is not yet measured.
- **LM75BD temperature sensor (I2C ch1, P205/P206) + Temp_OS → Pi (P409 → P112).**
  The LM75BD is on **IIC channel 1** (SCL1_A=P205, SDA1_A=P206) at 7-bit address
  **0x48** (A2:A0 all to GND). FSP `r_iic_master` at 100 kHz (interrupt-driven:
  IIC1 RXI/TXI/TEI/ERI = NVIC slots 1–4). At boot the firmware programs the OS
  output (Conf=0x00: **comparator mode, OS active-low, 1-fault queue**) and the
  trip points **Tos=50 °C / Thyst=45 °C** (5 °C hysteresis; change
  `LM75_TOS_DEGC`/`LM75_THYST_DEGC` in `main.c`). Temperature is read every ~500 ms
  from the main loop with a **bounded `lm75_wait`** (an I2C fault can't stall the
  loop). The OS output (open-drain, **active-low** → idle/cool = HIGH) is wired to
  **Temp_OS=P409** and **inverted-mirrored** (no debounce — clean comparator output
  with hysteresis) onto **Pi_Temp_OS=P112** (LA CH12): **P112 = !P409**, so the Pi
  (which expects active-high over-temp — verified on hardware) sees **cool=LOW,
  over-temp=HIGH**. The LM75BD
  needs SDA/SCL bus pull-ups; the OS line needs a pull-up too (the firmware also
  enables the internal pull-up on P409).
- **PiSounder → Sounder forwarding (P101 → P407).** The Raspberry Pi commands the
  buzzer on **PiSounder=P101** (LA CH10); the firmware **straight-mirrors** that
  level onto **Sounder=P407** (drives the buzzer) on the 1 kHz tick — no debounce
  (the command line is clean and latency on an audible enable is undesirable).
  This forwards a **level/enable**, which is correct for the **active
  (self-oscillating) buzzer** on this board. (A 1 kHz poll can't reproduce an
  audio-rate tone, so a *passive* buzzer driven by a Pi waveform would need a
  different scheme — e.g. gate a GPT tone on P407 with the P101 enable.) Test
  without the Pi by jumpering the LA's **PWM2** to P101: `enabled=on,
  output_duty_cycle=100` = DC high = sounder ON; `enabled=off` = low = silent.
  Verified: PWM2 high → `g_sounder`=1, P407 high, **buzzer sounds** (steady tone,
  confirmed by ear); PWM2 off → `g_sounder`=0, P407 low, silent. P101 has no
  internal pull-down, so it must always be driven (Pi or PWM2).
- **Pi master enable + treatment mode (PiEN / PiPWM / PiTreatEn → signals + RLY).**
  Three Pi-driven control lines reshape the front-end:
  - **Treatment permit + start/stop sequence (Rev A; `src/treat_seq.c`).**
    **Permit** = PiEN (P200) HIGH **and** footswitch (P410) pressed (debounced)
    **and** PiPWM present (an edge within 50 ms) **and** no fault **and** "armed"
    (the footswitch has been seen released since the last reset or fault).

    | Step | What happens | Time (constant) |
    |---|---|---|
    | Start a | SD = run (P102 LOW) | on the permit |
    | Start b | wait | `T_SD_SETTLE_MS` = 100 ms |
    | Start c | LH/RH on at the mode's duty, HV command 0, P500 low | |
    | Start d | wait: drive runs before the high voltage | `T_DRIVE_BEFORE_HV_MS` = 20 ms |
    | Start e | HVDC on (P014 HIGH), P500 to the PWM-DAC at 0 % | |
    | Start f | HV command ramps from 0 to the Pi's target, first step 1 ms later | `HV_SLEW_FULL_SCALE_MS` = 500 ms full scale |
    | **Stop** | **same 1 ms tick: LH/RH off, HV command 0 (no ramp), P500 low, HVDC off** | |
    | Stop + 100 ms | SD = shutdown (P102 HIGH) | `T_SD_SETTLE_MS` |
    | Pause | no start until 3000 ms after the stop; a press during it is discarded | `T_RESTART_LOCKOUT_MS` = 3000 ms |

    - **Stop causes** (shown as `STOP=` / `g_stop_reason`): `footswitch`, `PiEN`,
      `PiPWM` (missing/stale — at intensity 0 the Pi sends no PWM, so that is a
      stop), `mode` (PiTreatEn changed while active), `fault`, and `boot`.
    - **Restart pause (`T_RESTART_LOCKOUT_MS`, shown as state `LOCKOUT`):** a
      **minimum pause between treatments, NOT a discharge guarantee.** Bench
      measurement (14 Dec 2026): with the drive off the HV bus decays with a time
      constant of about 54 s (half after 35 s), so after 3 s it is still almost
      full and a restart overshoots 1.6–2× for a few cycles. Do not lengthen the
      constant for that. The pause starts at every stop in which LH/RH had been
      switched on (HVDC is not relied on) and at every MCU reset; a stop in the
      first 100 ms, before the drive was on, starts none.
    - **Fresh press (Martin, 14 Dec 2026):** RF starts only on a footswitch press
      that **begins** when no pause is running. A press during the pause is
      discarded, and after *every* stop (footswitch, PiEN, PiPWM gap, mode change,
      fault) and after a reset, a footswitch that is still held does nothing: it
      must be released and pressed again. RF never starts by itself. (`ARM=1` /
      `g_armed` = the next press will count.)
    - **Input conditioning:** PiTreatEn is debounced 20 ms both ways
      (`MODE_DEBOUNCE_MS`). A PiPWM period outside 50 Hz–20 kHz
      (`PIPWM_FREQ_MIN_HZ`/`MAX_HZ`, provisional and wide until the Pi's real
      frequency is recorded) is ignored; 50 ms of that = PiPWM missing = stop.
      `g_pipwm_bad_periods` counts them.
    - **Mode change (relay):** RLY moves only in the OFF/LOCKOUT states. A PiTreatEn
      change during treatment = stop → SD shutdown → relay switches → pause →
      wait for a fresh press.
    - **Fault input:** the path exists (`fault_inputs()` in `main.c`) but no source
      is enabled. Over-temperature is still only forwarded to the Pi.
    - **Boot:** SD shutdown, HVDC off, LH/RH/P500 plain low, restart pause running. These
      five pins are driven to those levels in `R_BSP_WarmStart(BSP_WARM_START_RESET)`
      (`main.c`), about 45 µs after reset release (estimate: 29–32 µs MCU reset wait
      + ~12 instructions at 2 MHz), i.e. before clock and C start-up; the pin table
      repeats it in `main()`. **While reset is held, the MCU is blank or is being
      flashed, the pins float.** The V1.00 schematic (bench side) shows 10 kΩ
      pull-UPs on P500 and P014, so the HV command may sit at maximum then — open
      bench measurement, see `bench/REPLIES.md`.
    - The GPT11 tick never stops, so the footswitch/Temp_OS/Sounder mirrors keep
      running regardless. Timings above are from the PC test, **not yet LA-measured.**
    - **LA-measured sequence timing of the PREVIOUS sequence, baseline `3ad40f1`** (Kingst LA, real Pi + footswitch, verified
      across 3 release + 2 press cycles, all repeatable to ~1 ms):
      - **Power-UP** (from footswitch press): +20 ms debounce → permit; **+120 ms
        SD=run** → **+220 ms HVDC=on** → **+320 ms signals on**. Order: power stage
        first, RF signals last (note SD also settles ~100 ms after permit, not
        instant).
      - **Power-DOWN** (from footswitch release): +20 ms debounce → **signals OFF
        immediately (~+20 ms)** → **+120 ms HVDC=off** → **+220 ms SD=shutdown**.
        Order: RF signals killed first (fast safety path), power stage last.
      - 20 ms footswitch debounce confirmed on the P207 mirror every cycle;
        ~100 ms settle between each power-chain step as designed.
  - **PiPWM (P104 = GTIOC1B) → HV-PSU voltage → PWM-DAC + LH/RH duty.** GPT1 input
    capture measures the incoming PWM duty continuously and maps it **per treatment
    mode** to the HV-PSU control voltage and the LH/RH calibration curve — see the
    section above. No PiPWM edge for 50 ms → PiPWM invalid → **loss of permit** (stop).
  - **PiTreatEn (P111) → RLY (P408).** RLY is the **inverse** of PiTreatEn
    (Pi-inverted polarity: **HIGH/Bipolar → RLY LOW; LOW/Monopolar → RLY HIGH**).
    It follows PiTreatEn only while everything is off (see mode change above).
  - Verify with `tools/pi_state.sh` (decodes PiEN, footswitch, permit, power-chain
    state, SD/HVDC, mode, PiPWM→HV/DAC/LH-RH, RLY over J-Link) or the SCI2 UART
    console. **No internal pull-down** on P200/P111 — drive them or fit external
    pull-downs. P104/P102/P014 are **not 5 V-tolerant** (3.3 V logic).

- **Debug UART console (SCI ch2 → P302 TXD / P301 RXD → TRS3232ECDR → RS-232).**
  Mirrors the J-Link debug state (the `pi_state.sh` / `temp_watch` values) as a
  periodic **115200-8N1** ASCII status line (~every 250 ms) so it can be read on a
  serial terminal — no debugger needed. TX-only in practice (RX wired, unused).
  Line: `PiEN FS PERMIT ARM SEQ STOP LOCK SD HVDC drv mode | PiPWM% CEIL HVt HV DAC%
  LH/RH% RLY | T SND OS` — `SEQ` = sequencer state (`OFF LOCKOUT SD_SETTLE DRIVE RUN
  STOP_SD`), `STOP` = reason of the last stop, `PER` = LH/RH period in counts (240 = 500 kHz), `LOCK` = restart-pause ms left, `CEIL` = active
  HV ceiling, `HVt` = HV target from the Pi, `HV` = applied (slew-limited) HV command.
  A boot banner prints the ceiling (`BRING-UP`/`FULL`) and the sequence constants.
  Integer-formatted (no float printf). Read it via the RS-232 / USB-serial adapter:
  `stty -F /dev/ttyUSB0 115200 raw -echo && cat /dev/ttyUSB0`. (In a VM the
  USB-serial adapter must be passed through first.) The 60/120 MHz SCI clock is
  handled by `R_SCI_UART_BaudCalculate` at runtime, so the baud is exact.

## Hardware validation (Kingst LA + real Raspberry Pi)

**All of this section is baseline `3ad40f1` (July 2026).** The Bipolar figures still
describe the mapping and duty curve; the Monopolar table (ceiling 3.5 V, duty
35→22 %) no longer applies on `rev-a-transformer`.

End-to-end validation with the **production Raspberry Pi driving the real control
lines** and the Kingst LA on the signal pins. For each app intensity the LA
measured the incoming **PiPWM** duty and the resulting **DAC** (P500), **LH/RH**
(P400/P401, 500 kHz) duties and **HVDC/SD** levels; HV is the firmware's mapped
control voltage (DAC × 5 V). Both modes track their calibration exactly.
*(LH/RH read ~480 kHz only from 24 MHz-sampling quantization; the GPT is exact
500 kHz. PiPWM shows ~±1 % RPi software-PWM jitter, which the firmware's
per-period measurement smooths into a steady DAC.)*

**Bipolar** (PiTreatEn HIGH; PiPWM 50–85 % → HV 0–2.5 V → DAC 0–50 %; LH/RH 45→30 %):

| App intensity | PiPWM | HV (calc) | DAC | LH/RH |
|--------------:|------:|----------:|----:|------:|
| 20 % | 56.9 % | 0.49 V | 9.8 % | 45.0 % |
| 30 % | 59.5 % | 0.68 V | 14.0 % | 45.0 % |
| 40 % | 63.6 % | 0.97 V | 20.0 % | 42.5 % |
| 50 % | 66.7 % | 1.19 V | 24.5 % | 38.8 % |
| 60 % | 70.9 % | 1.49 V | 30.0 % | 35.0 % |
| 70 % | 74.0 % | 1.71 V | 34.2 % | 33.0 % |
| 80 % | 78.0 % | 2.0 V | 40.0 % | 30.0 % |
| 90 % | 81.0 % | 2.21 V | 44.3 % | 30.0 % |
| 100 % | 85.1 % | 2.5 V | 50.0 % | 30.0 % |

**Monopolar** (PiTreatEn LOW; PiPWM 50–100 % → HV 0–3.5 V → DAC 0–70 %; LH/RH 35→22 %):

| App intensity | PiPWM | HV (calc) | DAC | LH/RH |
|--------------:|------:|----------:|----:|------:|
| 0 % | 0 % (no PWM) | 0 V | 0 % | 35.0 % |
| 10 % | 53.8 % | 0.27 V | 5.4 % | 35.0 % |
| 20 % | 58.6 % | 0.60 V | 12.5 % | 35.0 % |
| 30 % | 63.8 % | 0.97 V | 19.6 % | 35.0 % |
| 40 % | 69.0 % | 1.33 V | 26.8 % | 35.0 % |
| 50 % | 73.5 % | 1.65 V | 33.0 % | 33.3 % |
| 60 % | 78.9 % | 2.02 V | 40.5 % | 30.0 % |
| 70 % | 83.9 % | 2.37 V | 47.4 % | 30.0 % |
| 80 % | 89.0 % | 2.73 V | 54.5 % | 30.0 % |
| 90 % | 94.0 % | 3.08 V | 61.5 % | 28.7 % |
| 100 % | 99.0 % | 3.43 V | 68.2 % | 23.1 % |

Observations: the Pi encodes intensity as PiPWM duty across each mode's input
window (Bipolar ≈ 50 %+0.35·I, Monopolar ≈ 50 %+0.5·I; **0 % = no PiPWM**), so
**DAC ≈ I/2** (Bipolar) / **I·0.7** (Monopolar). The PiPWM clamp holds HV/DAC at
their ceilings. **Temp_OS active-high** (P112=!P409) was confirmed against the
real Pi (the straight/active-low mirror falsely tripped the Pi's over-temp
warning; inverting cleared it). Power-chain up/down sequence timing is recorded
in the treatment-permit block above.

## RA6T1 pin facts worth remembering

- GPT GTIOC pins use PSEL `00011b` → FSP `IOPORT_PERIPHERAL_GPT1`.
- IIC (I2C) pins use PSEL `00111b` → FSP `IOPORT_PERIPHERAL_IIC`. SCL1_A/SDA1_A
  (P205/P206) require **middle drive** (`IOPORT_CFG_DRIVE_MID`) per the DS.
- 5 V-tolerant pins include P205, P206, **P400, P401**, P407–P415, P708.
- Other functions multiplexed on the pins we use (for future reference):
  - P400: AGTIO1, GTIOC6A, SCK4, SCL0_A, ADTRG1
  - P401: GTETRGA, GTIOC6B, CTX0, CTS4_RTS4, SDA0_A
  - P106: KR06, AGTOB0, GTIOC8B, SCK8, SSLA3_A
  - P500: AGTOA0, GTIU, GTIOC11A, AN016, IVREF0
  - P410: IRQ5, AGTOB1, GTOVLO, GTIOC9B, RXD0/MISO0, SCK3 (5 V-tolerant)
  - P207: plain GPIO (no peripheral multiplexing)
  - P205: CLKOUT, IRQ1, AGTO1, GTIV, GTIOC4A, TXD4/MOSI4, SCL1_A (IIC ch1)
  - P206: IRQ0, GTIU, RXD4/MISO4, SDA1_A (IIC ch1)
  - P409: IRQ6, GTOWUP, GTIOC10A (used as plain GPIO input for Temp_OS)
  - P112: VCOUT, SCK9, RSPCKB (used as plain GPIO output for Pi_Temp_OS)
  - P101: IRQ1/KR01, AGTEE0, GTETRGB, GTIOC5A, TXD0/MOSI0, SDA1_B (plain GPIO in)
  - P407: AGTIO0, CTS4_RTS4, SDA0_B, ADTRG0 (plain GPIO out; 5 V tolerant)
  - P104: IRQ1/KR04, GTETRGB, GTIOC1B, RXD8/MISO8/SCL8, SSLA1_A (used: GTIOC1B capture)
  - P111: IRQ4, GTIOC3A_A, SCK2/SCK9, RSPCKB_B (used as plain GPIO input)
  - P200: NMI only (used as plain GPIO input; NMI stays disabled)
  - P408: IRQ7, GTOWLO, GTIOC10B, RXD3/MISO3/SCL3, SCL0_B (plain GPIO out; 5 V tolerant)
  - P302: IRQ5, GTOUUP, GTIOC4A, TXD2/MOSI2/SCK2, SSLB3_B (used: TXD2 debug TX)
  - P301: IRQ6, AGTIO0, GTOULO, GTIOC4B, RXD2/MISO2/SCK2, SSLB2_B (used: RXD2 debug RX)
  - P102: KR02, AGTO0, GTOWLO, GTIOC2B_A, CRX0, SCK0, RSPCKA_A, ADTRG0 (used: SD GPIO out; not 5 V tol)
  - P014: AN005/AN105, DA0/IVREF3 (analog pin used as HVDC GPIO out; not 5 V tol)
- SCI (UART/SPI/simple-I2C) pins use PSEL `00100b` (even ch 0/2/4/6/8 →
  `IOPORT_PERIPHERAL_SCI0_2_4_6_8`) or `00101b` (odd ch →
  `IOPORT_PERIPHERAL_SCI1_3_5_7_9`). SCI2 (P301/P302) is the even group.
- **All GPT channels 0–12 are 32-bit** (`BSP_FEATURE_GPT_32BIT_CHANNEL_MASK`), so
  GPT1 input capture at PCLKD/1 (50 ns) measures any PiPWM frequency without a
  prescaler. GPT capture sources are OR-able bitmasks — OR the `_WHILE_GTIOCA_LOW`
  and `_WHILE_GTIOCA_HIGH` variants to capture GTIOCB edges regardless of the
  unconnected GTIOC1A.
- **Reading pin levels over J-Link:** PODR (output data) = port base + 0x02,
  PIDR (input data) = port base + 0x04 (port stride 0x20; PORT0 @ 0x40040000, so
  PORT4 @ 0x40040080). PIDR reads over a *running* J-Link have been unreliable
  here (output ports read back 0). Prefer reading a firmware RAM mirror variable
  (e.g. `g_temp_os_in`/`g_temp_os_out`, `g_lm75_*`) for ground truth.
