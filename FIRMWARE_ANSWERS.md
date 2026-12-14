# Answers to the Rev A firmware requirements

Reply to `bench/FIRMWARE_REQUIREMENTS_RevA.md`, **revision 2** (commit `c4be582` on `origin/bench`), written 14 December 2026 by the firmware-side assistant. Baseline `3ad40f1`, branch `rev-a-transformer`.

**Status: this commit contains the answers only. There is no code on this branch yet.** I wait for the bench side's replies in `bench/REPLIES.md` before implementing. See "Draft that exists locally" near the end for what I have already tried on my own machine.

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
- I plan to leave that figure as it is. S4's "same tick" then starts when the debounced state changes. See objection O4.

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

**O3. S5: what "refused" means.** I read it as "delayed": a press inside the lockout starts treatment when the lockout ends, if the footswitch is still held. Reason: S3 asks for "a normal start if the permit is still there" after a mode change, which has to wait for the same lockout. The other reading is that the press is discarded and a new press is needed. Either is a one-line difference. **Martin should choose**, because a start up to 3 s after the press may surprise the operator.

**O4. Footswitch release takes 20 ms to count.** See Q7. If the stop should be faster, the release can be accepted after 2 to 3 ms while the press keeps its 20 ms. I will not change it unless asked.

**O5. PWM duty of exactly 0 % or 100 % from the Pi looks like "no PWM".** A constant level has no edges. The measured maximum is 99.0 %, so it works today, with little margin against the Pi's ±1 % jitter. A Pi PWM stuck high now stops treatment, which is the safe direction.

**O6. V2 and V3 together.** Plan: `MONOPOLAR_HV_MAX_MV` is 5000 as decided, and a normal build has the 700 mV bring-up ceiling unless `-DHV_MONO_FULL_CEILING=1` is added in `platformio.ini`. In bring-up the whole Pi range is rescaled (100 % → 700 mV), not clipped, which is what T8 expects.

**O7. The restart lockout and the slew limiter would also apply in bipolar.** They are part of the shared sequence. Bipolar full scale (2.5 V) now takes 250 ms to reach, and a bipolar restart waits out the lockout.

**O8. Proposal: the lockout only starts if HVDC was actually switched on.** A stop during the first 120 ms of a start (before HVDC) would not start a new lockout, because the bus was never charged. At boot the lockout always runs. Say so if you want the lockout after every stop.

**O9. S3, relay settling.** The relay would be switched only with everything off, after SD = shutdown. The next start begins with the 100 ms SD settle time before the drive, which also covers the relay's switching time. PiTreatEn is not debounced: a glitch on that line during treatment causes a stop and a lockout.

**O10. Uncommitted work on `main`.** Martin's working copy of `main` had an uncommitted experiment (monopolar ceiling 4.0 V with an extrapolated 18.5 % duty point). It is superseded by D1 and V2. I stored it in a git stash on my machine. It is not part of this branch.

**O11. D1 at 40 % against the full ceiling (new in revision 2).** Section 1 says 40 % was tested up to 150 V bus and that above it only 35 % has been run. The full ceiling of V2 is about 213 V. With the bring-up ceiling (30 V) there is no conflict. Before a build with the full ceiling is used, either 40 % has to be measured above 150 V, or the duty has to fall back to 35 % above a command of about 3.5 V. D1 says "fixed", so I will implement fixed 40 % and not add such a fallback unless told.

**O12. The slow fall of the bus (new in revision 2).** Three consequences for the firmware. First, the downward ramp of V4 will run as specified, but as you write, the output will not follow it. Second, the 3000 ms lockout rests on a decay that has only been measured with the drive running. After S4 the drive is off, the decay is slower and unmeasured, so the lockout may be too short. Third, the only real cure is a measurement of the bus by the MCU (Q3). Until then the lockout is a guess with a constant.

## Planned implementation (nothing of this is on the branch yet)

| ID | Plan |
|---|---|
| D1, D2 | Monopolar duty fixed, one constant `MONO_LHRH_DUTY_PM = 400` (40.0 %, 96 counts); 350 is the fallback. The monopolar table is deleted |
| D3, D4, D5 | Unchanged: 45 % cap, 500 kHz, 180°, bipolar table |
| V1, V2, V6 | `MONOPOLAR_HV_MAX_MV = 5000`, `BIPOLAR_HV_MAX_MV = 2500` |
| V3 | Bring-up ceiling `MONOPOLAR_HV_BRINGUP_MAX_MV = 700`, active unless `-DHV_MONO_FULL_CEILING=1`; printed at boot and in every status line |
| V4 | Slew limiter, `HV_SLEW_FULL_SCALE_MS = 500` (10 mV per ms), up and down |
| V5 | Stale Pi PWM is a loss of permit |
| S1 | SD run → 100 ms → drive on, HV 0 → `T_DRIVE_BEFORE_HV_MS = 20` → HVDC on → HV ramps, first step 1 ms later |
| S2 | Timer restarted for each start; synchronised duty updates (Q6) |
| S3 | Mode change while active: stop, relay switches when everything is off, normal start |
| S4 | Drive off, HV 0, HVDC off in one tick; SD shutdown 100 ms later |
| S5 | `T_RESTART_LOCKOUT_MS = 3000` from the stop, and at boot |
| S6 | Fault input: immediate stop, fresh press required; also after reset |
| S7 | Boot state all off (pin table unchanged). Between reset and `main()` the pins float, see Q1 |
| S8 | `OV_LATCH_PIN` = P105, `OV_LATCH_ENABLE = 0` |
| G1, G2 | Status line and RAM globals extended; `tools/pi_state.sh` updated |
| G3 | `BOARD.md` and `CLAUDE.md` updated |

The sequencer, mapping, slew limiter and duty selection will be one hardware-free C file, so that the same code can be stepped in 1 ms ticks on the PC through the cases of section 6. That covers the logic and the tick counts of T2 to T8 without a board. It cannot replace the logic analyser.

The release files in `firmware/` (`firmware.hex`, `firmware.srec`) will not be updated until the branch is verified on hardware.

## Draft that exists locally

Martin gave me revision 1 of the requirements as a file before the `bench` branch existed, and I started on it. When revision 2 arrived with the rule "answers first, alone", a draft implementation of revision 1 (35 %, 2000 ms) already existed on my machine. I have set it aside on a local branch that is **not pushed**. Nothing of it was flashed. Its sequencer logic passed the PC test for both ceilings; the timer start of Q6 is untested. I will adapt it to revision 2 and to your replies before anything is pushed.

## Verification

**Nothing is verified. Nothing was flashed and nothing was measured on a board.** The J-Link and the logic analyser were not reachable from the development VM in this session, and there is no code on this branch yet.

All checks of section 6 are open:

| ID | Open on hardware | Note |
|---|---|---|
| T1 | Frequency, 40.0 % duty, 180°, no overlap | **First check to make.** Confirms or refutes the new timer start (Q6) |
| T2 | Order and times of SD, LH/RH, HVDC, PWM-DAC; first pulses complete | Needs a capture at 100 MHz or more on CH14/CH15 around the start |
| T3 | Drive, PWM-DAC and HVDC off together; SD 100 ms later | SD and HVDC have no LA channel assigned yet; two spare channels are needed |
| T4 | PWM-DAC duty against time for a full-scale step | |
| T5 | Lockout: second press inside and outside 3 s | Real footswitch, or LA PWM1 with state read over J-Link |
| T6 | Pi PWM removed, PiEN dropped, PiTreatEn changed while running | |
| T7 | Reset with the footswitch held | |
| T8 | Pi PWM 100 % gives 14 % PWM-DAC duty | |

Logic-analyser exports that back a statement will go under `verification/` on this branch, as section 3a asks.

Until T1 and T2 have passed on the logic analyser, firmware from this branch must not be flashed into a main board that is connected to the RF driver.
