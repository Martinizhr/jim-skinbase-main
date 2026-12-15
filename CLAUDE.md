# CLAUDE.md — custom RA6T1 board (jim-skinbase)

Guidance for working in this repo. Read this before touching the build, the FSP
variant, or flashing. See `README.md` for the user-facing summary.

## What this is

PlatformIO + Renesas FSP firmware for a **custom board built around the
R7FA6T1AD3CFM#AA0** (RA6T1 group, Cortex-M4F). Current app: blink the **fault
light on P106** (`src/main.c`). It boots directly from the application — there
is **no bootloader**.

**Status:** builds clean, flashes over J-Link. Brought up and LA-validated so far:
P106 fault-LED blink (5.00 Hz/50%), and a **500 kHz PWM pair on GPT ch6 →
P400 (RH) / P401 (LH)**. Current mode: **two same-duty pulses 180° out of phase**
(RH lags LH by half a period), hard cap 45%, no dead time; the timer runs only
during treatment. Earlier it was complementary-with-dead-time — see the GPT gotcha for both
recipes. Also a **PWM-to-DC (PWM DAC) on P500 = GPT ch11 → CH0**: 1 kHz PWM whose
duty is the slew-limited HV command, set each GPT11 overflow (see Pi master-control
below). And
**Footswitch forwarding: P410 (low=pressed) → P207 (Pi_Footswitch, CH13)**,
polled + debounced (press 20 ms, release 3 ms) inside that same 1 kHz GPT11 ISR
(straight mirror). And
**Pi master-control + safety interlock + Rev A start/stop sequence (branch
`rev-a-transformer`, Dec 2026 — NOT yet flashed or LA-verified; see
`FIRMWARE_ANSWERS.md`):** treatment runs only with the **permit** = PiEN (P200)
HIGH AND footswitch (P410) pressed AND PiPWM present AND no fault AND "armed"
(a press that begins after the last stop/reset/fault and after the restart pause). Start: **SD (P102, LOW=run) → 100 ms → LH/RH on,
HV command 0 → 20 ms → HVDC (P014, HIGH=on) → HV command ramps to the Pi's target
(slew 500 ms full scale)**. Stop: **LH/RH, HV command and HVDC off in one 1 ms
tick**, SD shutdown 100 ms later, then a **3 s restart pause** (after every stop
where the drive ran, and after every reset; a minimum pause, NOT a discharge
guarantee — the bus decays with ~54 s; a press during it is discarded). All of that logic is hardware-free in **`src/treat_seq.c`** (constants in
`treat_seq.h`), tested on the PC with **`tools/host_test.sh`** (run it after any change to `treat_seq.c` or `drive_wave.c`); `main.c` only reads
pins and applies outputs. **PiPWM (P104=GTIOC1B, CH11) duty is measured by GPT1
input capture** and mapped **per mode** (PiTreatEn): **Bipolar PiPWM 50–85 % → HV
0–2.5 V**, LH/RH per the bench curve 45 %→30 % (unchanged); **Monopolar PiPWM
50–100 % → 0 … ceiling, LH/RH fixed 40 %** (`MONO_LHRH_DUTY_PM`). **Monopolar
ceiling: a normal build has the 700 mV BRING-UP ceiling; the decided 5000 mV is
built only with `-DHV_MONO_FULL_CEILING=1`** (platformio.ini) — never add that flag
casually (40 % duty is bench-measured only up to 150 V bus). DAC full scale 100 % = 5 V (assumed, unmeasured). **Clock is
now 120 MHz (PLL)** so 500 kHz PWM = 240 counts = ~0.42 % duty steps. And
**PiTreatEn (P111, CH8) → mode + RLY (P408)** — **Pi-inverted polarity: P111
HIGH=Bipolar, LOW=Monopolar** (the Pi drives the line opposite to its UI label);
RLY = electrical inverse of P111 (Bipolar→RLY low, Monopolar→RLY high), **but the
relay only moves while everything is off** (a mode change mid-treatment = stop,
switch, pause, wait for a fresh press). And a
**UART debug console on SCI ch2** (TXD2=P302, RXD2=P301 → TRS3232ECDR → RS-232,
115200-8N1, `r_sci_uart`): a periodic status line (~250 ms) mirroring the J-Link
debug globals, so the state is readable on a serial terminal without a debugger.
Also
an **LM75BD temperature sensor over I2C** (IIC ch1: SCL1_A=P205, SDA1_A=P206,
addr 0x48, 100 kHz, `r_iic_master`): the firmware programs its OS output
(comparator/active-low) + trip points (Tos=50 °C/Thyst=45 °C) and reads temp every
~500 ms (bounded `lm75_wait`); the OS line **Temp_OS=P409 is inverted-mirrored →
P112 (Pi_Temp_OS, CH12)** (P112=!P409, active-high: cool=LOW, over-temp=HIGH — the
real Pi expects active-high, verified on hardware)
on the 1 kHz tick. And **PiSounder forwarding: P101 (sounder cmd from the Pi,
CH10) → P407 (Sounder, buzzer)**, a straight level mirror on that same 1 kHz tick
(active buzzer; LA-verified by ear via PWM2).
Companion docs:
`BOARD.md` (pin map / wiring — keep current),
`README.md` (user-facing summary), `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md` (logic-analyzer how-to),
`docs/` (all datasheets + User's Manuals: RA6T1 DS/UM, LM75B).

Device facts (confirmed from the RA6T1 datasheet Table 1.12 + User's Manual
R01UH0897 Table 14.2):
- Code flash 512 KB @ `0x00000000`
- **SRAM 64 KB @ `0x1FFE0000`** (NOT 0x20000000 — this is the RA6M1-era layout)
- Data flash 8 KB @ `0x40100000`
- Cortex-M4F, 112 vector-table entries (16 core + 96 IRQ)
- HOCO options 16/18/20 MHz; `BSP_CFG_MCU_PART_SERIES = 6`; package FM = LQFP-64

## Build / flash

```
pio run                       # -> .pio/build/custom_ra6t1/firmware.{elf,bin}
pio run -t clean && pio run   # ALWAYS do this after editing a variant/framework
                              # file — header-only changes are otherwise silently
                              # ignored (cached archive). See gotchas.
```

**Flashing: use the manual J-Link recipe below, not `pio run -t upload`.**
The probe is a SEGGER J-Link (SWD). System `JLinkExe` is required (installed at
/usr/bin/JLinkExe). The inline script below is canonical (session copies under
`/tmp/claude-*` are ephemeral). Reliable sequence:

```
JLinkExe -device R7FA6T1AD -if SWD -speed 1000 -NoGui 1 -CommanderScript <script>
# script:
si SWD
speed 1000
connect
halt
loadbin <abs path>/.pio/build/custom_ra6t1/firmware.bin, 0x0
verifybin <abs path>/.pio/build/custom_ra6t1/firmware.bin, 0x0
r
g
qc
```
Expect: `Programming flash ... O.K.` and `Verify successful.`
SWD wiring: **SWDIO→P108, SWCLK→P300, GND, VTref→3V3** (J-Link reports
`VTref=3.3xxV` when wired right).

## Where the board support lives (3 pieces, 2 outside the repo)

1. `boards/custom_ra6t1.json` — in repo. Board def (`ra6t1`, Cortex-M4,
   512K/64K, fsp, jlink, `f_cpu=20000000`).
2. FSP variant **`CUSTOM_RA6T1`** at
   `~/.platformio/packages/framework-renesas-fsp/variants/CUSTOM_RA6T1/`
   — hand-authored equivalent of a Renesas Smart Configurator (RASC) output.
3. Builder patches in `~/.platformio/platforms/renesas-ra/builder/`:
   - `frameworks/fsp.py` — added an `ra6t1` branch (`bsp/mcu/ra6t1` +
     `sublibs_ra6t1 = ["r_ioport", "r_gpt", "r_iic_master"]`, `_RA_CORE=CM4`).
     Add more `r_*` modules here (+ their `fsp_cfg` headers) as peripherals grow.
   - `main.py` — J-Link upload now feeds the `.bin` to `loadbin` (was a `.hex`,
     which is wrong for `loadbin`).

**Items 2 and 3 live in the installed PlatformIO packages** (not where the build
looks them up from), so they are lost on a platform/framework reinstall or on
another machine. They are **snapshotted into `vendor/`** and kept in sync with
`tools/sync_fsp_support.sh`: run `save` after editing any variant/builder file
(then commit), and `restore` (+ `pio run -t clean`) after a clean install or on a
new machine. See `vendor/README.md`. The build still compiles the live
`~/.platformio` copies — `vendor/` is a tracked mirror, not the build input.

## Hard-won lessons / gotchas (don't rediscover these)

- **Framework header changes need a clean rebuild (read this first).** Editing a
  variant header (e.g. `bsp_clock_cfg.h`, `bsp_mcu_family_cfg.h`) does NOT
  trigger recompilation of the cached `libFSPFramework.a` — `pio run` relinks the
  stale archive and your change is silently ignored. Always
  `pio run -t clean && pio run` after editing any variant/framework file. (This
  masked a clock change for a while and sent debugging down the wrong path.)
- **SRAM base is `0x1FFE0000`.** The MINIMA (ra4m1) base used 0x20000000; wrong
  for RA6T1. Set in the variant's `memory_regions.ld`.
- **The Arduino `fsp.ld` drops the OFS registers.** The stock variant linker
  script (copied from MINIMA) does not place `.rom_registers`, because Arduino
  boards keep OFS in a bootloader. For a no-bootloader image you MUST place them
  at absolute 0x400 — done in the variant `fsp.ld` (`. = __ROM_Start + 0x400;
  KEEP(*(.rom_registers*))`). Verify with `xxd -s 0x400 -l 8 firmware.bin`:
  expect OFS0=`ffffffff`, OFS1=`fffdffff` (HOCO field = 20 MHz).
- **Archive-pull trap: symbols only referenced weakly get dropped.** Two FSP
  generated TUs export symbols that nothing references strongly, so the linker
  never pulls them from the static archive and silent-wrong defaults win:
  (1) `bsp_rom_registers.c` → OFS/ID-code dropped; (2) `vector_data.c` →
  `g_vector_table` empty and `g_interrupt_event_link_select` falls back to the
  weak all-zero default in `bsp_irq.c`, so **no interrupt is ever routed to the
  NVIC** (symptom: ISR never fires, e.g. the PWM-DAC duty stuck at 0). Fix for
  both: define them in `tmp_gen_c_files/common_data.c`, which IS linked (main
  references `g_ioport`). When adding an interrupt, add its slot to the
  `g_vector_table` / `g_interrupt_event_link_select` initializers there and the
  `VECTOR_NUMBER_*` macro + ISR prototype in `ra_gen/vector_data.h`, then set the
  driver's `*_irq` to that `VECTOR_NUMBER_*` and `*_ipl` to a priority. Verify it
  linked: `xxd -s 0x40 -l 8 firmware.bin` should show the ISR address, not `FFFF`.
- **Do NOT emit the ID code (OSIS) array.** It links at ~`0x01010018`, which
  makes `objcopy -O binary` pad `firmware.bin` to ~16 MB and breaks flashing
  (`Verify failed @ 0x00080000`). Leave the ID code erased/unlocked. A healthy
  `firmware.bin` is only a few KB.
- **`pio run -t upload` is noisy/unreliable here.** PlatformIO's J-Link script
  uses `-autoconnect` + aggressive halt-after-reset that this RA6T1 rejects
  (`Failed to power up DAP`, `CPU could not be halted`). A plain
  `connect → halt → loadbin` (J-Link NORMAL reset) works. `pio` reports SUCCESS
  even when JLink failed to connect — always check JLink's own output.
- **J-Link speed:** 4000 kHz (default) was flaky; **1000 kHz** is reliable
  (`debug_speed = 1000` in `platformio.ini`).
- **`R_BSP_SoftwareDelay` runs ~25% long with the default settings.** Its delay
  loop actually costs ~5 cycles/iteration here, but FSP assumes
  `BSP_DELAY_LOOP_CYCLES = 4`, so every software delay is ~1.25× too long
  (measured on the logic analyzer: 100 ms request → 125 ms, clock-independent).
  Fixed with `build_flags = -DBSP_DELAY_LOOP_CYCLES=5` in `platformio.ini`
  (re-measured: 99.95 ms, 5.00 Hz). For timing that must be exact/jitter-free,
  use a hardware timer (GPT/AGT) instead of software delay. NOTE: this is a
  delay-loop calibration issue, NOT a clock error — the registers confirm
  HOCO/SystemCoreClock = 20 MHz as configured.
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
- **LA PWM1 and capture are mutually exclusive on the LA1016.** A `sigrok-cli`
  capture reinitializes the device and stops the PWM1/PWM2 generator, so you
  cannot drive an input with PWM1 *and* capture on the same Kingst at once. To
  verify the footswitch forwarding (P410 driven by PWM1 → P207), read P410/P207
  over J-Link (`PIDR 0x40040086` bit10, `PODR 0x40040040` bit7) while PWM1 runs,
  or use the real footswitch while capturing CH13, or a scope. P207 mirrors P410.
- **Footswitch debounce = polling on the 1 kHz tick (not an edge IRQ).** P410 is
  a plain input (pull-up); it's sampled in the GPT11 1 kHz overflow ISR and only
  forwarded to P207 after holding a new level for `FS_DEBOUNCE_TICKS` (20) ms,
  which rejects ms-scale mechanical bounce. An edge interrupt was tried first
  (P410 = IRQ5, `r_icu`, `IOPORT_CFG_IRQ_ENABLE` → PFS.ISEL, both-edge) but
  dropped because the ICU digital filter maxes at ~19 µs — far too short to
  debounce a switch — and polling reuses an existing tick with no extra IRQ. (If
  you ever want the edge IRQ back: r_icu + a vector slot, see git history.)
- **Driving/testing P410 with the LA's PWM1:** PWM1 at `output_duty_cycle=100`
  `enabled=on` = constant HIGH = footswitch released (keep it here by default).
  PWM1 `enabled=off` drives P410 **low** (not hi-Z) = pressed. Duty 0% is glitchy
  on this generator — use `enabled=off` for a clean low. The LA can't capture
  while generating PWM (see LA gotcha), so check forwarding via J-Link: P410 =
  `PIDR 0x40040086` bit10, P207 = `PODR 0x40040040` bit7.
- **GPIO mirrors all ride the 1 kHz GPT11 tick.** Footswitch (P410→P207, with
  20 ms press / 3 ms release debounce), Temp_OS (P409→P112, straight/active-low), and PiSounder (P101→P407,
  straight) are each polled-and-copied inside `pwm_dac_overflow_cb`. This is a
  **level mirror** — fine for on/off enables and for the **active** buzzer on
  P407, but a 1 kHz poll cannot carry an audio-rate **tone**, so a passive buzzer
  driven by a Pi waveform would need a different scheme (gate a GPT tone on P407
  with the P101 enable). Test PiSounder with the LA's **PWM2** like PWM1 for the
  footswitch: `enabled=on, output_duty_cycle=100` = DC high = buzzer ON;
  `enabled=off` = low = silent. Confirm via the `g_sounder` RAM global (1/0) and
  by ear. (P101 has no internal pull-down — keep it driven.)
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
- **Rev A work is an exchange with a bench-side assistant over GitHub.** Its
  requirements, replies and measurements are on branch **`origin/bench`** under
  `bench/` (`FIRMWARE_REQUIREMENTS_RevA.md`, `REPLIES.md`). **`git fetch origin` and
  read them before each session.** We write only on `rev-a-transformer` (answers in
  `FIRMWARE_ANSWERS.md`, LA exports under `verification/`), push after each step,
  never commit to `main` or `bench`, never merge. Never flash a board that is
  connected to the RF driver / HV supply; T1+T2 on the LA come first.
- **Earliest safe pin levels: `R_BSP_WarmStart(BSP_WARM_START_RESET)` in `main.c`.**
  Runs a dozen instructions after the reset vector (before clocks and C init; no
  globals allowed there) and drives P500/P014/P400/P401 low and P102 high through
  the 32-bit `PCNTR1` (bits 15..0 direction, 31..16 level). Use `PCNTR1`, not the
  16-bit `PODR`/`PDR` names: manual and device header describe those
  inconsistently. Strong definition in `main.c` overrides the weak FSP one.
- **Swept-frequency start (`-DSTART_SWEEP_ENABLE=1`, default off; `drive_wave.c/.h`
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
- **Main stack is only 1 KB (`BSP_CFG_STACK_MAIN_BYTES 0x400`).** The UART text
  buffers in `main.c` are `static` for that reason; do not put large arrays on the
  stack.
- **Probe dropping off USB:** the J-Link re-enumerated mid-session
  (`1366:0101` ↔ `1366:1020`). Re-seat the cable / use a solid USB port. Check
  with `lsusb | grep -i segger`.
- **I2C / `r_iic_master` on this board (LM75BD, IIC ch1, P205/P206).** P205=SCL1_A,
  P206=SDA1_A → **IIC channel 1**, the `_A` pin variant (datasheet pin table:
  use the *second* of the two pin-number columns for the LQFP-64 package). Pins
  need `IOPORT_CFG_DRIVE_MID | IOPORT_CFG_PERIPHERAL_PIN | IOPORT_PERIPHERAL_IIC`
  (PSEL `00111b`). The driver is interrupt-driven and needs **four NVIC slots**
  (RXI/TXI/TEI/ERI) — added as g_vector_table slots 1–4 in `common_data.c` with
  `EVENT_IIC1_{RXI,TXI,TEI,ERI}` and the `VECTOR_NUMBER_IIC1_*` macros + ISR
  prototypes (`iic_master_*_isr`) in `vector_data.h` (same archive-pull rules as
  every other interrupt here). **Clock divider must be hand-computed** (RASC does
  it normally): RIIC formula #1 (SCLE=0) is `rate ≈ IICφ/((BRH+1)+(BRH... BRL+1))`,
  IICφ = PCLKB/2^CKS, **PCLKB = ICLK/2 = 10 MHz** here. For 100 kHz:
  `cks_value=1` (→5 MHz), `brh_value=23`, `brl_value=25` (BRL>BRH = spec-OK).
  Driver calls are non-blocking → spin on a `done` flag set in the callback;
  read a register = `Write(ptr,1,restart=true)` then `Read(buf,n,false)`.
- **LM75BD register quick-ref (addr 0x48, A2:A0=GND).** Pointer bytes: Temp=0x00
  (read 2B, 11-bit, 0.125 °C/LSB, `(int16)raw>>5`), Conf=0x01 (1B; B0 shutdown,
  B1 comp/int, B2 OS_POL active-high, B3:4 fault-queue; **0x00** = comparator +
  active-low + 1-fault), Thyst=0x02 / Tos=0x03 (2B, 9-bit two's-comp, 0.5 °C/LSB,
  **left-justified `value<<7`**, e.g. 50 °C → `(50*2)<<7 = 0x3200`). Chip defaults
  are Tos=80/Thyst=75 °C; the firmware programs the **production Tos=50/Thyst=45 °C**
  (`LM75_TOS_DEGC`/`LM75_THYST_DEGC`). OS is open-drain → needs a pull-up.
- **Verifying GPIO levels over J-Link is unreliable while the CPU runs** (output
  ports' PIDR read back 0; an earlier footswitch note even used the EIDR offset by
  mistake). Correct offsets: **PODR = portbase+0x02, PIDR = portbase+0x04**, port
  stride 0x20 (PORT4 @ 0x40040080). The dependable method is to have the firmware
  copy the level into a RAM variable and read *that* (e.g. `g_temp_os_in/out`,
  `g_lm75_conf_rb`, `g_lm75_tos_rb`, `g_lm75_temp_c10` at their `nm` addresses).
  Good end-to-end I2C check: temporarily set Tos below ambient → OS asserts → both
  P409 and the P112 mirror go LOW; restore Tos=50 °C → both HIGH.
- **Datasheets/UMs live in `docs/`** (checked into the repo): RA6T1 datasheet
  (R01DS0339), RA6T1 User's Manual (R01UH0897), LM75B datasheet. Put every new
  part's datasheet there.
- **SCI2 UART debug console (`r_sci_uart`, P302=TXD2 / P301=RXD2).** Even SCI
  channels (0/2/4/6/8) use PSEL `00100b` = `IOPORT_PERIPHERAL_SCI0_2_4_6_8`. Four
  NVIC slots (RXI/TXI/TEI/ERI) = g_vector_table slots 7–10 with the
  `EVENT_SCI2_*` events + `VECTOR_NUMBER_SCI2_*` macros + `sci_uart_*_isr`
  prototypes (same archive-pull rules as I2C/GPT). **Baud is set at runtime** with
  `R_SCI_UART_BaudCalculate(115200, true, 5000, &baud)` — it reads the live SCI
  clock (`R_FSP_SystemClockHzGet`), so it's correct at 120 MHz with no hand-calc;
  point the extended cfg's `p_baud_setting` at that RAM struct. `R_SCI_UART_Write`
  is interrupt-driven → spin on a `done` flag set in the callback
  (`UART_EVENT_TX_COMPLETE`), with a guard so a misconfig can't hang the loop.
  Status line is **integer-formatted** (no `%f`) to avoid pulling float printf.
  **Validate** by reading `/dev/ttyUSB*` (`stty -F /dev/ttyUSB0 115200 raw -echo;
  cat`) — note a VM must pass the USB-serial adapter through first — or capture
  P302 on the LA and use sigrok's UART decoder. The LED still blinking (~50 Hz)
  proves the main loop isn't stuck in the TX wait.

## Clock

> **TODO (deferred — item 6):** switch the PLL source from **HOCO → the fitted
> external crystal** (`PLL_SOURCE = MAIN_OSC`, set `XTAL_HZ`), then **revalidate**
> 500 kHz PWM, 1 kHz PWM-DAC, I2C, and UART timing. Needs crystal-start
> verification. Not yet done — everything below still runs on the HOCO-sourced PLL.

**Current: 120 MHz from the PLL** (HOCO 20 MHz → PLL ×12 ÷2 = 120 MHz). ICLK =
PCLKA = PCLKC = PCLKD = 120 MHz; PCLKB = FCLK = 60 MHz. PCLKD = 120 MHz gives the
fine PWM duty resolution (500 kHz = 240 counts ≈ 0.42 %). HOCO is still the 20 MHz
PLL source (OFS1 unchanged), and no external crystal is used.

- **The PLL was pre-configured to 120 MHz; only the *source* select changed.**
  `bsp_clock_cfg.h` already had `PLL_SOURCE=HOCO`, `PLL_MUL=×12`, `PLL_DIV=÷2`
  and all the dividers right — going to 120 MHz was the one line
  `BSP_CFG_CLOCK_SOURCE = BSP_CLOCKS_SOURCE_CLOCK_PLL` (was HOCO). FSP sets flash
  wait-states / high-speed mode automatically. Keep `f_cpu` in
  `boards/custom_ra6t1.json` in sync (120000000L).
- **Anything clocked off PCLKD/PCLKB had to be recomputed** for 120/60 MHz: GPT
  periods (LH/RH 240, PWM-DAC 120000, GPT1 capture counts ×6), and the I2C divider
  (`cks=4, brh=17, brl=18` for 100 kHz at PCLKB 60 MHz).
- **Verifying the live clock over J-Link:** `R_SYSTEM` base is **0x4001E000** (not
  0x40047000). `SCKSCR` @0x4001E026 = `5` (PLL). `SCKDIVCR` @0x4001E020 fields:
  PCKD[0] PCKC[4] PCKB[8] PCKA[12] BCK[16] **ICK[24] FCK[28]** (0=/1, 1=/2). Or
  just read `SystemCoreClock` in RAM (= 120000000) and check the LED/PWM rates.
  The software-delay LED runs ~5 % slow at 120 MHz (flash wait-states change the
  loop cost; cosmetic — PWM/I2C are hardware-timed; re-tune
  `BSP_DELAY_LOOP_CYCLES` if exact blink timing matters).

## Verifying behavior

- Build sanity: `arm-none-eabi-objdump -d firmware.elf` — `main` should call
  `R_IOPORT_Open`, `R_IOPORT_PinWrite(..,0x106,..)` (0x106 = P106), and
  `R_BSP_SoftwareDelay`. Delay arg is the ms value (e.g. `movs r0,#100`).
- Hardware: a **KINGST LA1016 logic analyzer** is connected, **LED/P106 on CH1**.
  Full how-to in `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md`. Quick version:
  ```sh
  export PATH="$HOME/sr/bin:$PATH" LD_LIBRARY_PATH="$HOME/sr/lib"
  sigrok-cli --scan                                  # expect "Kingst LA1016"
  sigrok-cli -d kingst-la2016 --config samplerate=50khz --channels CH1 \
    --samples 75000 -O bits | grep '^CH1:' | sed 's/^CH1://' | tr -cd '01'
  ```
  Then run-length the 0/1 stream (1 char = 1 sample; ms = run/samplerate*1000)
  to get period/freq/duty. **Last validated result (100 ms blink):** HIGH
  99.96 ms, LOW 99.93 ms, period 199.89 ms = 5.003 Hz, duty 50.0%, jitter
  0.08 ms — i.e. the LED toggles correctly at the intended rate.
  Min sample rate is 20 kHz; 50 kHz gives ample resolution for a ~5 Hz signal.
- **Live temperature:** `tools/temp_watch.sh [interval_s]` prints a timestamped
  live LM75BD reading (Ctrl-C to stop). It polls the on-chip `g_lm75_temp_c10`
  global over the J-Link — no UART needed — and re-derives the symbol address from
  `firmware.elf` each launch, so it survives rebuilds. Each sample opens its own
  J-Link session (~0.5 s), so stop it before flashing. (The same values are also
  streamed over the **SCI2 UART console** at 115200-8N1 on P302 — see the UART
  gotcha — readable on a serial terminal without J-Link.)
- **Live Pi-control state:** `tools/pi_state.sh [interval_s]` decodes the
  control globals over J-Link — PiEN, footswitch, permit/armed, sequencer state
  (`g_seq_state`, last stop reason, lockout left), SD/HVDC, `g_drive_on`,
  PiPWM duty + frequency (`g_pipwm_permille`/`g_pipwm_period`) → HV target /
  applied / ceiling → PWM-DAC duty (`g_dac_duty`), LH/RH duty, PiTreatEn/`g_rly`. Omit the interval for a one-shot snapshot.
  Re-derives symbol addresses from `firmware.elf` each launch.

## Toolchain paths

- PlatformIO core: `~/.platformio/penv/bin/pio`
- GCC: `~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-*`
- FSP framework: `~/.platformio/packages/framework-renesas-fsp/`
- Scratchpad (J-Link scripts, downloaded datasheet/UM PDFs): the session
  scratchpad dir under `/tmp/claude-*`.
