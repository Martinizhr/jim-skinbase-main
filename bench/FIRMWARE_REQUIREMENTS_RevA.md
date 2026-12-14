# Skinbase main-board firmware: requirements for the Rev A transformer

Written 14 December 2026 (revision 2, same evening: duty 40 %, exchange over GitHub, measured supply response) for the assistant that works in the firmware repository (`jim-skinbase-main`, RA6T1, PlatformIO + Renesas FSP). Author: the bench-side assistant, on Martin's instruction. Baseline: commit `3ad40f1` on `main`.

This file is self-contained. You do not need the bench documentation to act on it.

## How to work with this file

1. Read the whole file first.
2. **Answer the questions in section 7 before changing code.** Write the answers into a new file `FIRMWARE_ANSWERS.md` in the repository root. Where you do not know, write "unknown" and say what would be needed to find out. Do not guess.
3. Make all changes on a **new branch `rev-a-transformer`**. Do not commit to `main` and do not merge.
3a. **Exchange over GitHub.** Commit `FIRMWARE_ANSWERS.md` first, alone, and push the branch, so the bench side can read the answers before code exists. Push again after every step that is worth reading (each requirement group, each verification). Put logic-analyser exports and screenshots that back a statement under `verification/` on the same branch. The bench side reads the branch by `git fetch` and never commits to it. The bench side writes only on its own branch **`bench`**, only under the folder `bench/`: this file (`bench/FIRMWARE_REQUIREMENTS_RevA.md`, the newest revision is the valid one), replies to your answers (`bench/REPLIES.md`) and bench measurements. Fetch `origin/bench` before each working session and read what changed. Neither side merges the other's branch.
4. Keep `BOARD.md` and `CLAUDE.md` current, as the repository rules already require.
5. Verify with the logic analyser as far as it goes without the RF board, and write what you verified and what you could not into `FIRMWARE_ANSWERS.md` under a heading "Verification".
6. If a requirement cannot be met as written, or you think it is wrong, do not silently change it: write the objection into `FIRMWARE_ANSWERS.md` and implement the nearest safe behaviour.
7. Do not flash a board that is connected to the RF driver and the high-voltage supply. Joined tests are done at the bench with Martin.

## 1. Why the firmware has to change

The RF driver board was reworked in December 2026 and measured with a signal generator in place of the main board. Its behaviour is now different from what the firmware was calibrated for.

| Item | Old board (firmware calibrated for it) | Board now |
|---|---|---|
| Monopolar transformer | original | new "Rev A", 29:116 turns |
| Tank parts | L1 22 µH, C9 fitted, 5 Ω series resistors in the bridge outputs | L1 15 µH, C9 removed, series resistors bridged, capacitor across the secondary 82.5 pF |
| Stable duty | had to fall as the bus rose (35 → 30 → 22 %) | stable at a fixed 35 % at every bus voltage tested, 2 V to 234 V |
| Effect of a narrower pulse | calmed the output | **raises** the output and the loss |

Measured on the present board (500 kHz, 35 %, two pulses 180° apart, exactly the scheme the firmware already produces):

| Load on the output | Output per volt of HV bus | Note |
|---|---|---|
| Electrodes stacked on each other | about 9.7 Vpp/V | 1464 Vpp at 150 V bus, 2247 Vpp at 234 V |
| Electrodes apart | about 16 Vpp/V | measured to 20 V bus only |
| Electrode leads disconnected | about 27 Vpp/V | measured to 10 V bus only |

Other facts that matter for the firmware:

- HV supply: about **42.6 V of bus per volt of control voltage**, linear up to at least 5.49 V (234 V). It does not stop at 5 V.
- Starting the drive while the bus is already present makes the output overshoot **1.5 to 2 times** for a few cycles. Starting the drive first and raising the bus afterwards gives no overshoot. Stopping the drive with the bus present is clean.
- **40 % duty is the setting to use (Martin's decision, 14 December).** Against 35 % it saves a constant 4 mA of bus current (a quarter of the bus power at 20 V, 6–8 % at 100–150 V) for 1–2 % less output, and the waveform is cleaner because the bridge ICs conduct in reverse for a shorter time. It leaves about 100 ns of switching margin (35 %: about 200 ns, 42 %: about 60 ns) on both bridge legs and at every load tested, including leads off. Tested up to 150 V bus; above that only 35 % has been run.
- **Measured supply response (14 December, 0 ↔ 20 V bus, drive running):** after a step of the control voltage the bus rises with a time constant of about 50 ms (10–90 % in 105 ms, 99 % after about 230 ms). It **falls slowly**: with the drive running as the only load the bus needs about 0.8 s to halve and about 2.5 s to reach zero. With the drive off the fall has not been measured and must be slower.
- Bus power at 150 V with stacked electrodes is 14 W and the bridge ICs reach 60 °C within about 20 s without a heatsink. At 234 V they reached 123 °C within seconds.
- **There is no hardware over-voltage or over-current protection on the RF board.** Whatever the firmware commands, the board delivers.

## 2. Monopolar duty

| ID | Requirement |
|---|---|
| D1 | In monopolar mode the LH/RH duty is **fixed at 40.0 %** (96 of 240 timer counts) for every HV command. The voltage-dependent table `g_lhrh_curve_monopolar` is no longer used. |
| D2 | The value is one named constant (per-mille, like the existing code), so that 35.0 % (84 counts, the fallback with more switching margin) is a one-line change. |
| D3 | The hard ceiling of 45 % stays. |
| D4 | Frequency 500 kHz, both pulses equal, RH delayed by half a period: unchanged. |
| D5 | Bipolar mode: duty table, mapping and ceiling stay exactly as they are. The bipolar path was not touched in the rework and has not been re-measured. |

## 3. HV command (PWM-DAC)

| ID | Requirement |
|---|---|
| V1 | The monopolar ceiling is one named constant, `MONOPOLAR_HV_MAX_MV`. The Pi PWM range 50–100 % maps linearly to 0 V … this ceiling, as now. |
| V2 | **Martin's decision of 14 December 2026: the monopolar ceiling becomes 5000 mV** (the full range of the PWM-DAC, about 213 V of bus), up from 3500 mV. |
| V3 | **Bring-up value.** The bench-side assistant and the reviewing second opinion both advise strongly against running the first joined tests at that ceiling: 5.0 V means about 2050 Vpp with stacked electrodes, about 28 W in an uncooled board, and far more with a lighter load. Provide a build-time switch (for example a `-D` flag or a second constant) that limits the monopolar ceiling to a bring-up value. **Default of the branch: bring-up ceiling 700 mV (about 30 V bus).** The 5000 mV value must be reachable only by deliberately changing that switch. Print the active ceiling in the UART status line and at boot. |
| V4 | The HV command never changes in a step. Every change of the target, up or down, passes through a **slew limiter**: linear, default **full scale (0 → 5000 mV) in 500 ms**, one named constant. Martin needs the complete ramp to finish in under one second. The supply itself needs about 0.1–0.25 s for a step, so a 500 ms ramp is followed closely on the way up. On the way down the bus cannot follow (see section 1): lowering the command does not lower the output quickly. Faults and stops are the exception: see S4 and S6. |
| V5 | Pi PWM missing or stale (no edge for 50 ms): treat as **loss of permit** (stop sequence S4), not only as "target 0". |
| V6 | The bipolar ceiling stays 2500 mV, separate from the monopolar one. |

## 4. Start and stop sequence

Present behaviour, as read from `power_chain_tick`: SD = run → 100 ms → HVDC on → 100 ms → LH/RH drive and PWM-DAC enabled together. Stop: signals off at once → 100 ms → HVDC off → 100 ms → SD = shutdown.

Martin's instruction: **the drive must run before the high voltage comes up.**

| ID | Requirement |
|---|---|
| S1 | **Start** (permit becomes true: PiEN high and footswitch pressed, as now): (a) SD = run; (b) wait a settle time; (c) LH/RH drive on at the fixed duty, with the HV command held at 0; (d) wait `T_DRIVE_BEFORE_HV`, default 20 ms; (e) HVDC on; (f) release the HV command to the slew limiter, which ramps from 0 to the Pi's target. |
| S2 | The drive must start cleanly: the first pulse of each output is a complete pulse of the normal width, and LH and RH never overlap. Duty or phase updates while running must be glitch-free (both edges of both outputs updated together at a period boundary). |
| S3 | While the drive runs, the relay (monopolar/bipolar) must not switch. A change of PiTreatEn while treatment is on is handled as: stop sequence, switch the relay with everything off, then a normal start if the permit is still there. |
| S4 | **Stop** (permit lost: footswitch released, PiEN low, or Pi PWM stale): in the same 1 ms tick, **drive off, HV command to 0 without slew, HVDC off**. Then SD = shutdown after the existing settle time. Do not keep the drive running to discharge the bus. |
| S5 | **Restart lockout.** After a stop the HV bus stays charged for an unknown time, and a start with the bus present overshoots. A new start is refused until the bus has decayed. If the MCU has no measurement of the bus (question Q3), use a lockout time `T_RESTART_LOCKOUT`, one named constant, **default 3000 ms**, counted from the stop. Measured so far: about 2.5 s to zero from 20 V with the drive still loading the bus; with the drive off (the real case after S4) it is not measured yet and is slower, so expect this constant to change. The lockout must also hold after an MCU reset: assume the bus is charged at boot. |
| S6 | **Faults** (over-temperature if the firmware acts on it, any future fault input): same as S4, immediately, bypassing the slew limiter. After a fault or an MCU reset a **fresh footswitch press** is required: a footswitch that is already held does not start treatment. |
| S7 | Safe states at boot, during reset and on any watchdog reset: LH/RH low, HV command 0, HVDC off, SD = shutdown. Say in the answers file what the pins do between reset and the first line of `main()`. |
| S8 | Reserve one input pin for a future hardware over-voltage latch on the RF board (active level to be defined). For now: a named, documented, unused input with the code path "fault → S6" present but disabled. Propose the pin in the answers file. |

## 5. Status and diagnostics

| ID | Requirement |
|---|---|
| G1 | UART status line: add the active monopolar ceiling, the slew-limited HV command actually applied (not only the target), the sequencer state including "lockout", and the reason for the last stop. |
| G2 | The same values as RAM globals for J-Link, as the repository already does. |
| G3 | `BOARD.md`: new sequence with timings, new constants, the bring-up switch. |

## 6. What must be verified on the main board alone (logic analyser, RF board not connected)

| ID | Check |
|---|---|
| T1 | LH and RH: frequency, duty 40.0 %, phase 180°, no overlap, at several HV commands in monopolar mode. |
| T2 | Start: order and times of SD, LH/RH, HVDC and the PWM-DAC duty; first pulses complete. |
| T3 | Stop: all three off in the same tick; SD after the settle time. |
| T4 | Slew: PWM-DAC duty against time for a full-scale step of the Pi PWM, up and down. |
| T5 | Restart lockout: press, release, press again inside and outside the lockout time. |
| T6 | Pi PWM removed while running. PiEN dropped while running. PiTreatEn changed while running. |
| T7 | MCU reset while running, with the footswitch held: no restart without a fresh press. |
| T8 | Bring-up ceiling active: Pi PWM 100 % gives a PWM-DAC duty of 14 % (700 mV of 5000 mV). |

## 7. Questions to answer in `FIRMWARE_ANSWERS.md`

Please answer each with what the repository, `BOARD.md` or your own measurements show, and say which of the three it is.

| ID | Question |
|---|---|
| Q1 | What do **HVDC (P014)** and **SD (P102)** physically switch? Is HVDC an enable of the external HV supply, a relay in the bus, or something else? Where does SD go (the shutdown inputs of the two MASTERGAN4L bridge ICs, or elsewhere)? Which level is the safe one, and what holds the line at that level while the MCU is in reset? |
| Q2 | PWM-DAC on P500: what is the filter (values or time constant)? Is the control voltage really 5.0 V at 100 % duty, and is it linear? Any measured figures (duty against voltage, settling time)? |
| Q3 | Does the MCU measure anything on the power side: HV bus voltage, output voltage, any current? Are there free ADC-capable pins that reach a connector? This decides S5. |
| Q4 | Is there any fault or status line from the RF driver board to the MCU today? Which free input would you propose for S8? |
| Q5 | Measured frequency of LH/RH on the internal oscillator (how far from 500.0 kHz, how it moves with temperature if known). State of the deferred switch to the external crystal. The new tank is sensitive to frequency: a resonance sits 8 % below 500 kHz when the electrode leads are off. |
| Q6 | How does the drive start and stop today at the pin level: is the first pulse complete, can a runt pulse occur when the pins are re-muxed from GPIO-low to the timer function, and are duty updates applied at a period boundary? What would it take to meet S2? |
| Q7 | Timing from the logic-analyser sessions: the existing start and stop sequences as measured, and the latency from footswitch release to drive off. |
| Q8 | What does the Raspberry Pi actually send: PWM frequency, the duty range it uses in each mode, whether it ramps its PWM itself or steps, and how fast it can change. What does it do with PiEN around a treatment? |
| Q9 | Over-temperature (LM75, Tos 50 °C): does the firmware itself stop treatment, or does it only forward the line to the Pi? What does the Pi do with it? |
| Q10 | Is a watchdog running? If not, what would enabling one involve here? |
| Q11 | Where do the bipolar figures (45 → 30 %, 2.5 V) come from, and has bipolar mode been run since July 2026? |
| Q12 | State of the build environment in your machine: does `pio run` build cleanly from a fresh restore of `vendor/`, can you flash and capture with the logic analyser without Martin, and can you push branches to GitHub? |
| Q13 | Anything in these requirements that conflicts with how the Pi software or the main-board hardware works. |

## 8. Out of scope for this branch

- Closed-loop regulation of the output voltage (there is no feedback signal yet).
- Any change to bipolar behaviour beyond S3 and the shared sequence.
- The switch to the external crystal, unless Q5 shows it is needed.

## 9. Where the numbers come from

Bench reports of 13 and 14 December 2026 (signal generator in place of the main board, external HV supply, Rev A transformer). The second opinion mentioned in V3 is a ChatGPT review that the bench side uses as a cross-check; its additions are S3, S6, S7, S8, the stale-PWM rule in V5 and the lower bring-up value.
