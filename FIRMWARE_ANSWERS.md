# Answers to the Rev A firmware requirements

Reply to `bench/FIRMWARE_REQUIREMENTS_RevA.md`, **revision 2** (commit `c4be582` on `origin/bench`), written 14 December 2026 by the firmware-side assistant. Baseline `3ad40f1`, branch `rev-a-transformer`.

**Status (update 17, 22 December 2026, 05:45): bench note 11 done. The swept start is the default build of the branch (`90f2f42`); the normal start is built with `-DSTART_SWEEP_ENABLE=0`. Ceiling default and the customer release files are unchanged. See "Swept start is now the default build" under Verification.**

**Status (update 16, 22 December 2026, 05:40): bench note 10 answered. The customer hand-off files `firmware/skinbase_main_RevA_5V0_sweep.hex` and `.srec` are committed (`474d477`), byte for byte the image that was flashed and measured. Two points in the flashing instructions for the customer are wrong and several are missing, most importantly: a standard J-Link does not power the board. See "Release files for the customer" under Verification.**

**Status (update 15, 22 December 2026, 04:40): ten treatments recorded with the full-ceiling build `2c93180`, slider 20 to 100 %. P500 settles at 17.8 / 47.8 / 97.8 % for slider 20 / 50 / 100 %, as expected. No discarded press, no early stop; start and stop times as before. See "Treatments with the full ceiling" under Verification.**

**Status (update 14, 22 December 2026, 03:45): THE BOARD NOW CARRIES THE FULL MONOPOLAR CEILING (5000 mV) with the swept start, commit `2c93180`, read back from its boot line. Owner's decision (Martin, 22 December), taken with the condition of bench reply O11 still open: 40 % duty is measured only up to 150 V of bus. No treatment has been run or recorded with this build yet. See "Full-ceiling build on the board" under Verification.**

**Status (update 13, 22 December 2026): the board now carries the swept-start build, commit `c859d80` (700 mV ceiling, 40 %, 600 to 500 kHz in 2 ms), read back from its own boot line. With the real Pi, 4 of 4 recorded starts sweep: first period 1667 ns, 2000 ns after 2.00 ms. See "Swept-start build on the board" under Verification.**

**Status (update 12, 22 December 2026): the treatments of 02:45 to 02:57 are analysed press by press ("Joined unit, treatments" under Verification): 9 ran, 1 was discarded, all times as specified. New and important: whenever the processor is not running (power-off, power-on, held by the debugger), the pins read P500 high, HVDC high and SD low, which is "HV on, full command, driver enabled". The boot line now carries the git commit and the build switches. The swept-start build is built but NOT flashed yet: the board is part of the joined unit.**

**Status (update 11, 22 December 2026): bench note 7 answered. Joined unit with the real Pi, HV supply mains off: channel map, Pi PWM, PiEN and the start and stop sequence measured; the board runs a default build (700 mV ceiling, no swept start). See "Joined unit, dry run" under Verification. One thing to know before the HV supply is switched on: an interrupted footswitch contact after the drive has started ends the treatment and the following held press is discarded.**

**Status (update 10, 15 December 2026): first mains power-on measured. At switch-on the HV command (control voltage to the HV supply) sits at 0.3 V for about 0.35 s and then spikes to 2.26 V for some milliseconds before the firmware holds it at zero. See "First mains power-on" under Verification. No treatment has been run on mains yet.** On 3.3 V only (monopolar) these pass: first pulses (T1), running drive (T2), start and stop times (S1, S4), the command ramp, the fresh-press rule, and the swept start over a whole sweep (T9, after one fault in it was fixed).

Read in this order: "Swept start" (new), "Response to bench notes 2 and 4", "Response to bench reply 1", then "What is implemented" and "Verification". The answers Q1 to Q13 and objections O1 to O12 are as first written, apart from notes marked *(update 2)* or *(update 3)*.

## Swept start (bench note 4, item 2)

Built in only with `-DSTART_SWEEP_ENABLE=1` in `platformio.ini`. A normal build does not contain it: no sweep code, the period-end interrupt of the LH/RH timer is not used, and the boot banner says `swept start off`.

| Item of your table | Implementation |
|---|---|
| Applies to | Every drive start in monopolar mode. Bipolar starts are unchanged |
| Start frequency | `START_SWEEP_START_HZ = 600000` → 200 counts = 600 kHz (note 5). 650 kHz is built with `-DSTART_SWEEP_START_HZ=650000U` → 185 counts = 648.6 kHz |
| End frequency | 240 counts = 500 kHz, then normal operation |
| Sweep | Linear in period, one count at a time, `START_SWEEP_MS = 2` |
| Pulse width | Constant gap, as note 5 requires: the gap at 500 kHz and the normal duty (24 counts at 40 %) is kept. Pulse 76 counts (38.0 %) at a 600 kHz start, 68 counts (36.8 %) at a 650 kHz start, 96 counts (40.0 %) at the end. There is no fixed-percentage option in the code. It follows `MONO_LHRH_DUTY_PM`: with the 35 % fallback the dead time is 36 counts |
| Half a period apart | Exact on even periods. On odd periods one gap is 25 counts and the other 24 (Q14). The 600 kHz start period is even, the 650 kHz one is odd |
| Change together at a period end | Period and edge values are written in the timer's period-end interrupt and taken over by the timer at the next period end. The four writes are done back to back; if fewer than 48 counts of the current period are left, the handler first waits for the period to end (less than 0.4 µs) and writes right after it. `g_sweep_late` counts those waits |
| HV command | S1 unchanged. The command ramp starts `T_DRIVE_BEFORE_HV_MS` = 20 ms after the drive, 18 ms after the sweep has ended. The build fails if that time is set shorter than the sweep |
| Stop during a sweep | S4 unchanged: everything off in the same tick, the sweep is abandoned |

How it works, in short: the timer raises its period-end interrupt on every 8th period (about every 14 µs). The handler computes where the period should be on the straight line by now and, if that is at least one count ahead, moves one count. From 600 kHz, 40 steps need 138 interrupts; from 650 kHz, 55 steps need 143.

What it touches beyond `src/`: one interrupt entry in the FSP variant (slot 11, GPT6 period end), mirrored in `vendor/`. A normal build carries that entry too, but never enables the interrupt.

For reading on the bench: the status line has `PER=` (current period in counts, 240 = 500 kHz), and over J-Link `g_sweep_starts`, `g_sweep_done` and `g_sweep_late`.

**Bench note 5.** Read after the first push of the swept start. The constant gap was already what was implemented. The start frequency default is changed to 600 kHz. Martin has confirmed 600 kHz (your revision of note 5, `a0858d6`); 650 kHz stays available with one build flag. The oscillator range (493 to 507 kHz) needs nothing from the firmware.

**T9 on hardware:** measured on 15 December on the 3.3 V-only setup, see "Swept start on hardware" under Verification. The first version did not sweep at all; that is fixed.

## Response to bench notes 2 and 4

| Note | What the firmware does now |
|---|---|
| Note 4, item 1 | **A press during the restart pause is discarded.** RF starts only on a press that begins when no pause is running. The constant `LOCKOUT_DISCARDS_PRESS` is removed, there is one behaviour |
| Note 4, S3 | After a mode change: stop, relay switches with everything off, then the firmware waits for a fresh press. A footswitch held through the change does nothing |
| Note 2 | `T_RESTART_LOCKOUT_MS` stays 3000 ms and is now described in `src/treat_seq.h` and `BOARD.md` as a minimum pause between treatments, with your 54 s decay figure, and with the warning not to lengthen it as a discharge guarantee |

**One thing I made uniform, please confirm.** I read "RF must not start by itself" as a rule for every stop, not only for the pause. So after *any* stop a footswitch that is still held does nothing until it is released and pressed again. That also covers the two cases the notes do not name:

- a stop in the first 100 ms of a start, where no pause runs (for example PiEN drops and returns), and
- PiEN or the Pi PWM dropping out and coming back while the footswitch stays down.

**One case is left as it was, and Martin may want to decide it.** Before any start, a footswitch that is pressed while the permit is incomplete still counts once the permit completes. Example: the operator presses at intensity 0 (the Pi sends no PWM), then raises the intensity: RF starts with the footswitch already down. The same if PiEN comes after the press. This is how the July firmware behaved, and it is not a restart, so I did not change it. Requiring that the press comes last is a small change in `src/treat_seq.c`.

## Response to bench reply 1

### Changes made because of the reply

| Reply item | What the firmware does now |
|---|---|
| D1 (rev. 2) | Monopolar duty fixed 40.0 %, `MONO_LHRH_DUTY_PM = 400` (96 counts). 350 is a one-line fallback |
| S5 (rev. 2) | `T_RESTART_LOCKOUT_MS = 3000` |
| O3 (Martin) | *(update 3: reversed by bench note 4, see above.)* ~~A press during the lockout starts treatment when the lockout ends, if still held~~ |
| O4, Q7 | Footswitch press accepted after 20 ms, release after 3 ms: `FS_PRESS_DEBOUNCE_MS`, `FS_RELEASE_DEBOUNCE_MS`. Side effect: the Pi also sees the release 17 ms earlier, because the Pi_Footswitch output follows the same debounced state |
| O5 | Pi PWM periods outside a frequency window are ignored: they neither update the duty nor count as "PWM present". 50 ms of that is a missing PWM, so a stop. See the open point below |
| O8 | The lockout starts at every stop in which LH/RH had been switched on, and at boot. A stop in the first 100 ms (drive not yet on) starts none |
| O9 | PiTreatEn debounced 20 ms in both directions, `MODE_DEBOUNCE_MS` |
| O11 | The condition "40 % must be measured above 150 V before a full-ceiling build" is a comment at the switch in `platformio.ini` and at the constant in `src/treat_seq.h` |
| Reset state | PWM-DAC pin driven low as early as the FSP allows, see below |
| Q9, Q10, O1, O6, O7 | No change, as agreed: over-temperature only forwarded, no watchdog, intensity 0 is a stop, rescaled ceiling, bipolar shares the sequence |

### PWM-DAC output at 0: how early

- The FSP calls a hook (`R_BSP_WarmStart`, first call) a few instructions after the reset vector, before the clock and the C start-up. The firmware now uses it to drive five pins with plain port-register writes: **P500 (PWM-DAC) low first**, then P014 (HVDC) low, P400/P401 (RH/LH) low, P102 (SD) high.
- **About 45 µs after the reset line is released. This is an estimate, not a measurement.** It is the MCU's own wait after reset release, 29 to 32 µs [manual, datasheet tRESWT], plus 12 instructions at the 2 MHz the CPU runs at after reset, about 13 µs [counted in the disassembly of the built image]. After a watchdog reset the MCU's own wait is 320 to 390 µs instead [manual].
- Before this change the first write to these pins was in `main()`, after the oscillator and PLL start-up, which takes milliseconds.
- P500 stays a plain output at low from then on. It is connected to the PWM timer only in the tick in which HVDC switches on, and the timer's duty is 0 in that tick. Every stop puts the pin back to plain low and the command to 0. Nothing relies on HVDC.
- **This does not cover the time while reset is held, the MCU is blank, or it is being flashed.** No code runs then, and with the 10 kΩ pull-up of the V1.00 schematic the command sits at maximum. During flashing over SWD the J-Link holds the core halted for seconds. Only a hardware change (pull-down instead of pull-up on P500 and P014) covers that. Your measurement will show how the reworked boards behave.
- Worth adding to your scope measurement: P500 at power-up and at release of reset, to confirm the 45 µs.

### Q4, S8: can GTETRGA on P105 disable GPT6's outputs? Yes, on this device

From the User's Manual, chapter 21 (POEG) and section 19 (pin functions):

- P105 has GTETRGA as pin function (PSEL = 00010b). GTETRGA is the input of **POEG group A**.
- Every GPT channel 0 to 12, so also GPT6, chooses its POEG group with `GTINTAD.GRP[1:0]`. Group A is 00b.
- What the two outputs do when disabled is set per pin in `GTIOR.OADF[1:0]` (GTIOC6A = RH) and `GTIOR.OBDF[1:0]` (GTIOC6B = LH): 10b = pin forced to 0.
- In group A, `POEGGA.PIDE = 1` enables the pin as a disable source, `POEGGA.INV` selects the active level, `NFEN`/`NFCS` an optional noise filter. A detected input sets the flag `PIDF`, and **the outputs stay disabled until software clears that flag**. So the function is itself a latch, independent of the 1 ms tick and of a hung main loop. `PIDE` can be written only once after a reset.

What would have to be configured (nothing of this is done, `OV_LATCH_ENABLE` stays 0):

1. P105 as GTETRGA input in the pin table.
2. The FSP module `r_poeg` added to the build (builder patch and a configuration header), opened for group A with the pin trigger and the right polarity.
3. In the GPT6 configuration: POEG link = group A, disable level low for both outputs. In this FSP version these two settings are only written when a `p_pwm_cfg` structure is supplied, so one must be added.
4. A way to release the latch: clear `PIDF` only when the pin is inactive again and a fresh footswitch press has been seen (S6).

One limit: POEG acts on the pin only while the pin is connected to the timer. That is the case exactly while the drive runs, so it fits.

### O2: a candidate "RF active" line to the Pi

- **I cannot name a pin that reaches the Pi, because I have no schematic.** The two existing MCU-to-Pi outputs are P207 (Pi_Footswitch) and P112 (Pi_Temp_OS), both in use.
- Free MCU pins that could carry it [manual, 64-pin package]: P100 (pin 48), P103 (pin 45), P107 (pin 41), P015 (pin 53), P501 (pin 50), P402 (pin 3), P411 (pin 12). P105 is reserved for S8.
- You have the schematic: please check whether any of these is routed to the Pi connector or to a test point. Not implemented.

### Open points for the bench side

1. **O5, the frequency window.** You asked for a window proposed from the measured Pi PWM frequency, for example ±30 %. **I have no measured value** (Q8 is still open, no hardware was reachable). So the window is provisional and deliberately wide: **50 Hz to 20 kHz**, `PIPWM_FREQ_MIN_HZ` and `PIPWM_FREQ_MAX_HZ`. It already rejects everything below 50 Hz and above 20 kHz. I will narrow it to ±30 % as soon as `g_pipwm_period` has been read with the Pi connected. The counter `g_pipwm_bad_periods` shows rejected periods.
2. **Q8** (Pi PWM frequency, PiEN and intensity-change captures): open until the J-Link and LA are passed through.
3. **The 3 ms release** also shortens what the Pi sees. Say so if the Pi side needs the old 20 ms on its mirror.

Each answer names its source:

- **[code]**: read from the firmware source or the FSP driver in this repository.
- **[BOARD.md]**: recorded in `BOARD.md` from the logic-analyser sessions of June and July 2026.
- **[manual]**: Renesas RA6T1 datasheet (R01DS0339) or User's Manual (R01UH0897), both in `docs/`.
- **unknown**: not in the repository and not measured by me. I say what would settle it.

**The repository contains no schematic of the main board or the RF board.** Every question about what a net physically connects to is therefore "unknown" below. A schematic PDF in `docs/` would settle Q1, Q2, Q3, Q4 and half of S7 at once.

**No hardware was reachable in this session.** The development machine is a VMware guest and neither the J-Link nor the logic analyser was passed through to it. Nothing has been flashed or measured for this work. See "Verification" at the end.

## Answers (section 7)

### Q1. What HVDC (P014) and SD (P102) switch

- **What they switch: unknown.** The repository only has the net names and the polarity the firmware uses: SD is "power-stage shutdown", LOW = run, HIGH = shutdown; HVDC is "HV DC enable", HIGH = on, LOW = off [BOARD.md]. Whether HVDC is an enable input of the HV supply or a relay, and whether SD reaches the MASTERGAN4L shutdown inputs, needs the schematic.
- **Safe level:** SD HIGH, HVDC LOW [code, BOARD.md]. The firmware drives these levels from the first line of `main()`.
- **What holds them during reset: unknown, and this matters.** During reset and until `R_IOPORT_Open()` runs, P102 and P014 are high-impedance inputs with no internal pull [manual, UM 19.3.1; the RA has no internal pull-down at all]. The level is then set only by external resistors. If the board has no pull-up on SD and no pull-down on HVDC, both lines float during reset. Please check on the schematic or with a meter: SD to 3V3, HVDC to GND.
- Both pins are 3.3 V only, not 5 V tolerant [BOARD.md].

### Q2. PWM-DAC on P500

- **Filter values and time constant: unknown** (no schematic, never measured by me).
- **"5.0 V at 100 % duty" is an assumption in the firmware, not a measurement.** It is the constant `HV_PSU_FULL_MV = 5000` [code]. P500 is a 3.3 V pin, so 5 V at the supply input implies a level shifter or gain stage between P500 and the HV supply. I have no measured duty-against-voltage figures and no settling time.
- What is measured: the PWM itself. 1 kHz, duty equal to the commanded value within the LA resolution, for example 50.0 % at the bipolar ceiling and 68.2 % at Pi PWM 99 % in monopolar [BOARD.md].
- To settle: a DMM on the HV supply control input at 0, 14, 50 and 100 % duty, and a scope on the same node for a duty step. **The slew limiter (V4) sits in front of this filter. If the filter is slow, the ramp at the supply is slower than the 500 ms the firmware produces.**

### Q3. Measurements on the power side

- **None.** The firmware uses no ADC channel at all [code]. It does not see the HV bus, the output voltage or any current. S5 therefore has to be a fixed lockout time.
- **Free ADC-capable pins on the 64-pin package** [manual]: P000, P001, P002, P003 (pins 64 to 61, analog inputs only), P015 (pin 53), P501 (pin 50). **Whether any of them reaches a connector or a test point: unknown** (schematic).

### Q4. Fault or status line from the RF board; pin for S8

- **No such line exists in the firmware today** [code]. All inputs are from the Pi (PiEN, PiPWM, PiTreatEn, PiSounder), the footswitch and the LM75.
- **Proposal for S8: P105 (LQFP-64 pin 43).** It is unused, and it carries both IRQ0 and GTETRGA [manual]. GTETRGA is an input of the port output enable (POEG) hardware, which can force the GPT outputs off without any firmware being involved. So a future latch on this pin could first be handled in the 1 ms tick, and later be upgraded to a hardware shut-off of LH/RH in well under a microsecond. P100 (pin 48, also GTETRGA) is the alternative.
- **Whether P105 is routed anywhere on the PCB: unknown.** Pin 43 sits between P104 (PiPWM, pin 44) and P106 (fault LED, pin 42).
- Plan: the named constant `OV_LATCH_PIN` with `OV_LATCH_ENABLE = 0`. With the switch at 0 the pin is not read and not configured (it stays a high-impedance input, its reset state).

### Q5. LH/RH frequency and the crystal

- **Measured** [BOARD.md, LA, July 2026, room temperature, one board]: **500.6 kHz and 500.7 kHz**. That is +0.13 % from 500.0 kHz. The LA sampled at a rate where one sample is a visible fraction of the period, so treat the last digit as uncertain.
- **Temperature behaviour: not measured.** The clock is the internal 20 MHz HOCO, multiplied to 120 MHz. The datasheet limits for the HOCO are 19.72 to 20.28 MHz from −20 to 105 °C [manual], that is **±1.4 %, or 493 to 507 kHz** at the outputs.
- The resonance you report 8 % below 500 kHz (460 kHz) is outside that band by a wide margin. On frequency accuracy alone the crystal is not needed. It would still remove a ±7 kHz uncertainty.
- **Crystal switch: not done.** The variant is marked "main oscillator populated", the PLL source is still the HOCO, and the crystal frequency is not recorded in the repository. It stays out of scope for this branch.
- The timer resolution is 1/120 MHz. The frequencies next to 500.0 kHz are 497.9 and 502.1 kHz (241 and 239 counts).

### Q6. How the drive starts and stops at the pin level today (baseline `3ad40f1`)

All [code] plus [manual, UM 22.3.3.2].

- The LH/RH timer (GPT6) is started once at boot and never stops. "Drive on" and "drive off" only switch P400 and P401 between the timer function and a plain output driven low, from the 1 ms tick.
- **Start: the first pulse is not guaranteed complete.** The switch happens at a random point of the 2 µs period. If a pin is switched while its pulse is high, a shortened pulse comes out. The two pins are switched one after the other, about a microsecond apart, so the first period can also carry only one of the two pulses.
- **Stop:** the same in reverse. A pulse in progress is cut short, which is what S4 wants.
- **Duty updates:** the four edge values are rewritten on every tick with four separate driver calls. The timer takes them over at a period end, so no edge moves in mid-period. But the four writes are not atomic: when a period end falls between them, one period runs with the new width on one output and the old width on the other. Both pulses stay complete and cannot overlap.
- One more finding: the present polarity depends on a side effect. With the driver's start-up, the timer makes one unmatched toggle in its very first period, and only the setting `stop_level = HIGH` makes the pulses come out positive afterwards. With that setting the timer's own idle level is HIGH. That is harmless only because the timer is never stopped while the pins are connected to it.

**What S2 takes, and what I propose:**

1. The timer idles **low** (`stop_level = LOW`, the configuration of UM figure 22.35).
2. For each start, with the timer stopped: counter cleared, all four edge values loaded and forced into the working registers, pins connected (the timer output is low at that moment), then the timer is started. The first LH pulse begins 4 counts after the start and has the full width. RH follows half a period later.
3. Stop: pins to plain low, then the timer is stopped.
4. Duty changes while running are written only in the first part of a period, both outputs within a few CPU cycles, so they always take effect together at the next period end. In monopolar the duty is constant and nothing is written while running.

**This would change the mechanism that was validated in July, and it is not verified on hardware.** If my reading of the timer is wrong, the likely failure is inverted outputs (high for 65 % each, overlapping). That would show on the first LA capture (T1). It is the main reason nothing may be joined to the RF board before T1 and T2 pass.

### Q7. Timing measured in the LA sessions (baseline firmware)

[BOARD.md], real Pi and real footswitch, 3 release and 2 press cycles, repeatable to about 1 ms. Times from the footswitch edge.

| Event | Start (press) | Stop (release) |
|---|---|---|
| Debounced permit | +20 ms | +20 ms |
| SD | run at +120 ms | shutdown at +220 ms |
| HVDC | on at +220 ms | off at +120 ms |
| LH/RH and PWM-DAC | on at +320 ms | off at about +20 ms |

- **Latency from footswitch release to drive off: about 20 ms**, almost all of it the debounce. The release is debounced for 20 ms just like the press. After that the stop happens in the same 1 ms tick.
- *(update 2)* Changed after reply 1: the release now counts after 3 ms. S4's "same tick" starts when the debounced state changes, so release to drive off is about 3 to 4 ms.

### Q8. What the Raspberry Pi sends

- **Duty range** [BOARD.md, measured with the production Pi]: intensity I in the app becomes Pi PWM duty of about 50 % + 0.35·I in bipolar (56.9 % at 20 %, 85.1 % at 100 %) and 50 % + 0.5·I in monopolar (53.8 % at 10 %, 99.0 % at 100 %). Jitter about ±1 %, it is software PWM.
- **At intensity 0 the Pi sends no PWM at all** [BOARD.md]. This collides with V5, see O1.
- **PWM frequency: unknown.** The firmware measures it (`g_pipwm_period`) but the value was never written down. One J-Link read or one line of the UART console with the Pi connected settles it.
- **Whether the Pi ramps or steps, and how fast: unknown.** Needs an LA capture of CH11 while the intensity is changed in the app.
- **What the Pi does with PiEN around a treatment: unknown.** Needs an LA capture of CH9 over a treatment.
- The Pi drives PiTreatEn HIGH for bipolar and LOW for monopolar [BOARD.md].

### Q9. Over-temperature

- **The firmware only forwards it.** The LM75 output (trips at 50 °C, releases at 45 °C) is inverted and copied to the Pi on P112. It does not stop treatment [code]. I plan to leave this unchanged.
- **What the Pi does:** it shows an over-temperature warning [BOARD.md, seen when the polarity was wrong]. **Whether it stops treatment: unknown.**
- The LM75 is on the main board. It cannot see the bridge ICs on the RF board, which you measured at 60 °C after 20 s. It is not a protection for them.
- Once the fault path of S6 exists, making over-temperature a fault is a two-line change. I will not do it without an instruction, because it changes behaviour that the Pi software may rely on.

### Q10. Watchdog

- **No watchdog runs** [code]. The option bytes are `OFS0 = 0xFFFFFFFF`: the independent watchdog does not start by itself.
- **Enabling one:** add the FSP module `r_iwdt` (or `r_wdt`) to the builder patch and its configuration header to the variant, or set the auto-start bits in OFS0. Then refresh it from the main loop, and let the 1 ms tick confirm it is alive, so that a hang of either one resets the MCU. About half a day including LA checks.
- **A watchdog reset is only safe if the hardware holds SD and HVDC** (Q1): during reset all pins float. After the reset the planned firmware comes up safe: everything off, lockout running, fresh footswitch press required.
- Not planned for this branch unless you ask. It is not in the requirement list and its value depends on the answer to Q1.

### Q11. Where the bipolar figures come from

- From a bench session on 27 June 2026. The commit message says: "Bench testing gave a real Bipolar calibration curve and corrected the mapping" (`11b9e8b`). The numbers were given to me by Martin. I have no record of the instruments or of the RF board revision used.
- **Last run I know of:** 18 July 2026, bipolar and monopolar intensity sweeps with the production Pi and the LA on the main-board pins (`6488400`). On 19 July 2026 a different candidate firmware was compared on the same setup. **Whether the RF board was connected and loaded in those sessions: unknown to me. Anything after July: unknown.**
- The bipolar table, mapping and ceiling will stay exactly as they are.

### Q12. Build environment

- **`pio run` builds cleanly** (clean rebuild today, 14.5 KB image, option bytes correct).
- **Fresh restore of `vendor/`:** I did not reinstall PlatformIO. I compared `vendor/` with the installed files instead: the FSP variant and the two builder patches are identical. A restore would therefore reproduce the present build.
- **Flash and LA capture without Martin: not today.** The SEGGER tools and sigrok are installed, but the VM sees neither USB device. Once both are passed through (VMware: VM → Removable Devices → Connect), I can flash and capture on my own. Two limits remain: the LA cannot generate a test signal and capture at the same time, and I cannot press the real footswitch.
- **Push to GitHub: yes.** This file reached you by a push of `rev-a-transformer`. I fetched `origin/bench` and read revision 2 from it.

### Q13. Conflicts and objections

**O1. V5 against the Pi at intensity 0.** At intensity 0 the Pi sends no PWM. Under V5 that is a loss of permit. Consequences: treatment cannot start at intensity 0 (harmless), and turning the intensity down to 0 during treatment is a full stop with restart lockout, not a ramp to zero. I will implement V5 as written. If the Pi software can send 50 % duty for "zero", this goes away.

**O2. The Pi does not know about the lockout or the fresh-press rule.** The footswitch state is still forwarded to the Pi unchanged. During the 3 s lockout, and after a reset with the footswitch held, the Pi sees "pressed" while no RF is produced. If the Pi counts treatment time or dose from the footswitch, it will count wrongly. There is no line from the MCU back to the Pi that says "RF is on". I have no solution for this inside the firmware alone.

**O3. S5: what "refused" means.** *(update 3: decided by Martin in bench note 4: the press is discarded.)* I read it as "delayed": a press inside the lockout starts treatment when the lockout ends, if the footswitch is still held. Reason: S3 asks for "a normal start if the permit is still there" after a mode change, which has to wait for the same lockout. The other reading is that the press is discarded and a new press is needed. Either is a one-line difference. **Martin should choose**, because a start up to 3 s after the press may surprise the operator.

**O4. Footswitch release takes 20 ms to count.** *(update 2: now 3 ms.)* See Q7. If the stop should be faster, the release can be accepted after 2 to 3 ms while the press keeps its 20 ms. I will not change it unless asked.

**O5. PWM duty of exactly 0 % or 100 % from the Pi looks like "no PWM".** A constant level has no edges. The measured maximum is 99.0 %, so it works today, with little margin against the Pi's ±1 % jitter. A Pi PWM stuck high now stops treatment, which is the safe direction.

**O6. V2 and V3 together.** Plan: `MONOPOLAR_HV_MAX_MV` is 5000 as decided, and a normal build has the 700 mV bring-up ceiling unless `-DHV_MONO_FULL_CEILING=1` is added in `platformio.ini`. In bring-up the whole Pi range is rescaled (100 % → 700 mV), not clipped, which is what T8 expects.

**O7. The restart lockout and the slew limiter would also apply in bipolar.** They are part of the shared sequence. Bipolar full scale (2.5 V) now takes 250 ms to reach, and a bipolar restart waits out the lockout.

**O8. Proposal: the lockout only starts if HVDC was actually switched on.** *(update 2: changed as you asked, to "if the drive was switched on".)* A stop during the first 120 ms of a start (before HVDC) would not start a new lockout, because the bus was never charged. At boot the lockout always runs. Say so if you want the lockout after every stop.

**O9. S3, relay settling.** The relay would be switched only with everything off, after SD = shutdown. The next start begins with the 100 ms SD settle time before the drive, which also covers the relay's switching time. PiTreatEn is not debounced: a glitch on that line during treatment causes a stop and a lockout. *(update 2: now debounced 20 ms.)*

**O10. Uncommitted work on `main`.** Martin's working copy of `main` had an uncommitted experiment (monopolar ceiling 4.0 V with an extrapolated 18.5 % duty point). It is superseded by D1 and V2. I stored it in a git stash on my machine. It is not part of this branch.

**O11. D1 at 40 % against the full ceiling (new in revision 2).** Section 1 says 40 % was tested up to 150 V bus and that above it only 35 % has been run. The full ceiling of V2 is about 213 V. With the bring-up ceiling (30 V) there is no conflict. Before a build with the full ceiling is used, either 40 % has to be measured above 150 V, or the duty has to fall back to 35 % above a command of about 3.5 V. D1 says "fixed", so I will implement fixed 40 % and not add such a fallback unless told.

**O12. The slow fall of the bus (new in revision 2).** Three consequences for the firmware. First, the downward ramp of V4 will run as specified, but as you write, the output will not follow it. Second, the 3000 ms lockout rests on a decay that has only been measured with the drive running. After S4 the drive is off, the decay is slower and unmeasured, so the lockout may be too short. Third, the only real cure is a measurement of the bus by the MCU (Q3). Until then the lockout is a guess with a constant.

### Q14. Can the LH/RH frequency be changed while the drive runs?

**Yes: glitch-free, both outputs together, in steps of one timer count. Not every period, but every 8 periods or slower, which is far more than the sweep needs.** All [manual] unless marked.

**What the timer does by itself**

- The period register has a buffer. A new period written to the buffer is taken over **at a period end** (UM 22.3.2.1). The FSP driver already switches this buffer on [code].
- The four edge values (start and end of the LH pulse, start and end of the RH pulse) have buffers too, taken over **at the same period end** (UM 22.3.3.2).
- So if the new period and the new edge values are all written inside one period, they all take effect together at the next period end. No pulse is cut, no edge moves in mid-period.
- One count is 8.33 ns. Near 650 kHz one count is a step of 3.5 kHz, near 500 kHz it is 2.1 kHz. The exact start value is 185 counts = 648.6 kHz.

**The condition: all writes inside one period**

- A period is 1.5 to 2 µs, that is 185 to 240 CPU clock cycles. The writes themselves take about 10 cycles. The firmware therefore has to begin them early in a period, which means it must be synchronised to the timer.
- The natural way is the timer's own period-end interrupt: it fires at a period end, the writes follow within the first third of the next period, and they take effect at that period's end.
- **An interrupt on every period is not possible.** 185 cycles is less than interrupt entry, the driver's handler and exit need together. This is why "every period" is a no.
- The timer has a built-in interrupt divider (interrupt skipping, UM 22.4.2): it can raise the interrupt on every 2nd to 8th period only. GPT6 is one of the channels that have it. With "every 8th period" there is an interrupt every 12 to 16 µs.

**Is that fast enough?**

| Sweep 185 → 240 counts (55 steps) | One count every | Interrupts available per step |
|---|---:|---:|
| in 1 ms | 18 µs | 1.3 |
| in 2 ms (your default) | 36 µs | 2.6 |
| in 5 ms | 91 µs | 6.5 |

So 2 ms and 5 ms are comfortable. 1 ms works with almost no reserve: one late interrupt stretches the sweep a little.

**Half a period apart: exact on even periods only**

- The offset between LH and RH is a whole number of counts. On an odd period (185, 187, ...) half a period is not a whole number, so the offset is half a count off: one gap between the pulses is one count (8.3 ns) longer than the other. On even periods it is exact. This cannot be avoided with this timer clock.

**Fixed dead time or fixed percentage: which is easier**

- **Both are equally easy.** Each is one line of integer arithmetic per step. Fixed dead time is marginally simpler and exact: pulse width = half period − dead counts. A fixed percentage needs rounding, so the width would jitter by one count from step to step.
- With your numbers (24 counts dead time): at 185 counts the pulse is 68 counts = 36.8 % and the gaps are 24 and 25 counts; at 240 counts it is 96 counts = 40.0 % and both gaps are 24.

**What it costs**

- **One more interrupt**, for the timer's period end, switched on only during a sweep. On this board every interrupt needs an entry in two files of the FSP "variant", which lives outside `src/` and is mirrored in `vendor/`. So the swept start touches the variant and the `vendor/` snapshot, which the base did not.
- **CPU time:** about 1 µs every 12 to 16 µs while the sweep runs, so under 10 % for 2 ms per start. It must have a higher priority than the 1 ms tick, and delays the tick by about 1 µs at a time.
- **A late interrupt.** If the handler starts too late in a period to finish safely, it must skip that step and take the next interrupt. Even without that guard a split update is harmless here: the old edge values with the new, one count longer, period (or the other way round) are still two complete pulses that cannot overlap, because every edge stays at least 20 counts inside the period. I checked this by arithmetic only.
- **The first period** of a start can already be at 185 counts: period and edges are loaded while the timer is stopped, as the base does now.
- **Not possible:** a sweep that runs in the timer hardware alone. Every step needs the CPU.
- **Verification:** the arithmetic can be tested on the PC. Whether the timer really takes over period and edges at the same period end, and how late the interrupt is in practice, only the logic analyser can show (your T9).

## What is implemented

| ID | Implementation | Where |
|---|---|---|
| D1, D2 | Monopolar duty fixed, `MONO_LHRH_DUTY_PM = 400`; the monopolar table is deleted | `src/treat_seq.h` |
| D3, D4, D5 | Unchanged: 45 % cap, 500 kHz, 180°, bipolar table | `src/treat_seq.c`, `src/main.c` |
| V1, V2, V6 | `MONOPOLAR_HV_MAX_MV = 5000`, `BIPOLAR_HV_MAX_MV = 2500` | `src/treat_seq.h` |
| V3 | Bring-up ceiling `MONOPOLAR_HV_BRINGUP_MAX_MV = 700`, active unless `-DHV_MONO_FULL_CEILING=1`; printed at boot (`BRING-UP` or `FULL`) and in every status line (`CEIL=`) | `src/treat_seq.h`, `platformio.ini` |
| V4 | Slew limiter, `HV_SLEW_FULL_SCALE_MS = 500` (10 mV per ms), up and down, both modes | `src/treat_seq.c` |
| V5, O5 | Stale or implausible Pi PWM is a loss of permit | `src/treat_seq.c`, `src/main.c` |
| S1 | SD run → 100 ms → drive on, HV 0 → `T_DRIVE_BEFORE_HV_MS = 20` → HVDC on → HV ramps, first step 1 ms later | `src/treat_seq.c` |
| S2 | Timer restarted for each start, idle level low; synchronised duty updates. **Unverified, see Q6** | `src/main.c` |
| S3 | Mode change while active: stop, relay switches when everything is off, then a fresh press is needed | `src/treat_seq.c` |
| S4 | Drive off, HV 0, PWM-DAC pin low, HVDC off in one tick; SD shutdown 100 ms later | `src/treat_seq.c`, `src/main.c` |
| S5 | Restart pause `T_RESTART_LOCKOUT_MS = 3000` from the stop, and at boot. A press during it is discarded. A minimum pause, not a discharge guarantee | `src/treat_seq.c` |
| S6 | Fault input: immediate stop. A fresh press is required after a fault, a reset and every other stop. No fault source is enabled | `src/treat_seq.c` |
| S7 | Safe levels about 45 µs after reset release, again from the pin table in `main()` | `src/main.c` |
| S8 | `OV_LATCH_PIN` = P105, `OV_LATCH_ENABLE = 0` | `src/main.c` |
| G1, G2 | Status line: `SEQ=` state, `STOP=` reason, `LOCK=` ms left, `CEIL=`, `HVt=` target, `HV=` applied. Same values as RAM globals; `tools/pi_state.sh` updated | `src/main.c` |
| G3 | `BOARD.md`, `CLAUDE.md`, `README.md` updated | |
| Note 4 | Swept start, `START_SWEEP_ENABLE = 0` by default | `src/drive_wave.c`, `src/main.c` |

The sequencer, mapping, slew limiter, duty selection and debouncer are one hardware-free C file, `src/treat_seq.c`. The edge positions of the LH/RH pulses and the sweep arithmetic are a second one, `src/drive_wave.c`. `src/main.c` reads the pins, calls the sequencer once per 1 ms tick and applies its outputs.

The pin table in the FSP variant is unchanged. The only variant change is the interrupt entry for the swept start. The release files in `firmware/` (`firmware.hex`, `firmware.srec`) still hold the July firmware and will stay so until the branch is verified on hardware.

## Verification

### Done

1. **Build.** `pio run -t clean && pio run` succeeds without warnings for three builds: the default (bring-up ceiling, no swept start), `-DHV_MONO_FULL_CEILING=1`, and `-DSTART_SWEEP_ENABLE=1`. The option bytes are in place. The default build contains no sweep code.
2. **Logic on the PC.** `tools/host_test.sh` compiles the hardware-free code with the PC's compiler and steps it through the cases of section 6. Two builds are run:

| Build | Result |
|---|---|
| Default: bring-up ceiling 700 mV | 93 checks, 0 failed |
| Full ceiling 5000 mV | 92 checks, 0 failed |

In addition nine rules are checked on every simulated tick and none was broken: HVDC never on without drive and SD run; drive never on with SD in shutdown; no HV command without HVDC; HV command never above the ceiling; duty never above 45 %; monopolar duty always the fixed value; the relay never moves while SD = run; the HV command never rises faster than the slew limit, and never falls faster while running.

Selected rows of the default build. Times are 1 ms ticks of the simulated sequencer.

| ID | Check | Got | Expected | Result |
|---|---|---:|---:|---|
| T1/D1 | monopolar pulse width in timer counts | 96 | 96 | pass |
| T8/V3 | Pi PWM 100 % -> PWM-DAC duty (%) | 14 | 14 | pass |
| T2/S1 | press -> SD = run (ms) | 1 | 1 | pass |
| T2/S1 | SD = run -> drive on (ms) | 100 | 100 | pass |
| T2/S1 | HV command while drive runs alone (mV) | 0 | 0 | pass |
| T2/S1 | HVDC while drive runs alone | 0 | 0 | pass |
| T2/S1 | drive on -> HVDC on (ms) | 20 | 20 | pass |
| T2/S1 | HV command in the tick HVDC switches on (mV) | 0 | 0 | pass |
| T2/S1 | HVDC on -> first HV step (ms) | 1 | 1 | pass |
| T2/V4 | size of the first HV step (mV) | 10 | 10 | pass |
| T4/V4 | ramp 0 -> ceiling (ms) | 70 | 70 | pass |
| T4/V4 | HV command at the end of the ramp (mV) | 700 | 700 | pass |
| T4/V4 | ramp ceiling -> 0 (ms) | 70 | 70 | pass |
| T4/V4 | still in RUN after the ramp down | 4 | 4 | pass |
| T4/V4 | 5 ms after a step to half scale (mV) | 50 | 50 | pass |
| T3/S4 | release: drive off in the same tick | 0 | 0 | pass |
| T3/S4 | release: HVDC off in the same tick | 0 | 0 | pass |
| T3/S4 | release: HV command 0 in the same tick (mV) | 0 | 0 | pass |
| T3/S4 | release: SD still run | 1 | 1 | pass |
| T3/S4 | release -> SD = shutdown (ms) | 100 | 100 | pass |
| T3/S5 | state after the stop = lockout | 1 | 1 | pass |
| T5/S5 | restart pause constant (ms) | 3000 | 3000 | pass |
| T5/N4 | press 1 ms before the pause ends, held 2 s: SD = run | 0 | 0 | pass |
| T5/N4 | fresh press after that -> running | 4 | 4 | pass |
| T5/N4 | press inside the pause, held 8 s: SD = run | 0 | 0 | pass |
| T5/N4 | same: drive | 0 | 0 | pass |
| T5/N4 | same: state = off (pause over, waiting for a fresh press) | 0 | 0 | pass |
| T5/N4 | release + new press after the pause -> SD = run (ms) | 1 | 1 | pass |
| T5/S5 | state 500 ms after the pause ended = off | 0 | 0 | pass |
| T5/S5 | press after the pause -> SD = run (ms) | 1 | 1 | pass |
| S5/O8 | stop before the drive was on: lockout (ms) | 0 | 0 | pass |
| S5/O8 | same: next press -> SD = run (ms) | 1 | 1 | pass |
| S5/O8 | drive on, HVDC still off | 0 | 0 | pass |
| S5/O8 | stop with drive on, before HVDC: lockout (ms) | 3000 | 3000 | pass |
| T6/V5 | Pi PWM stale: drive off in the same tick | 0 | 0 | pass |
| T6/S3 | relay still monopolar 1 ms before SD = shutdown | 1 | 1 | pass |
| T6/S3 | relay switched 1 ms after SD = shutdown | 0 | 0 | pass |
| T6/N4 | mode change, footswitch held 8 s: SD = run (no restart by itself) | 0 | 0 | pass |
| T6/N4 | same: drive | 0 | 0 | pass |
| T6/N4 | fresh press after the mode change -> SD = run (ms) | 1 | 1 | pass |
| T7/S6 | 10 s after reset, footswitch held: SD = run | 0 | 0 | pass |
| T7/S6 | 10 s after reset, footswitch held: drive | 0 | 0 | pass |
| T7/S6 | stop reason after reset = boot | 1 | 1 | pass |
| T7/S6 | release + fresh press -> SD = run (ms) | 1 | 1 | pass |
| T7/N4 | press 300 ms after reset (inside the boot pause), held: SD = run | 0 | 0 | pass |
| T7/N4 | fresh press after the boot pause -> SD = run (ms) | 1 | 1 | pass |
| N4 | PiEN dropped and restored, footswitch held: drive | 0 | 0 | pass |
| N4 | same: SD = run | 0 | 0 | pass |
| N4 | Pi PWM gap, footswitch held: drive | 0 | 0 | pass |
| S6 | fault: drive off in the same tick | 0 | 0 | pass |
| S6 | 10 s after the fault cleared, footswitch held: drive | 0 | 0 | pass |
| O4 | footswitch press accepted after (ms) | 20 | 20 | pass |
| O4 | footswitch release accepted after (ms) | 3 | 3 | pass |
| O4 | 2 ms release glitch ignored (still pressed) | 1 | 1 | pass |
| O9 | PiTreatEn change accepted after (ms) | 20 | 20 | pass |
| O9 | 19 ms PiTreatEn glitch ignored | 1 | 1 | pass |
| O5 | Pi PWM 1 kHz plausible | 1 | 1 | pass |
| O5 | Pi PWM 50 Hz (lower edge) plausible | 1 | 1 | pass |
| O5 | Pi PWM 40 Hz implausible | 0 | 0 | pass |
| O5 | Pi PWM 20 kHz (upper edge) plausible | 1 | 1 | pass |
| O5 | Pi PWM 50 kHz implausible | 0 | 0 | pass |
| O5 | period 0 implausible | 0 | 0 | pass |

Rows that differ in the full-ceiling build:

| ID | Check | Got | Expected | Result |
|---|---|---:|---:|---|
| V1 | monopolar HV at Pi PWM 100 % | 5000 | 5000 | pass |
| T4/V4 | ramp 0 -> ceiling (ms) | 500 | 500 | pass |
| T4/V4 | ramp ceiling -> 0 (ms) | 500 | 500 | pass |

3. **Swept start arithmetic on the PC.** The same script checks `src/drive_wave.c`: the edges for every period of the sweep, and the sweep stepped the way the interrupt handler steps it. It runs twice, for a 600 kHz and for a 650 kHz start; both pass all 24 checks. The table is the 600 kHz run. 24 waveform checks, 0 failed.

| ID | Check | Got | Expected | Result |
|---|---|---:|---:|---|
| T9 | start period (counts; 200 = 600 kHz, 185 = 648.6 kHz) | 200 | 200 | pass |
| T9 | dead time kept during the sweep (counts) | 24 | 24 | pass |
| T9 | dead time with the 35 % fallback duty (counts) | 36 | 36 | pass |
| T9 | at the start: pulse width (counts) | 76 | 76 | pass |
| T9 | at the start: RH width equals LH width | 76 | 76 | pass |
| T9 | at the start: LH-to-RH delay (counts) | 100 | 100 | pass |
| T9 | at the start: gap LH end -> RH start | 24 | 24 | pass |
| T9 | at the start: gap RH end -> LH start (odd period: one more) | 24 | 24 | pass |
| T9 | at 240 counts: pulse width (counts) = 40.0 % | 96 | 96 | pass |
| T9 | at 240 counts: LH-to-RH delay (counts) | 120 | 120 | pass |
| T9 | at 240 counts: gap LH end -> RH start | 24 | 24 | pass |
| T9 | at 240 counts: gap RH end -> LH start | 24 | 24 | pass |
| T9 | all periods of the sweep with invalid edges, unequal widths or wrong offset | 0 | 0 | pass |
| T9 | smallest gap between the pulses over the sweep (counts) | 24 | 24 | pass |
| T9 | largest gap between the pulses over the sweep (counts) | 25 | 25 | pass |
| T9 | split updates (period and edges one step apart) with invalid edges | 0 | 0 | pass |
| T9 | smallest gap in a split update (counts) | 23 | 23 | pass |
| T9 | sweep ends at (counts) | 240 | 240 | pass |
| T9 | steps of one count | 40 | 40 | pass |
| T9 | interrupts where the sweep was more than one count behind | 0 | 0 | pass |
| T9 | largest distance from the straight line (counts) | 0 | 1 | pass |
| T9 | sweep time (microseconds; wanted 2000 to 2020) | 2013 | 2000 | pass |
| T9 | (information) interrupts used for the sweep | 138 | | |
| D3 | 45 % at 500 kHz: edges valid | 1 | 1 | pass |
| D3 | 45 % at 500 kHz: smallest gap (counts) | 12 | 12 | pass |

"Split update" means the period and the edges are one step apart for one period, which would happen if the timer took them over at different period ends. The pulses are still complete and 23 counts apart.

The complete tables print when `tools/host_test.sh` is run.

**What this proves and what not.** It proves the decisions and the tick counts of the sequencer. It says nothing about pins, timers, the real debounce on a bouncing switch, the Pi PWM capture, or anything analog. The code in `src/main.c` that applies the outputs, including the sweep's interrupt handler, has only been compiled, never run.

### First hardware results, 15 December 2026 (board on 3.3 V only)

Setup: the default build of `f1372bf` (bring-up ceiling, no swept start) flashed over J-Link, verify successful. The board is powered **only through the J-Link's 3.3 V reference pin**; no mains, so no 5 V, no 12 V, no HV. Logic analyser on the pins as in `BOARD.md`; USB oscilloscope (Hantek 6074BC, x10 probes) on LH, RH, charger output and the HV command after the analogue stage. Files: `verification/2026-12-15_3v3-only/`.

| What | Result |
|---|---|
| Firmware runs | Yes. Sequencer state OFF, last stop "boot", SD = shutdown, HVDC = off, ceiling 0.70 V, mode monopolar (PiTreatEn low), PiEN low, no Pi PWM |
| Idle levels | LH 0 V, RH low, P500 low, fault LED toggling |
| **P500 while the processor is held in reset** | **HIGH for the whole reset** (77 ms here, the time the J-Link holds it), then low again as soon as the firmware starts. This is the 10 kΩ pull-up of the V1.00 schematic, seen on the pin. `reset_la_5MHz.sr`, channel CH0 |
| LH, RH while in reset | Stay low, no edge (CH15, CH14) |
| Pi_Footswitch (P207) while in reset | Stays high |

Notes for the bench side:
- The 77 ms is set by the debugger, not by a power-on. At power-on the firmware takes the pins after the estimated 45 µs (Q-answer on early pin levels); what this capture shows is the level the board gives P500 until then, and for as long as anything holds the processor in reset.
- P014 (HVDC) and P102 (SD) are not on the logic analyser, so their level in reset is still unmeasured.
- The scope channel on the HV command reads the node after the analogue stage, which has no supply in this setup; it shows nothing useful until the board has 5 V and 12 V.
- RH idles at 0.1 to 0.3 V on the scope, LH at 0.03 V. Both are a logic low; the difference is unexplained.

#### Treatments on 3.3 V only (later the same night)

Stimulus: PiEN tied to 3.3 V; the logic analyser's two generator outputs drive the footswitch input (P410) and Pi PWM (P104, 1 kHz). Because the analyser cannot capture while it generates, **LH and RH were measured with the oscilloscope at 250 MS/s** (4 ns per sample, 8 bit, threshold 1.6 V), not with the logic analyser. Mode monopolar, 40 %, bring-up ceiling, no swept start. No 12 V, so the gate drivers and the HV supply are unpowered: these are the processor's outputs only.

**T1, first pulses of a start: pass on 11 of 11 starts** (`T1_start_250MSps.csv`, `T1_start_01.csv` to `_10.csv`).

| Quantity | Measured over the 11 starts | Intended |
|---|---:|---:|
| LH and RH before the first edge (8.2 µs visible) | 0.03 V, no edge | low |
| First LH pulse width | 797.9 to 800.9 ns | 800 ns |
| First LH rise to first RH rise | 995.5 to 998.9 ns | 1000 ns |
| First RH pulse width | 797.0 to 799.5 ns | 800 ns |
| Samples with LH and RH both high | 0 | 0 |

The first pulse is positive and complete. The polarity risk of the new start recipe (stop level low, forced buffer transfer) did not materialise.

**T2, running drive: pass** (`T2_running_250MSps.csv`, 8 periods).

| Quantity | Measured | Intended |
|---|---:|---:|
| LH width / RH width | 798.9 ns / 799.0 ns | 800 ns |
| Period | 1997.8 ns (500.6 kHz) | 2000 ns |
| LH rise to RH rise | 996.4 ns | 1000 ns |
| Gap LH end to RH start / RH end to LH start | 197.4 ns / 202.4 ns | 200 ns |
| Samples with both high | 0 of 4096 | 0 |
| High level LH / RH | 3.39 V / 3.17 V | |

The 0.1 % offset in all times is the internal oscillator. The 5 ns difference between the two gaps is constant; whether it is in the processor or in the two probes is not determined.

**Behaviour, read from the firmware's state over J-Link** (not timed; each line is a reading about a second after the action):

| Action | Result |
|---|---|
| Press with PiEN high and Pi PWM 75 % | RUN, SD = run, HVDC on, command at target 0.35 V, PWM-DAC 7.0 % |
| Pi PWM changed while running: 99 %, 50 %, 60 % | Target and applied 0.69 V (13.7 %), 0.00 V (0 %), 0.14 V (2.8 %); the drive keeps running at 50 % |
| Release | Stop reason "footswitch", all off, 3 s pause counting down |
| Pi PWM removed while running | Stop reason "PiPWM", all off, pause |
| Pi PWM back, footswitch still held, pause over | No start (needs a fresh press) |
| Released 0.5 s and pressed again inside the pause, held beyond it | No start |
| Released and pressed after the pause | Start |

**Pi PWM at exactly 100 % stops the treatment, but the Pi does not send that.** A constant high level has no edges, so the firmware sees "no Pi PWM" after 50 ms and stops with reason "PiPWM"; 99 % works and gives 0.69 V. The July 2026 measurements with the production Pi (`BOARD.md`, monopolar table) show what the Pi sends: **99.0 % at app intensity 100 %**, 94.0 % at 90 %. So full intensity is a real PWM and gives 98 % of the ceiling (0.69 V of 0.70 V with the bring-up ceiling, 4.9 V of 5.0 V with the full one). T8 as written ("Pi PWM 100 % gives 14 %") can only be shown with a generator at 99 %: measured 13.7 %. No firmware change proposed. If the last 2 % matter, the mapping could treat 99 % as full scale; say so if you want that.

#### Swept start on hardware (T9, same setup, build with `-DSTART_SWEEP_ENABLE=1`)

**A fault was found and fixed first.** In the first version the sweep never advanced: the drive started at 600 kHz and stayed there for the whole treatment. Cause: the handler only wrote when it found the counter in the first half of a period, and it never does, because the interrupt path of the vendor library takes longer than half a period (the handler arrives up to 233 counts into a period). The handler now computes first, waits for the period end if fewer than 48 counts are left, and writes the four values back to back. The PC test could not have found this; it models the arithmetic, not the arrival time. The swept start was and is off in a normal build.

After the fix, oscilloscope on LH and RH, monopolar, 40 %, start 600 kHz, `START_SWEEP_MS` = 2 (`T9_sweep_*.csv`):

| Quantity | Measured | Intended |
|---|---:|---:|
| LH and RH before the first edge | 0.03 V, no edge | low |
| First four periods | 1665 to 1668 ns (200 counts) | 1666.7 ns |
| First four LH / RH pulse widths | 632 to 634 ns | 633.3 ns (76 counts) |
| LH rise to RH rise, first periods | 830 to 832 ns | 833.3 ns |
| Gap LH end to RH start / RH end to LH start, first periods | 198 ns / 203 ns | 200 ns (24 counts) |
| Gap LH end to RH start over the first 82 µs (49 periods, 25 MS/s) | mean 199 ns, 188 to 201 ns | 200 ns |
| Samples with LH and RH both high, all captures | 0 | 0 |
| Period against time, 0.05 to 1.6 ms (frequency from the spectrum, 16 points) | 0.1 to 0.8 counts below the straight line | on the line, at most 1 count behind |
| Frequency at 1.86 ms | 508 kHz | 506 kHz |
| After the sweep | 500.9 kHz, both widths 798 ns, 996 ns apart, gaps 197 / 202 ns | as the base build |
| Sweeps completed / started (firmware counters) | 5 / 5, period 240 counts at the end | |
| Steps that had to wait for a period end | 6 of 40 per sweep | |

What this does and does not show:
- The start and the sweep are one event: the first pulse is already at 600 kHz with the 24-count gap, and the period grows from there along the intended line to 500 kHz in 2 ms.
- **The gap is measured at full resolution only at the start and after the end.** For the first 82 µs it is measured at 40 ns per sample (the 188 ns minimum is within that resolution). Between 82 µs and 2 ms only the frequency is measured, not the gap: the oscilloscope stores 4096 samples per capture and cannot trigger later in the sweep. A logic analyser capture of a whole sweep at 100 MHz or more is still needed for "no step shortens the gap"; it needs a Pi PWM source other than the analyser itself.
- Each single step (one count, 8.3 ns) is below what these captures resolve; the staircase is confirmed as a line, not step by step.

#### Sequence times and the whole sweep, on the logic analyser

The analyser can capture while it generates, if both are done in one program (`tools/la_pwm`, new). That gave the two measurements the oscilloscope could not.

**S1 and S4, one complete start and stop, default build, 2 MHz** (`S1_S4_sequence_2MHz.raw.gz`). Reference t0 is the falling edge of Pi_Footswitch (P207), which the firmware switches in the tick in which the debounced press is accepted; SD itself is not on the analyser.

| Step | Measured | Intended |
|---|---:|---:|
| t0 to first LH/RH pulse | 99.96 ms | 100 ms (`T_SD_SETTLE_MS`) |
| First LH/RH pulse to first P500 pulse | 21.97 ms | 20 ms to HVDC, first command step 1 ms later, visible in the next 1 ms period |
| P500 period | 0.9995 ms | 1 ms |
| P500 high time, pulse by pulse | 2, 4, 6 … 68 µs, then 69 to 70 µs | +2 µs per ms (10 mV per ms = full scale in 500 ms), up to 70 µs (0.35 V) |
| Time to reach the target | 35 ms | 35 ms |
| Release accepted (P207 rises) to last LH edge / last RH edge / P500 low | 6 µs / 9 µs / 13 µs | same 1 ms tick |
| LH and RH during the run | 500 kHz throughout, 40 % | |

So the start order and times are as specified, the ramp is linear from zero, and at a stop the drive and the command pin go off within 13 µs of each other. HVDC and SD are not on an instrument; their timing is inferred from P500 (which the firmware connects to its timer in the tick in which it switches HVDC on).

**T9, one whole swept start, 100 MHz, 22142 consecutive periods** (`T9_sweep_whole_100MHz.raw.gz`; resolution 10 ns, one timer count is 8.3 ns).

| Quantity | Measured | Intended |
|---|---:|---:|
| Both outputs before the first edge (35.9 ms recorded) | no edge | low |
| Period at 0 / 0.4 / 0.8 / 1.2 / 1.6 / 2.0 ms (means over 0.1 ms, in counts) | 200.4 / 208.3 / 216.5 / 224.3 / 232.2 / 239.6 | 201 / 209 / 217 / 225 / 233 / 240 |
| Sweep reaches the steady period | 2.03 ms | 2.0 to 2.02 ms |
| Gap first-to-second pulse, whole sweep | 190 to 200 ns | 200 ns (24 counts) |
| Gap second-to-first pulse, whole sweep | 190 to 210 ns | 200 or 208 ns (24 or 25 counts) |
| Difference between the two pulse widths, any period | at most 10 ns | 0 |
| Largest change of the period from one period to the next | 20 ns (two samples) | 8.3 ns |
| Period ever falling back during the sweep | no | no |
| Samples with both outputs high | 0 of 8 million | 0 |
| After the sweep | 1999 ns, both widths 800 ns, 999 ns apart, gaps 199 ns | 500 kHz, 40 % |

This closes the point left open above: no step of the sweep shortens the gap or lets the pulses overlap, within the 10 ns resolution. T9 passes on this setup.

**The LH/RH labels of one instrument are swapped.** On the oscilloscope the probe labelled LH pulses first; on the analyser CH14 pulses first, which `BOARD.md` lists as RH. The firmware pulses LH (P401) first. One of the two instruments is connected the other way round; none of the results above depends on it, but it should be settled before anything is concluded about which transistor switches first.

**Not measured in this session:**
- SD (P102) and HVDC (P014) as pins: not on any instrument; their state above is the firmware's own.
- The HV command as a voltage: the analogue stage has no supply.
- Bipolar mode and the mode change (PiTreatEn is not driven), PiEN removal (tied high), the fault input.
- One electrical observation: pressing the real footswitch by hand put a spike of several volts, shorter than a microsecond, on all four oscilloscope channels at once, and once all three USB instruments dropped off the computer at the moment of a press. With the electronic press there is no spike. Not investigated.

### First mains power-on, 15 December 2026 (J-Link removed, default build, no treatment started)

Oscilloscope free-running at 12.5 kS/s on LH, RH, charger output (no cell fitted) and the HV command after the analogue stage; x10 probes. Captures are back to back with about 55 ms unrecorded between them. Files: `verification/2026-12-15_mains/` (`poweron.png` shows it at a glance).

**The HV command is not zero while the board powers up.**

| Phase | HV command (control voltage to the HV supply) |
|---|---|
| Mains off | 0.00 V |
| Supplies coming up, logic supply not yet up | steps to 0.60 V, settles at 0.28 V, stays there for about 0.35 s |
| The moment the logic supply comes up (LH/RH leave their unpowered level) | **spike to 2.26 V**, above 1 V for 8.8 ms |
| After the spike | below 0.2 V 11 ms after the peak, below 0.1 V after 15 ms, then 0.06 V |
| Idle | 0.06 V |

This is the reset-state level of P500 (pull-up, seen on the pin in the 3.3 V test above) reaching the supply's control input before the firmware holds the pin low. The firmware cannot shorten it: it happens before and while the processor leaves reset. 2.26 V is a command for about 96 V at your 42.6 V per volt. **Whether the HV supply acts on it depends on HVDC (P014, also pulled up in the V1.00 schematic) and on how fast the supply follows; neither is measured.** This needs a look at the bus voltage during power-on before the transformer is trusted at switch-on, and probably a hardware change (pull-down instead of pull-up on P500 and P014).

Other observations at power-on and power-off:
- LH and RH: no pulse, no edge other than the supply coming up.
- Charger output without a cell: overshoots to 4.9 V for about 20 ms when it starts, then 4.05 V. At power-off it falls to 1.3 V within 0.3 s and decays slowly from there.
- **Power-off (corrected after three more cycles): the HV command rises to 0.38 V for about 0.29 s at the moment of switching off.** The processor pin is high for 172 ms then (processor already in reset, analogue supplies still up for about 4 s). The first recording missed it.
- **Repeatability, 4 power cycles:** spike at power-on 2.26, 2.26, 2.29 V (one cut off by the capture), above 1 V for 8.8 to 9.0 ms; pin high 4.6 ms at every power-on and 172 ms at every power-off.
- One switch-on showed a single 0.2 ms sample of 1.3 V on LH and 1.0 V on RH. Too short to resolve at this sample rate; needs a faster capture triggered on the supply.

### HV command as a voltage, on mains without the RF board (15 December 2026)

Default build, bring-up ceiling, monopolar, treatments started with the analyser as footswitch and Pi PWM. Scope on the HV command after the analogue stage (6 mV per step). This answers part of your Q2.

| Pi PWM | Firmware command | PWM-DAC duty | Measured voltage |
|---:|---:|---:|---:|
| none / idle | 0 | pin low | 0.05 V |
| 50 % | 0.00 V | 0 % | 0.05 V |
| 60 % | 0.14 V | 2.8 % | 0.19 V |
| 75 % | 0.35 V | 7.0 % | 0.39 V |
| 99 % | 0.69 V | 13.7 % | 0.72 V |

- **Scale: 49 mV per percent of duty, so 4.9 V at 100 %** (the firmware assumes 5.0 V), linear over this range, plus an offset of 0.05 V that is also there at idle. Scope gain is good to about 3 % and its zero is not calibrated, so the offset may partly be the scope. Only the lowest 14 % of the range is covered.
- Ripple at 1 kHz: 0.06 V peak to peak at 0.72 V.
- **Start:** the voltage follows the firmware ramp with about 4 ms delay (95 % at 92 ms after the first LH pulse; the firmware ramp ends at 91 ms).
- **Stop:** 50 % after 5 ms, 10 % after 10 ms, 2 % after 14 ms. The firmware drops the pin at once; this is the filter.
- **Power cycle on the pin itself** (analyser): P500 is high for 4.6 ms at power-on, which is the 2.26 V spike after the filter, and for 172 ms at power-off, where no command voltage results.

The HV supply's output was not measured. With the RF board absent the supply still received these commands.

### Joined unit, dry run with the real Pi (22 December 2026, answer to bench note 7)

Setup: main board, Raspberry Pi with the production app, HV supply (mains OFF), Rev A RF driver board. J-Link unplugged, analyser generator outputs not connected. **The footswitch was a jumper pushed on and off by hand, not the pedal.** Two analyser recordings of all 16 channels: 300 s at 100 kHz (mode change and six presses) and one start at 10 MHz. Files: `verification/2026-12-22_joined-dry-run/`.

#### 1. Channel map

Each wire was identified by its signature. **CH0, CH1 and CH8 to CH15 are where `BOARD.md` has them; nothing was swapped.** Four more wires carry signals that were not documented.

| Channel | Signal | Signature |
|---|---|---|
| CH0 | P500, HV command PWM | 1 kHz PWM, present only during a treatment |
| CH1 | LED | toggles every 10.5 ms all the time (see note) |
| CH2 | HVDC (P014), new | high 20 ms after the first LH/RH pulse, low at the stop |
| CH3 | SD (P102), new | low 100 ms before the first pulse, high 100 ms after the stop |
| CH4 | footswitch input (P410), new | as CH13, 20 ms earlier at a press and 2 to 2.5 ms earlier at a release, with contact bounce |
| CH5 | debug UART TX (P302), new | decodes at 115200 baud as the firmware's status line, one line every 280 ms |
| CH6, CH7 | not identified | constant high |
| CH8 | PiTreatEn | high while the app was in bipolar mode |
| CH9 | PiEN | see 2 |
| CH10 | PiSounder | pulses of 0.3 s and 0.6 s |
| CH11 | Pi PWM | 1 kHz, duty follows the slider |
| CH12 | Pi_Temp_OS | constant low (not over temperature) |
| CH13 | Pi_Footswitch (P207) | debounced copy of CH4 |
| CH14, CH15 | the 500 kHz pair | CH14 pulses first, CH15 1000 ns later |

- **Which of CH14 and CH15 is LH is not settled.** `BOARD.md` has CH14 = RH, and the firmware pulses LH first. Either the two analyser wires are crossed or the labels are. Same open point as on 15 December (scope and analyser disagreed). It does not affect any time below.
- LED: the main loop toggles it every pass (10.5 ms, 27 ms when a status line is sent). `BOARD.md` still describes a 5 Hz blink; the document is out of date, the firmware is as built.

#### 2. What the Pi sends

**Pi PWM: 1000.0 Hz** (periods 998.7 to 1001.3 µs at 10 MHz sampling). Duty against the app's slider:

| Mode | Slider | Pi PWM duty | P500 duty, settled | Firmware's own figure (UART) |
|---|---:|---:|---:|---|
| Bipolar | 20 % | 57.0 % | not settled (treatment lasted 0.12 s) | |
| Bipolar | 50 % | 67.0 % | 24.1 % | |
| Monopolar | 20 % | 59.0 % | 2.4 % | |
| Monopolar | 50 % | 74.0 % | 6.7 % | PiPWM=73.9 %, target 334 mV, DAC=6.6 % |
| Monopolar | 100 % | 99.0 % | 13.7 % | |
| Monopolar | 0 % | no PWM, line low | no treatment | |

So the range is 57 to 99 % over the settings tried, and nothing at 0 %. This agrees with the July figures in `BOARD.md` (bipolar about 50 % + 0.35 x slider, monopolar about 50 % + 0.5 x slider, 99.0 % at full).

**PiEN is not a standing enable. The Pi raises it for each press.** In 9 of 9 presses PiEN rose 100 to 101 ms after Pi_Footswitch went low, and the Pi PWM started 0.2 to 1.0 ms after PiEN. After a release PiEN fell 100 to 101 ms after Pi_Footswitch went high, and the Pi PWM stopped within 0.1 ms of PiEN. (Once the contact closed again for 63 ms right after the release; PiEN then fell 101 ms after the second release and the Pi PWM had stopped 54 ms earlier.) Between presses PiEN is low and there is no Pi PWM. Consequence: the firmware's treatment permit arrives about 100 ms after the debounced press, and the Pi's reaction time is part of every start.

At 0 % the Pi raises PiEN but sends no PWM; the firmware does not start (as specified: no Pi PWM, no permit).

#### 3. Start and stop with the real Pi

One start at 10 MHz (monopolar, slider 50 %), times from the footswitch input going low for good:

| Event | Time | Step | Specified |
|---|---:|---:|---|
| Footswitch input low (after 18 ms of bounce and one 100 ns spike) | 0 | | |
| Pi_Footswitch (P207) low | 19.7 ms | 19.7 ms | 20 ms debounce |
| PiSounder high, then PiEN high | 120.3 ms, 120.4 ms | 100.7 ms | Pi's reaction |
| First Pi PWM edge | 120.8 ms | 0.5 ms | |
| SD low | 122.5 ms | 2.1 ms after PiEN | at once when the permit is there |
| First pulse of the pair | 222.3 ms | 99.81 ms after SD | 100 ms |
| HVDC high | 242.2 ms | 19.96 ms after the first pulse | 20 ms |
| First P500 pulse (2 µs wide) | 244.2 ms | 2.0 ms after HVDC | |
| P500 at its final duty (6.68 %) | 277 ms | +2 µs per pulse, 33 ms | 500 ms for full scale |

- **First pulses:** 500 kHz from the first period (2000 ns at 100 ns resolution; mean over the first 50 periods 501.0 kHz), first pulse complete, 800 ns wide; the second channel follows 1000 ns later; the two were never high together in 1.2 million periods.
- The four slower starts in the 100 kHz recording agree: Pi_Footswitch to HVDC 222.6 to 222.8 ms, SD to HVDC 119.8 to 119.9 ms.

Stops, five in the 100 kHz recording (10 µs resolution): **the last LH/RH pulse, the last P500 pulse and HVDC low all fall in the same sample as Pi_Footswitch going high** (P500 and HVDC within 0.02 ms). SD goes high 99.8 to 99.9 ms later. The footswitch input itself rises 2.0 to 2.5 ms before that (release debounce 3 ms nominal). A stop was not captured at 10 MHz; the press came late in the 15 s window.

#### 4. Which build is on the board

Read from the board's own UART status line and from the pulses, not from the records:

| | Found | Evidence |
|---|---|---|
| Ceiling | **bring-up, 700 mV** | UART `CEIL=700mV`; P500 13.7 % at Pi PWM 99 % |
| Swept start | **off** | first period 2000 ns (a sweep would start at 1667 ns); UART `PER=240` |
| Firmware | Rev A sequencer of this branch | status line has the fields `ARM`, `SEQ`, `STOP`, `LOCK`; the times above |
| Commit | **a default build of `f1372bf` or of `d695e76`; cannot be told apart** | the two differ only in the sweep handler, which is not compiled into a default build. The status line carries no commit. Nothing was flashed since 15 December |

If the commit has to be certain, the next build should print its git hash in the boot line; say so if you want that.

#### 5. Observations for the bench side

- **An interrupted contact after the drive has started costs the whole treatment.** With the hand-held jumper almost every press had a first contact of 60 to 350 ms, a gap of 50 to 280 ms and then the steady contact. The gap is far longer than the 3 ms release debounce, so the firmware sees a release. In three presses the gap came before the Pi had raised PiEN: nothing had started, and the treatment ran normally on the second contact. In two (bipolar 20 %, monopolar 100 %) the drive was already running: it stopped after 0.12 s and 0.26 s, and the second contact, inside the 3 s restart pause, was discarded as specified (bench note 4). The jumper was then held for 15 s and 7 s with no output, while the Pi kept PiEN high and the Pi PWM running. This is the specified behaviour and the cause here is the jumper. Whether the real pedal makes a clean contact is not known; it should be looked at on CH4 before the rule is judged.
- **A release during the 100 ms SD wait restarts without the pause.** In one press the contact opened 60 ms after SD went low, before the first pulse. SD went high 100 ms after that release and low again 1 ms later for the new start, and the treatment began about 160 ms later than the first attempt would have. No LH/RH pulse came out in between. Is "no pause when the drive never ran" what you want? It is what the sequencer does today.
- The Pi does not show the user that a press was discarded (PiEN high, PWM running, sounder as usual). Not a firmware matter, but the Pi cannot know: there is no "RF active" line (see O2).
- P500 pull-up not reworked, as decided: nothing new measured about that here.

### Joined unit, treatments (22 December 2026, 02:45 to 03:05)

Same setup, channels and build as the dry run above. Four consecutive analyser recordings of 300 s at 100 kHz (10 µs resolution). Clock times are the PC's, good to about 0.3 s; the bench scope's clock may differ by a constant. Files: `verification/2026-12-22_joined-treatments/`. All presses monopolar. The contact was clean in every press (one edge each way).

**The press at about 02:41 (20 %) is not recorded here.** Recording began at 02:45:04.

| # | Press (Pi_Footswitch low) | Slider | Pi PWM | PiEN after press | First pulse after press | HVDC after press | P500 settled | Treatment (HVDC high) | Release (Pi_Footswitch high) | Pedal release to drive off | Bench record |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|---|
| 1 | 02:45:20.81 | 50 % | 74.0 % | 100.9 ms | 202.7 ms | 222.7 ms | 6.67 % | 12.76 s | 02:45:33.80 | 2.18 ms | "02:45 (50 %)" |
| 2 | 02:45:35.96 | 50 % | 74.0 % | 100.2 ms | none | none | | **discarded** | 02:45:38.27 | | |
| 3 | 02:47:07.57 | 100 % | 99.0 % | 100.3 ms | 201.9 ms | 221.9 ms | 13.71 % | 10.78 s | 02:47:18.58 | 2.88 ms | |
| 4 | 02:49:37.43 | 100 % | 99.0 % | 100.8 ms | 202.8 ms | 222.8 ms | 13.67 % | 8.76 s | 02:49:46.42 | 2.22 ms | "02:49 (100 %)" |
| 5 | 02:51:51.94 | 100 % | 99.0 % | 100.5 ms | 202.8 ms | 222.8 ms | 13.69 % | **74.00 s** | 02:53:06.17 | 2.80 ms | "75 s hold, 02:53" |
| 6 | 02:56:18.59 | 20 % | 59.0 % | 100.3 ms | 201.9 ms | 221.8 ms | 2.46 % | 9.52 s | 02:56:28.33 | 2.58 ms | |
| 7 | 02:56:33.26 | 20 % | 59.0 % | 100.3 ms | 201.7 ms | 221.7 ms | 2.50 % | 4.38 s | 02:56:37.87 | 2.11 ms | "second press on a charged bus, 02:56" |
| 8 | 02:56:41.33 | 20 % | 59.0 % | 101.0 ms | 202.8 ms | 222.7 ms | 2.46 % | 6.02 s | 02:56:47.57 | 2.25 ms | |
| 9 | 02:56:51.22 | 20 % | 59.0 % | 100.2 ms | 202.0 ms | 222.0 ms | 2.49 % | 5.48 s | 02:56:56.92 | 2.50 ms | |

- **Start, all 9:** the footswitch input goes low 19.1 to 19.5 ms before Pi_Footswitch (debounce); SD goes low 1.5 to 2.4 ms after PiEN; first pulse 99.8 to 100.0 ms after SD; HVDC 20.0 ms after the first pulse. From the pedal to the first pulse: 221 to 222 ms, of which 100 ms are the Pi.
- **Stop, all 9:** the last drive sample, the last P500 pulse and HVDC low are in the same 10 µs sample as Pi_Footswitch going high (P500 and HVDC within 0.02 ms; once the last drive sample is 0.04 ms earlier, which is the 100 kHz sampling of an 800 ns pulse). SD goes high 99.8 to 100.0 ms later, PiEN low 100.4 to 101.1 ms later. **Pedal release to drive off: 2.1 to 2.9 ms** (the release debounce, nominally 3 ms).
- **Press 2 was discarded, as specified.** It began 2.17 s after the stop of press 1, inside the 3 s restart pause, and was held for 2.3 s. No SD, no pulse, no HVDC. The Pi raised PiEN and sent its PWM as for any press.
- Presses 7, 8 and 9 began 4.9 s, 3.5 s and 3.7 s after the previous stop and all ran. Press 7 is the shortest interval that started a treatment.
- The 74 s treatment: Pi PWM, P500 duty and the drive are steady from start to end; no interruption.
- The P500 duty is the same as in the dry run for the same slider value (2.4 / 6.7 / 13.7 %).

#### Pins while the processor is not running (found in the fourth recording)

The board was switched off at 03:01:57.75 and came back at 03:02:39.92; a J-Link is on the PC's USB since then. What the analyser shows:

| Time | Processor | P500 | HVDC (P014) | SD (P102) | LH/RH |
|---|---|---|---|---|---|
| 03:01:57.75, power going down | stops (LED and UART end) | high for 61 ms | high for 56 ms | low | low |
| until 03:02:39.92 | off | low | low | low | low |
| 03:02:39.92, power coming up | in reset for 6 ms | high for 6 ms | high for 6 ms | low | low |
| the next 0.43 s | runs (LED, UART) | low | low | high | low |
| from 03:02:40.35, still so at 03:05:50 | stopped | **high** | **high** | **low** | low |

**Whenever the processor is not driving its pins, the three lines read "HV supply enabled, full command, driver not shut down".** For P500 this was known (pull-up, findings of 15 December). For HVDC and SD it is new: they could not be seen before today, when those two wires were found on the analyser. LH and RH stay low in every one of these states, so no RF is driven; what the HV supply does with "enabled, full command" for 6 ms, 60 ms or as long as a debugger holds the processor is for the bench side to say. I have not established what pulls HVDC high and SD low (parts on the RF board or the HV supply, or the levels of unpowered inputs seen by the analyser); the HV supply's and RF board's own supplies were not known to me at these moments.

I do not know why the processor stopped 0.43 s after power came back; nothing was run on the J-Link from this side. It matches a debugger holding the processor.

#### Boot line

The UART boot text has a third line, for example
`Build: git e845a13, HV_MONO_FULL_CEILING=0 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2`.
The hash is the commit that was built; `+dirty` after it means uncommitted changes (`tools/git_rev.py`). It is printed once, at start-up, so it has to be caught at power-on. Not yet seen on hardware.

### Swept-start build on the board (22 December 2026, 03:15 to 03:27)

**Flashed:** commit `c859d80` built with `-DSTART_SWEEP_ENABLE=1` and nothing else changed. Martin confirmed before the flash that the main board was separated from the RF driver board and the HV supply, all mains off. J-Link: `Programming flash ... Done`, `O.K.`, `Verify successful.` (The first attempts failed because the probe did not answer while the Pi was connected; with the Pi disconnected and the probe replugged it worked at once.)

**Boot line read from the UART after a reset** (`boot_reset_2MHz_4s.raw.gz`):

```
Rev A sequence: monopolar HV ceiling 700mV (BRING-UP), bipolar 2500mV, mono duty 40.0%, slew 500ms full scale, drive-before-HV 20ms, pause 3000ms, swept start ON (mono, sweep to 500 kHz)
Build: git c859d80, HV_MONO_FULL_CEILING=0 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2
```

In that reset (79 ms, held by the debugger) P500 and HVDC read high and SD low **with the Pi disconnected and, as confirmed, the RF board and HV supply disconnected**. So this pattern comes from the main board itself or from how the analyser reads undriven pins, not from the RF board. Which of the two is not established; a voltmeter or the scope on P014 and P102 during a held reset would settle it.

**Starts with the real Pi and footswitch**, monopolar, slider 20 % (Pi PWM 59.0 %, P500 2.48 %), analyser at 10 MHz in consecutive 15 s files (100 ns per sample; one timer count is 8.3 ns, so single periods read 1600 or 1700 ns and the figures below are means). Whether the RF board and HV supply were connected again for these presses was not recorded on this side.

| # | Start (PC clock) | First 10 periods | at 0.5 ms | at 1.0 ms | at 1.5 ms | at 2.0 ms | at 2.5 ms | 2000 ns reached at | Ran |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | 03:25:38.7 | 1660 ns (602 kHz) | 1742 | 1825 | 1908 | 1992 | 1998 | 2.00 ms | 7.28 s |
| 2 | 03:25:50.7 | 1670 ns (599 kHz) | 1746 | 1829 | 1909 | 1994 | 1996 | 2.00 ms | about 5.6 s (over a file boundary) |
| 3 | 03:26:06.4 | 1670 ns (599 kHz) | 1744 | 1827 | 1910 | 1992 | 1996 | 2.00 ms | 2.6 to 3.4 s (stop fell between two files) |
| 4 | 03:26:14.1 | 1660 ns (602 kHz) | 1745 | 1828 | 1908 | 1992 | 1998 | 2.00 ms | 2.22 s |

- **4 of 4 recorded starts sweep.** The expected line is 1667 ns at the start and 2000 ns after 2 ms, i.e. 1750 / 1833 / 1917 ns at 0.5 / 1.0 / 1.5 ms; measured 4 to 9 ns below that, within the resolution. After the sweep the period never falls below 2000 ns again (to the 100 ns resolution).
- The two outputs were never high together in any file. Pulse widths in the first 3 ms 600 to 900 ns, gaps 100 to 300 ns: at 100 ns per sample this only says "about 200 ns"; the constant gap over a whole sweep was measured at 100 MHz on 15 December (T9) and was not repeated here.
- The sequence is as in the default build: PiEN 101 ms after Pi_Footswitch, SD 1.8 to 2.9 ms after PiEN, first pulse 99.9 ms after SD, HVDC 20.0 ms after the first pulse; at a stop the drive and HVDC go off within 10 µs of Pi_Footswitch, SD 99.9 ms later.
- One press (03:25:58.2), 1.83 s after the stop of start 2, was discarded as specified and held 6.6 s without output. The next press, 1.6 s after that release, ran.
- A start that fell into one of the 0.8 s gaps between files would not show. None is suspected: the levels at each file boundary continue from the file before.

### Full-ceiling build on the board (22 December 2026, 03:40)

**Decision:** Martin, as owner, on 22 December: full 5.0 V monopolar ceiling on the joined unit, together with the swept start. The request reached the firmware side as text pasted by Martin; nothing on `origin/bench` records it yet (latest entry: note 7). The condition written into `platformio.ini` (bench reply O11: do not use the full ceiling before 40 % duty has been measured above 150 V of bus) was pointed out before flashing and is still open; Martin confirmed the flash with it open.

**Build:** commit `2c93180`, `-DSTART_SWEEP_ENABLE=1 -DHV_MONO_FULL_CEILING=1`, nothing else changed (40 % monopolar duty, 600 to 500 kHz in 2 ms with constant gap, slew 500 ms full scale, 3 s restart pause). `platformio.ini` itself is unchanged: a plain `pio run` still gives the bring-up ceiling without the sweep. PC test: 24 waveform checks, 0 failed.

**Flash:** Martin confirmed the main board separated from the RF driver board and the HV supply, mains off. First J-Link attempt: communication timeout, verify failed. Second attempt: `Programming flash ... Done`, `O.K.`, `Verify successful.`

**Boot line, verbatim from the UART after a reset** (`verification/2026-12-22_full-ceiling-2c93180/boot_reset_2MHz_4s.raw.gz`):

```
RA6T1 debug console (SCI2 @ 115200) up
Rev A sequence: monopolar HV ceiling 5000mV (FULL), bipolar 2500mV, mono duty 40.0%, slew 500ms full scale, drive-before-HV 20ms, pause 3000ms, swept start ON (mono, sweep to 500 kHz)
Build: git 2c93180, HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2
```

Status lines after it: `CEIL=5000mV`, `SD=1 HVDC=0 drv=0`.

**Expected P500 duty** from the mapping measured with the bring-up ceiling: about 17.6 / 48 / 98 % at slider 20 / 50 / 100 %.

#### Treatments with the full ceiling (22 December 2026, 04:03 to 04:38)

Real Pi and footswitch, monopolar, analyser at 100 kHz in consecutive 300 s files (`verification/2026-12-22_full-ceiling-2c93180/`). Clock times are the PC's, good to about 0.3 s. Whether the RF board and the HV supply were connected and powered was not recorded on this side. The slider column is derived from the Pi PWM with the Pi's mapping (50 % + 0.5 x slider, 99 % at full); the value shown by the app was not reported to me.

| # | Press (Pi_Footswitch low) | Slider | Pi PWM | P500 settled | PiEN after press | First pulse after press | HVDC after press | Treatment (HVDC high) | Release (Pi_Footswitch high) | Pedal release to drive off |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|
| 1 | 04:04:06.59 | 20 % | 59.0 % | 17.81 % | 100.4 ms | 201.9 ms | 221.9 ms | 60.93 s | 04:05:07.74 | 2.11 ms |
| 2 | 04:05:21.56 | 30 % | 64.0 % | 27.80 % | 100.7 ms | 202.9 ms | 222.9 ms | 56.31 s | 04:06:18.09 | 2.27 ms |
| 3 | 04:07:18.76 | 30 % | 64.0 % | 27.81 % | 101.0 ms | 203.0 ms | 222.9 ms | 30.62 s | 04:07:49.61 | 2.50 ms |
| 4 | 04:09:00.71 | 40 % | 69.0 % | 37.80 % | 101.0 ms | 202.8 ms | 222.8 ms | 38.32 s | 04:09:39.25 | 2.88 ms |
| 5 | 04:12:49.25 | 50 % | 74.0 % | 47.80 % | 101.2 ms | 203.8 ms | 223.7 ms | 66.76 s | 04:13:56.23 | 2.54 ms |
| 6 | 04:15:59.05 | 60 % | 79.0 % | 57.81 % | 100.3 ms | 201.9 ms | 221.8 ms | 28.09 s | 04:16:27.37 | 1.97 ms |
| 7 | 04:17:44.85 | 70 % | 84.0 % | 67.83 % | 100.4 ms | 202.8 ms | 222.8 ms | 34.22 s | 04:18:19.29 | 2.70 ms |
| 8 | 04:20:03.21 | 80 % | 89.0 % | 77.76 % | 100.3 ms | 201.9 ms | 221.9 ms | 29.39 s | 04:20:32.82 | 2.40 ms |
| 9 | 04:27:22.95 | 100 % | 99.0 % | **97.77 %** | 100.8 ms | 202.9 ms | 222.8 ms | 30.92 s | 04:27:54.09 | 2.12 ms |
| 10 | 04:33:30.59 | 100 % | 99.0 % | **97.79 %** | 100.5 ms | 202.8 ms | 222.7 ms | 62.53 s | 04:34:33.35 | 1.98 ms |

- **P500 against the expectation (about 17 / 48 / 98 % at slider 20 / 50 / 100 %): 17.8 / 47.8 / 97.8 %.** Over the whole range the duty rises by 10.0 points for every 5 points of Pi PWM, without a kink.
- **Ten presses, ten treatments. No press was discarded and no treatment ended before the release.** The shortest interval between a stop and the next press was 13.8 s (2 after 1).
- **Stop, all ten:** HVDC low and the last P500 pulse within 0.02 ms of Pi_Footswitch going high; SD high 99.8 to 99.9 ms later; PiEN low 100.1 to 101.9 ms later. "Pedal release to drive off" in the table is the time from the footswitch input going high to Pi_Footswitch going high (the release debounce), because the drive ends in the same sample as Pi_Footswitch.
- **The moment of the last LH/RH pulse cannot be read better than about 0.5 ms from these files.** At 100 kHz the 500 kHz pulses alias into runs of equal samples up to 0.5 ms long, so "last high sample" is not the last pulse. HVDC and P500 are exact to 10 µs. A stop at 10 MHz was captured this morning with the bring-up build (drive off within 10 µs of Pi_Footswitch).
- **The sweep cannot be seen at 100 kHz.** That it is in a build of this source was shown at 10 MHz with `c859d80`; this build differs from it only in the ceiling switch and its boot line says `START_SWEEP_ENABLE=1`. It was not measured again with `2c93180`.
- Treatments 5 and 7 run over a change of file; HVDC is high at the end of one file and at the start of the next, with 8 to 15 ms not recorded in between.
- The footswitch input shows a few edges shorter than the debounce at some releases (four within 10 µs at the release of treatment 2, for example). None reached Pi_Footswitch.
- No mode change, no power interruption, Pi_Temp_OS low throughout.

### Release files for the customer (answer to bench note 10, 22 December 2026)

**Files, commit `474d477` on `rev-a-transformer`:**

| File | SHA-256 |
|---|---|
| `firmware/skinbase_main_RevA_5V0_sweep.hex` | `0b8ded0ef3d8ba94e9f5381be1edf7f3ec695d37f82050173807851a9c90fabf` |
| `firmware/skinbase_main_RevA_5V0_sweep.srec` | `251e7673051a352e69144eb436b593a8ea08c7b448d12929d5601133dc74ae04` |

- **Source and flags:** commit `2c93180`, `-DSTART_SWEEP_ENABLE=1 -DHV_MONO_FULL_CEILING=1` (given as `PLATFORMIO_BUILD_FLAGS`), nothing else changed. Since `2c93180` only documents, recordings, analysis scripts and these files have been committed; no source file.
- **Not rebuilt, on purpose.** Both files were made with `objcopy` (as in `firmware/README.md`) from the ELF of the build of 03:39 on 22 December, the one that was flashed and ran the ten full-ceiling treatments. Converted back to binary, each file is byte for byte the image that was flashed. A rebuild at the present head would be the same code but would print another hash in the boot line than the board that was tested.
- **Option record at `0x0400`:** `FFFFFFFF FFFDFFFF` in both files (line 65 of the `.hex`, line 66 of the `.srec`).
- **Boot text of this build**, as read from the board:

```
RA6T1 debug console (SCI2 @ 115200) up
Rev A sequence: monopolar HV ceiling 5000mV (FULL), bipolar 2500mV, mono duty 40.0%, slew 500ms full scale, drive-before-HV 20ms, pause 3000ms, swept start ON (mono, sweep to 500 kHz)
Build: git 2c93180, HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2
```

- `firmware/firmware.hex` and `firmware.srec` are left in place; `firmware/README.md` says they are the July 2026 firmware with the duty table for the original transformer and must not be used with the Rev A transformer, names the two new files as the Rev A hand-off files and gives the boot text.

#### The flashing instructions for the customer: what is wrong or missing

**Wrong**

1. **"The main board is not powered from anything else while the J-Link is connected (the J-Link feeds it through its 3.3 V pin)."** That is true of the probe on Martin's bench and probably not of the customer's. On a standard SEGGER J-Link pin 1 (VTref) is an input that only measures the target's voltage; it does not supply it. Ours does supply 3.3 V there (measured 15 December), which is why our rule exists. With a standard probe and an unpowered board the programmer reports no target voltage and nothing is flashed. The instruction has to cover both cases: *the main board needs its 3.3 V during programming. If the probe shows a target voltage of about 3.3 V with the board's own supply off, the probe is feeding the board: leave the board's supply off and unplug the probe before the board is powered from its supply. If it shows 0 V, power the main board from its own supply, with the RF driver board and the HV supply still disconnected.* The same holds for a Renesas E2 or E2 Lite, where supplying the target is a setting.
2. **"The boot text must end with `HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1`."** It does not end with it. The line is `Build: git 2c93180, HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2`, and status lines follow it every 0.28 s. Ask for the line to **contain** `git 2c93180`, `HV_MONO_FULL_CEILING=1` and `START_SWEEP_ENABLE=1`.

**Missing**

3. **The boot text is sent once, at power-on or reset.** The terminal must be connected and open before the board is powered, or the text is missed. What can be checked at any time is the status line: it must show `CEIL=5000mV`, and at idle `SD=1 HVDC=0 drv=0`. (The status line does not show the sweep or the commit.)
4. **The UART settings and levels:** 115200 baud, 8 data bits, no parity, 1 stop bit; the connector carries RS-232 levels (through the TRS3232 on the board), not 3.3 V logic. A 3.3 V USB-serial adapter must not be connected there.
5. **The programmer settings:** device `R7FA6T1AD`, interface SWD, speed 1000 kHz (4 MHz was unreliable on this board). Wiring: SWDIO to P108, SWCLK to P300, GND, VTref to 3.3 V.
6. **Verify, and what to do if it fails.** The programmer must report a successful verify. On 22 December one of two attempts ended with a communication timeout and a failed verify; the repeat succeeded. After a failed attempt the flash content is undefined: repeat until the verify passes, and do not reconnect the RF board or the HV supply before that.
7. **Why the disconnection matters, in one sentence, so that it is not skipped:** while the processor is halted or in reset, which is the whole time of programming, the lines to the HV supply read "enabled, full command" (P500 and HVDC high, SD low; our measurement, cause not yet established).
8. **Check the files before flashing:** the SHA-256 values above.
9. **Programmer options:** `.hex` and `.srec` carry their addresses, so no start address is entered (`0x00000000` is only needed for a raw `.bin`). In Renesas Flash Programmer leave ID code and security settings untouched; the image contains the option bytes at `0x0400` and nothing else has to be set.
10. **A first check before the HV supply goes back on:** after reconnecting everything except the HV supply's mains, one press at a low slider value should show the Pi's normal reaction and, on the UART, `SEQ=RUN ... CEIL=5000mV`; then the HV supply.

**Not about flashing, but the customer should know it with this file**

- The firmware does not limit the length of a treatment. Bench note 8: at slider 100 % the inductor L1 went from 35.5 to 119.2 °C in about 58 s. With the full ceiling the customer can do the same.
- The swept start of this exact build (`2c93180`) was not measured on the analyser at high resolution; it was measured at 10 MHz with `c859d80`, which differs only in the ceiling switch. The bench's own result for `2c93180` (starts never above 1.01 x the settled output) is the evidence that it works in this build.
- Not tested with any Rev A build: bipolar mode; Pi PWM removed, PiEN dropped or mode changed during a treatment (T6); reset with the pedal held (T7).

#### Bench note 8, items for the firmware side

- Item 1 (press-by-press analysis of the full-ceiling presses): done at `e9258cc`; the 100 % press at 04:27:22.95 ran 30.92 s.
- Item 2 (swept start as the default of the branch): done in `90f2f42` after Martin's word in bench note 11; see the next section.
- Item 3: the ceiling stays a build switch; default unchanged.
- Item 4: agreed, those are open (T6, T7, a stop at 100 MHz, bipolar).

### Swept start is now the default build (answer to bench note 11, 22 December 2026)

Owner's word (Martin, 22 December, bench note 11). Done in commit `90f2f42`. Nothing was flashed.

**What changed:** `START_SWEEP_ENABLE` now defaults to 1 (`src/drive_wave.h`). Nothing else in the code changed: same sweep (600 kHz to 500 kHz in 2 ms, constant 24-count gap, monopolar only), same sequence. The descriptions in `platformio.ini`, `BOARD.md` and `docs/notes/gpt-pwm.md` follow.

| Build | Command | Swept start | Monopolar ceiling |
|---|---|---|---|
| plain | `pio run` | **on** | 700 mV (bring-up), unchanged |
| normal start, for comparison | `PLATFORMIO_BUILD_FLAGS="-DSTART_SWEEP_ENABLE=0" pio run` | off | 700 mV |
| as the customer release | `PLATFORMIO_BUILD_FLAGS="-DHV_MONO_FULL_CEILING=1" pio run` | on | 5000 mV |

- **The ceiling default is unchanged**: bring-up 700 mV unless `-DHV_MONO_FULL_CEILING=1`.
- **The release files are untouched**: `firmware/skinbase_main_RevA_5V0_sweep.hex` and `.srec` are as committed in `474d477` (SHA-256 `0b8ded0e...9c90fabf` and `251e7673...dc74ae04`, checked again after this change). `-DSTART_SWEEP_ENABLE=1` on the command line is still accepted and now changes nothing.

**What a plain build now prints at boot.** From the build of `90f2f42` (format string and constants; this build has not been on a board):

```
RA6T1 debug console (SCI2 @ 115200) up
Rev A sequence: monopolar HV ceiling 700mV (BRING-UP), bipolar 2500mV, mono duty 40.0%, slew 500ms full scale, drive-before-HV 20ms, pause 3000ms, swept start ON (mono, sweep to 500 kHz)
Build: git 90f2f42, HV_MONO_FULL_CEILING=0 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2
```

The hash is that of the commit being built, so a build of a later commit prints that later hash. A build with `-DSTART_SWEEP_ENABLE=0` prints `swept start off` and `START_SWEEP_ENABLE=0`.

**Tests**

| Check | Variant | Result |
|---|---|---|
| PC test of the sequencer (`tools/host_test.sh`) | bring-up ceiling / full ceiling | 93 checks, 0 failed / 92 checks, 0 failed |
| PC test of the waveform arithmetic and every sweep step | 600 kHz / 650 kHz start | 24 checks, 0 failed each |
| the same, compiled with the switch | `START_SWEEP_ENABLE=0` / `=1` | 24 checks, 0 failed each |
| Firmware build | plain | builds; sweep code present (13 symbols), boot text says ON, option bytes at `0x400` correct, 16444 bytes |
| Firmware build | `-DSTART_SWEEP_ENABLE=0` | builds; no sweep code (0 symbols), option bytes correct, 15920 bytes |

**What the PC tests do and do not show here.** The sequencer and the sweep arithmetic do not depend on the switch; it only selects what `main.c` does at a start. So the PC tests are the same for both variants and cannot tell them apart; the two firmware builds are what shows that each variant is what it claims. On hardware, the sweep variant was measured today (`c859d80` at 10 MHz, `2c93180` on the bench); the normal-start variant was measured this morning as the then-default build. Neither was measured again after this commit, and the code they run is unchanged by it.

### Not done, and why

**Nothing was flashed and nothing was measured on a board.** The J-Link and the logic analyser were not reachable from the development VM. All checks of section 6 are open as hardware checks:

| ID | Open on hardware | Note |
|---|---|---|
| T1 | Frequency, 40.0 % duty, 180°, no overlap | **First check to make.** Confirms or refutes the new timer start (Q6) |
| T2 | Order and times of SD, LH/RH, HVDC, PWM-DAC; first pulses complete | As you asked: 100 MHz or more, several starts, with first LH width, first RH width, LH-to-RH delay and any overlap stated for each |
| T3 | Drive, PWM-DAC and HVDC off together; SD 100 ms later | SD and HVDC have no LA channel assigned yet; two spare channels are needed |
| T4 | PWM-DAC duty against time for a full-scale step | |
| T5 | Restart pause: a press inside the 3 s is discarded, a press after it starts | Real footswitch, or LA PWM1 with state read over J-Link |
| T6 | Pi PWM removed, PiEN dropped, PiTreatEn changed while running | |
| T7 | Reset with the footswitch held | |
| T8 | Pi PWM 100 % gives 14 % PWM-DAC duty | |
| T9 | Swept start (build with `-DSTART_SWEEP_ENABLE=1`): frequency against time, pulse widths, half-period offset, no overlap, 100 MHz or more | After T1 to T8 have passed on the base build |
| — | P500 low about 45 µs after reset release | Scope, bench side |
| — | 3 ms release and 20 ms PiTreatEn debounce on the real signals | |

Logic-analyser exports will go under `verification/` on this branch.

Until T1 and T2 have passed on the logic analyser, firmware from this branch must not be flashed into a main board that is connected to the RF driver.
