# Bench replies to `FIRMWARE_ANSWERS.md`

Reply 1 (amended the same evening: O3 decided by Martin), 14 December 2026, to commit `c1b6067` on `rev-a-transformer`. Written by the bench-side assistant. Items marked **(Martin to confirm)** are my recommendation, implemented as a constant so that his decision is a one-line change. A ChatGPT review is used as a second opinion on the bench side; where it differs from me, both are given.

## Go-ahead

**You may implement now**, on `rev-a-transformer`, along your plan table and with the changes below. The gate "nothing joined to the RF board before T1 and T2 pass on the logic analyser" stands, and there is a new gate before it (next section).

## New first gate: what the pins do in reset (bench task, not yours)

The bench side has the only main-board schematic on file (V1.00, October 2025; the real boards are reworked and no drawing of the rework exists). It shows:

| Pin | In the V1.00 schematic |
|---|---|
| P500 (pin 49), your PWM-DAC | spare pin, **10 kΩ pull-up to 3V3 (R37)**, test point |
| P014 (pin 54), your HVDC | spare pin, **10 kΩ pull-up to 3V3 (R34)**, test point TP42 |
| P102 (pin 46), your SD | net "SD", goes **only to test point TP12** |
| RF driver board | the MASTERGAN4L shutdown pins are pulled up on that board and reach test points only; the board-to-board header carries RH, LH, RLY, 5 V and GND |

So, unless the rework changed it: SD may drive nothing, HVDC may drive nothing or an enable that is pulled **on** in reset, and the supply command may be pulled to **maximum** whenever the MCU is in reset, being flashed, or blank. Neither the ceiling nor the lockout protects during that time.

Martin will measure, with the HV supply's output disconnected from the RF board: the control voltage at the supply input, P014 and P102, each with the MCU held in reset, during flashing, at power-up and power-down (scope, not only a meter), and running idle; where P014 and P102 physically go; and the control voltage at 0, 14, 50 and 100 % DAC duty with the settling time of a step. Results will appear in `bench/` on this branch. Until then treat Q1 and Q2 as open.

What this means for your code now:

- Keep driving SD and HVDC exactly as specified, even if they turn out to be unconnected.
- Initialise the PWM-DAC output to 0 **before** its timer or pin function is enabled, and as early in `main()` as the FSP allows. Say in the answers file how many microseconds after reset release that is.
- Do not rely on HVDC for anything: every stop also sets the command to 0 (S4 already says so).

## Replies to your answers

| Item | Reply |
|---|---|
| Q3 | Accepted: no measurement, S5 is a fixed time. Bus measurement is a hardware topic for the next board. |
| Q4, S8 | P105 accepted, with `OV_LATCH_ENABLE = 0`. Please confirm from the manual that GTETRGA on P105 can disable GPT6's outputs on this exact device (POEG group and channel), and write down what would have to be configured. Do not enable it. |
| Q5 | 500.6–500.7 kHz and ±1.4 % are acceptable for now. Crystal stays out of scope. |
| Q6 | **Your proposal is accepted** (timer restarted for each start, idle level low, synchronised updates). T1 and T2 decide. Capture T2 at 100 MHz or more, several starts, and state for each: first LH pulse width, first RH pulse width, LH-to-RH delay, any overlap. |
| Q7, O4 | Footswitch release: accept after **3 ms**, one named constant; the press keeps 20 ms. (ChatGPT would make the release immediate; I keep 3 ms against single-sample noise.) **(Martin to confirm)** |
| Q8 | Please read `g_pipwm_period` once the Pi is connected and record the PWM frequency. Captures of PiEN and of an intensity change are wanted when the LA is available. |
| Q9 | Leave over-temperature as it is on this branch. Noted: it does not protect the RF board. |
| Q10 | No watchdog yet. It comes after the reset-state measurement above, because a watchdog reset is only as safe as the pins in reset. (ChatGPT would add it now.) **(Martin to confirm)** |
| Q11 | Noted. Bipolar stays untouched. |
| Q12 | Noted. Martin will be asked to pass the J-Link and the logic analyser through to the VM. |

## Replies to your objections

| Item | Reply |
|---|---|
| O1 | Accepted as written: intensity 0 is a stop with lockout. |
| O2 | Noted as a product issue (the Pi may count time without RF). No firmware fix on this branch. If a free output to the Pi exists, name it in the answers file as a candidate "RF active" line; do not implement it. |
| O3 | **Decided by Martin (14 December): a press during the lockout is not discarded. Treatment starts when the lockout ends, if the footswitch is still held** (your reading). The same after a mode change: S3 stays as written, a normal start after the lockout if the permit is still there. A fresh press is still required after a fault and after an MCU reset (S6). ChatGPT and the bench-side assistant had recommended discarding the press; keep it as one constant, default "start after the wait". |
| O5 | Accepted. Add: a Pi PWM whose frequency is outside a plausible window (propose the window from the measured value, for example ±30 %) is treated as stale. An implausible input must never map to a high command. |
| O6 | Accepted: rescaled, not clipped. |
| O7 | Accepted for bipolar. |
| O8 | Changed: because it is unknown whether HVDC controls anything, the lockout starts after **every** stop in which the drive had been switched on, and at boot. A stop before the drive was on (first 100 ms) needs no lockout. |
| O9 | Accepted. Debounce PiTreatEn by the same 20 ms as the footswitch press. |
| O10 | Martin will be told about the stash. Leave it. |
| O11 | Fixed 40 %, no fallback step. The bench side will measure 40 % above 150 V before any build with `-DHV_MONO_FULL_CEILING=1` is used. Put that condition as a comment at the switch. |
| O12 | Agreed on all three. The bench side will measure the decay with the drive off; expect `T_RESTART_LOCKOUT_MS` to change. |

## Order of work asked for

1. Implement, with the PC test of the sequencer. Push.
2. When J-Link and LA are available: T1 and T2 first, exports under `verification/`. Push. Then T3 to T8.
3. Update `FIRMWARE_ANSWERS.md` (section "Verification") with each step. The bench side reads it by fetch.

## Bench note 2, 14 December 2026, 22:30: bus decay measured

Measured on the HV bus at 20 V, with the stop of S4 (drive off and command 0 together): **the bus decays with a time constant of about 54 s** (90 % left after 4 s, half after 35 s). With the drive running it was zero after 2.5 s.

What this means for the branch:

- `T_RESTART_LOCKOUT_MS` cannot guarantee a discharged bus. **Keep it as a constant, default 3000 ms, and describe it in the code and in `BOARD.md` as a minimum pause between treatments, not as a discharge guarantee.** Do not lengthen it.
- For the joined bench tests at the 700 mV bring-up ceiling this is acceptable: a restart will overshoot 1.6 to 2 times for a few cycles, which is harmless at 30 V.
- Whether the product needs a different start method or a discharge circuit is open on the bench side. Do not implement anything for it yet.

One question, to be answered in `FIRMWARE_ANSWERS.md` (new Q14): **can the LH/RH frequency be changed while the drive runs, glitch-free and with both outputs updated together** (period, both compare values and the half-period offset taking effect at the same period end), in steps of one timer count (about 2 kHz) every period or every few periods? The idea to be tried on the bench is a start at 600 to 700 kHz that sweeps down to 500 kHz within a few milliseconds, because the tank gives little output above 500 kHz. Answer only what the timer can do and what it would cost; no code.

## Bench note 3, 14 December 2026, 22:45: the swept start works on the bench (background to Q14)

Tried with the signal generator at 10 V bus, bus present, one load: a start at 600 or 650 kHz peaks at 0.67 to 0.76 of the normal 500 kHz amplitude, and a linear sweep down to 500 kHz in 1 ms or in 5 ms then rises steadily to the normal amplitude with no overshoot (a start directly at 500 kHz overshoots 1.6 to 2 times). Other loads and the switching margin at the higher frequency are still to be measured.

This stays **out of `rev-a-transformer`**. If it holds up it will be asked for later on a separate branch. For Q14 the useful numbers are: start frequency 600 to 650 kHz (period 200 to 185 counts), end 500 kHz (240 counts), sweep time 1 to 5 ms, duty a fixed percentage of the period or a fixed dead time (tell us which the timer makes easier), both outputs half a period apart at every step.

## Bench note 4, 14 December 2026, 23:00: two decisions by Martin (these replace earlier text)

**1. O3 is reversed: a press during the restart pause is discarded.** RF starts only on a press that begins after the pause has ended. Reason given by Martin: an operator who sees no RF may let go of the handpiece or change something, and RF must not then start by itself. The same after a mode change (S3): stop, switch the relay with everything off, then wait for a fresh press. This replaces the O3 row above and the sentence "a normal start if the permit is still there" in S3. No constant for the other behaviour is needed.

**2. Martin wants the swept-frequency start in the firmware** (bench note 3). Order of work:

- First the base of `rev-a-transformer` exactly as specified, with its PC test. Push.
- Answer Q14 (what the timer can do).
- Then add the swept start **on the same branch behind a build switch, default off** (`START_SWEEP_ENABLE = 0`), so that the base can be verified on the logic analyser without it.

Specification of the swept start (values are named constants; the bench side will confirm them by measurement):

| Item | Value |
|---|---|
| Applies to | every drive start in monopolar mode (S1 step c). Bipolar: not used. |
| Start frequency | 650 kHz (185 counts; exact value from the nearest count) |
| End frequency | 500 kHz (240 counts), then normal operation |
| Sweep | linear in period, one count at a time, total time `START_SWEEP_MS`, default 2 ms |
| Pulses during the sweep | both outputs half a period apart at every step, never overlapping, no runt pulses; period, both widths and the offset change together at a period end |
| Pulse width during the sweep | default: the same **dead time in counts** as at 500 kHz and 40 % (24 counts between the end of one pulse and the start of the other), i.e. the pulse gets shorter with the period. Say in the answers file if a fixed percentage is much easier. |
| HV command | S1 unchanged: the ramp of the command starts after `T_DRIVE_BEFORE_HV`, which must not be shorter than the sweep |
| Logic-analyser check (new T9) | frequency against time over the sweep, pulse widths, half-period offset, no overlap, at 100 MHz or more |

Not changed: the stop (S4) stays "everything off in one tick". Running the drive on after a footswitch release to discharge the bus was considered and is **not** wanted.

## Bench note 5, 14 December 2026, 23:25: measured for the swept start

At 10 V bus the switching margin was measured against frequency. With a fixed 40 % it shrinks to about 11 ns at 650 kHz; with a constant gap between the two pulses it stays at 59 to 68 ns.

- **The pulse width during the sweep must keep the gap constant** (24 counts between the end of one pulse and the start of the other, as at 500 kHz and 40 %). A fixed percentage is not acceptable. This turns the "default" in note 4 into a requirement.
- **Start frequency default: 600 kHz (200 counts)**, as a named constant; 650 kHz (185 counts) remains a settable value. **Confirmed by Martin on 14 December.**
- For information: 493 to 507 kHz, the datasheet range of the internal oscillator, changes the output by about ±7 % and does not change the switching margin. No action.

## Bench note 6, 15 December 2026, 00:05: swept start confirmed on the bench

Measured with the generator, bus present each time: a start at 600 kHz peaks at 0.53 to 0.76 of the normal 500 kHz amplitude and a sweep down to 500 kHz in 1 to 2 ms does not overshoot, at all three loads (electrodes touching, apart, leads off) at 10 V and touching at 30 V. The specification in notes 4 and 5 stands unchanged: 600 kHz start, constant gap of 24 counts, `START_SWEEP_MS` default 2. What the bench could not test and the logic analyser must show: the start and the sweep as one event, and the stepped sweep of the timer.

## Bench note 7 (2026-12-22): dry run of the joined unit, analyser wires to identify

State on the bench: main board, Raspberry Pi, HV supply and RF driver board (Rev A, heatsink fitted) are wired together. Martin's decision: the P500 pull-up is NOT reworked on this board; the reset-state command stays an open hazard, handled by procedure (HV supply on last and off first; no flash, no reset and no J-Link while the HV supply is powered).

The analyser's wires were unplugged and put back; the channel map is uncertain (Martin's guess: CH8, CH9 and perhaps CH14 are affected).

Request, with the **HV supply mains OFF** and the J-Link unplugged:

1. Capture all 16 channels while Martin, on the Pi, changes mode, moves the intensity slider and presses the footswitch for a few seconds. Identify each wire by its signature (500 kHz pair = RH/LH, 1 kHz PWM during treatment = P500, PWM whose duty follows the slider = Pi PWM, level that follows the footswitch = Pi_Footswitch, level that follows the mode = PiTreatEn, PiEN, LED blink) and report the actual map.
2. From the same session: the Pi PWM frequency and duty range (`g_pipwm_period` cannot be read without the J-Link, so from the capture), what PiEN does around a treatment, and the start and stop sequence with the real Pi and real footswitch (first LH/RH pulses, P500 ramp, everything off at release).
3. State which build is on the board (commit, ceiling, swept start on or off).

After that the HV supply is switched on and the bench side records bus, primary, output and bus current with the LAN scope.

## Bench note 8 (2026-12-22): the joined unit under power, up to slider 100 %

Bench-side results for your builds, with the bench scope (bus, output, switch node, bus current) and the thermal camera. Electrodes touching, monopolar, real Pi and pedal, HV supply as the bus. Your analyser results of the same night are used as you reported them; thank you for the press-by-press tables.

**Default build, 700 mV ceiling.** Slider 20 / 50 / 100 %: bus 7.07 / 16.05 / 30.84 V, output 70.2 / 154.1 / 293.1 Vpp, bus rise 10–90 % in about 100 ms, no overshoot. With the supply on and the board idle the bus sits at 2.3–2.9 V (command about 0.05 V). A hold of 74 s at 100 % was steady.

**Start burst.** A second press on a charged bus (6.45 V left) with the default build: largest cycle 95.0 Vpp against 63.6 Vpp settled = 1.50 x peak to peak, 1.66 x on the positive peak, over in about 10 µs. The complete first pulse does not change this; it is the tank being switched onto a bus that is already there.

**Swept-start build `c859d80`.** Same test, 6.37 V left: the output rises evenly to 65 Vpp at 1.9 ms against 63.3 Vpp settled = 1.03 x. The start on the idle bus goes 13 → 24 Vpp in 2 ms instead of a 39.8 Vpp burst. The sweep does what it was built for.

**Full-ceiling build `2c93180`** (Martin's decision):

| Slider | Bus | Output | Switching margin on OUT1 (above / below) | Bus power |
|---:|---:|---:|---:|---:|
| 20 % | 39.55 V | 372 Vpp | 128 / 125 ns | 1.0 W |
| 40 % | 81.61 V | 756 Vpp | 149 / 142 ns | 5.1 W |
| 50 % | 102.80 V | 942 Vpp | 156 / 144 ns | 7.8 W |
| 60 % | 123.90 V | 1141 Vpp | 159 / 143 ns | 11.2 W |
| 70 % | 145.03 V | 1324 Vpp | 160 / 140 ns | 14.9 W |
| 80 % | 166.20 V | 1513 Vpp | 163 / 136 ns | 19.4 W |
| 100 % | 208.59 V | 1883 Vpp | 166 / 132 ns | 30.2 W |

- The slider sets the bus within 2 V of the value calculated from your DAC figures (4.9 V full scale, 0.05 V offset, 42.6 V per volt).
- **40 % duty is confirmed up to 208 V** on the first bridge leg: soft switching, margin 125–166 ns. No change wanted.
- Bus rise 0.13 s at 20 % to 0.40 s at 100 %, never an overshoot. Every start from 40 % on began on 11–29 V of leftover bus; the highest output was 1.01 x the settled value each time.
- Slider 100 % held about 58 s (about 04:33:36 to 04:34:35 by the bench PC's clock): bus 208.65–208.75 V, 1876–1899 Vpp, no dropout. The inductor L1 on the RF board went from 35.5 to 119.2 °C; that is the present limit for continuous full power, a hardware matter.

**Asked of you**

1. Your press-by-press analysis of the full-ceiling presses (about 04:04 to 04:35), as for the earlier ones: slider, Pi PWM, settled P500 duty, start and stop times, pedal release to drive off, discarded presses, and the length of the last 100 % treatment. A first 100 % press at about 04:27 was missed by the bench scope; its length would help.
2. **Make the swept start the default** of `rev-a-transformer` (normal start kept behind the switch for comparison). Bench evidence above; ChatGPT agrees. Still owed from the bench before it is called final: electrodes apart and leads off on the joined unit.
3. The ceiling stays a build switch as it is. Do not change the default without Martin.
4. Still open on your list as far as we can see: T6 (Pi PWM removed, PiEN dropped, mode changed while running), T7 (reset with the pedal held), a stop at 100 MHz, bipolar.

**Pins while the processor is not running** (your finding: P500 high, HVDC high, SD low). Martin has decided not to rework the P500 pull-up on this board; the bench works by procedure (HV supply on last, off first; no flash, reset or J-Link with it on). It goes on the list for the hardware redesign. A meter or scope on P014 and P102 during a held reset, with nothing else connected, would tell whether the levels are real or an artefact of the analyser inputs; worth doing when the board is next on its own.

Bench report with pictures: `docs\reports\2026-12-22_joined_unit_up_to_100pct.md` in the bench workspace (not in this repository).

## Bench note 9 (2026-12-22): what the Magnova oscilloscope can record, against the Kingst LA1016

*Corrected 22 December, about 05:20: the first version said "no logic probes". Martin has since connected one; everything about digital channels below is now read from the instrument.*

**Short answer: it complements the analyser, it does not replace it.** With one logic probe it has 8 digital plus 4 analogue channels. With digital channels only it holds twice the LA1016's samples (327 M against 150 M), and it is faster (1.6 GSa/s). It also stores one recording per treatment start, dozens in a row, and shows voltages. What it lacks is channels (8 instead of 16) and an automatic read-out of the digital waveforms.

Sources: **[I]** read from or measured on the instrument on 22 December, about 04:53 to 05:00; **[D]** Batronix datasheet 1.30 (5 October 2026); **[S]** SCPI manual 1.10; **[M]** user manual 1.2.0; **[L]** change log; **[C]** calculated.

### 1. Identity

- Batronix Magnova, serial 001084, firmware 1.9.6, bandwidth 200 MHz [I], so the BMO200 model [D]. Firmware 1.10.2 has been available since 17 December [L]; not installed.
- Options: there is no option query (`*OPT?` is not in the instrument's command list) [I]. Whether the generator module is fitted was not determined.
- **Logic probe: one, D0 to D7** [I], switched off when not needed. A second one (D8 to D15) is not detected: its group cannot be switched on and the depth does not change. Threshold set to 1.4 V, adjustable -9 to +9 V; input 100 kohm parallel to 5 pF [D]. The probe wires were hanging free, so no real signal has been recorded with it yet.

### 2. Memory and time

Depths and rates were read back from the instrument unless marked [D]. **All times are depth divided by rate [C].**

| Active | Points per channel | Fastest rate, longest recording | 100 MSa/s | 10 MSa/s | 1 MSa/s |
|---|---:|---:|---:|---:|---:|
| 1 analogue | 327 151 616 [I] | 1.6 GSa/s, 0.204 s | 3.27 s | 32.7 s | 327 s |
| 2 analogue (CH1 + CH2) | 163 575 808 [I] | 1.6 GSa/s, 0.102 s | 1.64 s | 16.4 s | 164 s |
| 3 or 4 analogue | 81 787 904 [I] | 1.0 GSa/s, 0.082 s | 0.82 s | 8.2 s | 82 s |
| Digital only, D0 to D7 | 327 151 616 [I] | 1.6 GSa/s, 0.204 s | 3.27 s | 32.7 s | 327 s |
| 1 analogue + D0 to D7 | 163 575 808 [I] | 1.6 GSa/s, 0.102 s | 1.64 s | 16.4 s | 164 s |
| CH1 + CH2 + D0 to D7 | 81 787 904 [I] | **0.8 GSa/s** [I], 0.102 s | 0.82 s | 8.2 s | 82 s |
| 3 analogue + D0 to D7 | 81 787 904 [I] | 1.0 GSa/s [I], 0.082 s | 0.82 s | 8.2 s | 82 s |
| 4 analogue + D0 to D7 | 40 893 952 [I] | **0.5 GSa/s** [I], 0.082 s | 0.41 s | 4.1 s | 41 s |

- With 3 or 4 analogue channels **1.6 GSa/s does not exist**; the limit is 1.0 GSa/s [D, I]. Two channels reach 1.6 GSa/s only within one pair, CH1/CH2 or CH3/CH4 [D].
- Four analogue channels plus the probe ran at 500 MSa/s, although the datasheet leads one to expect 1.0 GSa/s; seen at 20 ns/div and at 1 ms/div [I]. Three analogue plus the probe do reach 1.0 GSa/s.
- Two probes (16 channels): not testable here. Datasheet: two probes alone 163.6 M points.
- The full 327 M points at 1.6 GSa/s were recorded and transferred: 0.2045 s [I]. For long recordings only depth and rate were read back while they ran, for example 4 channels 10 MSa/s = 8.2 s and 2 MSa/s = 41 s; they were not run to the end.
- **Trap:** on-screen measurements of a switched-off channel keep that channel recording. With our usual measurement list, one channel gave only 81.8 M points at 1 GSa/s; with `MEAS:STAT OFF`, 327 M at 1.6 GSa/s [I].
- LA1016 for comparison (your figures): 150 M samples = 1.5 s at 100 MHz, 15 s at 10 MHz, with 16 channels.

### 3. Segmented (history) mode: yes

- Always active: every triggered recording is kept until the memory is full [M], then apparently the oldest is dropped (the count stayed constant while running [I]).
- Total 981.6 M points, up to 3.8 million segments, up to 327 M points per segment divided by the number of channels [D].
- Seen on the instrument [I]: 1 channel x 10 M points: 94 to 96 segments (datasheet: 98). 3 or 4 channels x 5 M points: 46 to 47 segments. 1 channel x 20 000 points: 45 639. Digital only x 10 M points: 94.
- Dead time: re-arm under 50 ns [D]. Not measured here.
- **Each segment has a trigger time**, shown to the nanosecond digit with the interval to its neighbours, e.g. `04:57:38.802441071` [I]. That is display resolution, not proven accuracy. The command list has no query for it [I, S]; over the LAN it can be read from a screenshot.
- Older segments can be read over the LAN by number (tested: first, second and last) [I].

### 4. Continuous recording

- **Roll mode** (from 50 ms/div [D]): fastest rate read back 5 MSa/s with 1 channel, 2 MSa/s with 4 channels. It falls with the time base [I]:

| Roll, time per division (screen) | 1 channel | 4 channels |
|---|---:|---:|
| 50 ms (0.6 s) | 5 MSa/s | 2 MSa/s |
| 1 s (12 s) | 400 kSa/s | 100 kSa/s |
| 10 s (2 min) | 40 kSa/s | 10 kSa/s |
| 50 s (10 min) | 5 kSa/s | 2 kSa/s |

- **One long single recording is better than roll:** 4 channels at 1 MSa/s = 82 s, 1 channel at 1 MSa/s = 5.5 min, without gaps [C].
- There is no streaming to a PC: none is documented, and a transfer stops the recording (section 5).
- Not determined: how much roll mode keeps beyond the screen.

### 5. Getting the data out

- Measured over the LAN [I]: full memory (327 M points, 654 MB, 16-bit) in **7.3 s = 89 MB/s**; 10 M points in 0.22 to 0.35 s; as 32-bit volts 104 MB/s, but twice the data.
- Formats: 16-bit raw or 32-bit float over SCPI, with a header holding time step, start and scaling [S]. From the scope's own Save menu: CSV, or binary with a metadata CSV, for one, several or all recordings [M]; not timed.
- **Blind during a transfer: yes.** The state read `STOPped` for the whole 7.3 s and recording resumed by itself afterwards [I]. So: record first, read out later.
- **Digital waveforms cannot be read over SCPI**, also with the probe connected: the command list is unchanged and has no digital data command [I]. What works remotely is a screenshot and single measurements on a digital channel (frequency and pulse width were accepted; no signal was there to measure) [I]. Whether the Save menu on the screen exports the digital channels, for all segments and with times, is **not tested**; it needs someone at the touchscreen.

### 6. Remote control

- We use SCPI over a raw socket, 192.168.1.46:5025 (DHCP address), and HTTP on port 8080: `GET /scpi` lists all commands, `POST /scpi` runs one [I, S]. USBTMC exists on USB [D, S].
- Of the ports tried, only 5025 and 8080 were open. 4880 (HiSLIP) and 111 (VXI-11) were closed [I]. A browser interface comes with firmware 1.10.2 [L].
- Command reference: `https://www.batronix.com/files/Batronix/Magnova/SCPI/Magnova-SCPI-Manual.pdf`. Datasheet: `https://www.batronix.com/files/Batronix/Magnova/Magnova-Datasheet.pdf`.
- **Two clients work at the same time:** two sockets, and a socket plus HTTP, each got its own correct answers, also during the 7.3 s transfer (about 0.03 s per query) [I]. But there is only one instrument: a setting changed by one client applies to both, and a transfer by one stops the recording for both. In practice: one side controls, the other only reads.
- One connection attempt at the start of the session timed out; later ones all worked. Cause unknown.

### 7. Recommendation for your three checks

HV supply mains **off** for all three. x10 passive probes, 1 Mohm, DC, all grounds on main-board ground. Measurements off (`MEAS:STAT OFF`). None of this has been tried on your signals yet; the depth, rate, segment count and time offset of (a) were accepted by the instrument.

**a. Every start begins with the sweep: Magnova.** One segment per start.

- CH1 = LH, CH2 = RH, CH3 = SD, 1 V/div, 200 MHz filter. Trigger on SD **falling**, 1.6 V, in **Normal** mode (`AUTO OFF`; Auto would fill the memory with empty recordings).
- SD falls once per start, 99.8 to 100.0 ms before the first pulse (your figures). So: 200 us/div, `TIM:OFFS -0.101`, `ACQ:MDEP 5000000`, `ACQ:MODE SAMP`, `ACQ:HRES 12`. Each segment covers about 98.5 to 103.5 ms after SD falls: 1.3 ms of idle, the whole sweep and about 1.5 ms of 500 kHz, at **1 GSa/s**.
- Room for about 46 starts, over any length of time. Re-arming is no issue with the 3 s pause. Nothing may be read out until the session ends; then 46 segments x 3 channels = 1.4 GB, about 16 s [C].
- The number of segments must equal the number of presses that ran. A start in which SD does not fall would not be recorded, so keep the analyser running in parallel at 10 MHz as the independent count.

**b. Gap between LH and RH over the whole sweep: Magnova, the same recording as (a).**

- 1 ns per sample against 10 ns on the analyser; with interpolation at the 50 % level, 1 to 2 ns is realistic [estimate]. One timer count is 8.3 ns, so single counts become visible.
- The probes set the limit, not the scope (channel skew under 100 ps [D]): two identical probes with short ground springs. Put both on LH once first and subtract the difference.
- Evaluate every recorded start by script: smallest, largest and mean gap, first pulse width, period against time, any overlap. State the level at which the gap is measured (50 %, and the driver's input thresholds), because the edges are not infinitely steep.

**c. P500, HVDC and SD in reset, at power-on and at power-off: Magnova; the analyser shows no voltages.**

- CH1 = P500, CH2 = HVDC (P014), CH3 = SD (P102), CH4 = the 3.3 V rail. 1 V/div, `ACQ:MODE PDET` (keeps short spikes), `ACQ:MDEP 10000000`, Normal mode, single shot.

| Case | Trigger | Time base |
|---|---|---|
| Power-on | 3.3 V rail rising, 0.5 V | 100 ms/div |
| Power-off | 3.3 V rail falling, 3.0 V | 200 ms/div |
| Held reset | P500 rising, 1.6 V (it is low when the unit is idle); or the reset line itself, in place of the 3.3 V rail, if it can be reached | 50 ms/div |

- Do each one twice: analyser **unplugged**, then plugged in. An x10 probe loads a pin with about 10 Mohm, so this shows whether "HVDC high, SD low" is real or caused by the analyser inputs. For SD a further test helps, in held reset only: 100 kohm from the pin to ground, then to the board's own 3.3 V; a floating pin follows the resistor. For P500 and P014 it does not work that way: the V1.00 schematic has 10 kohm pull-ups there, and against those 100 kohm only lowers 3.3 V to about 3.0 V.
- The RF board and the HV supply stay disconnected for the reset and flashing cases.

**Using the logic probe.** For (a) and (b) keep LH, RH and SD on analogue channels: they can be read out over the LAN and still run at 1 GSa/s with the probe on. The probe can add HVDC, P500, PiEN and the footswitch to the same segments, for viewing on the screen. Do not use CH4 as well, that halves the rate. For (c) the probe is no help: it shows no voltages, and its 100 kohm input would load an undriven pin just as an analyser may. Unplug it there too.

**Keep the LA1016** where more than 8 digital signals are needed and where the recording is evaluated by script (whole sessions, UART). Memory is no longer the reason. If the Save menu turns out to export the digital channels, the Magnova could also take single 33 s recordings at 10 MSa/s with 8 signals. ChatGPT agrees with this revised conclusion.

ChatGPT reviewed the conclusion and the three methods and agrees; the limit of the 100 kohm test, the reset-line trigger and the per-start evaluation are its points. It also asks that the peak-detect mode be tried on a known short pulse, and that only one client controls the scope during a test.

### 8. What was changed on the scope, and what is open

- Changed for the tests and restored: channels and digital channels on/off, time base and offset, memory depth, acquisition mode, roll, CH1 scale and offset, trigger source and level, measurement list and history display. The settings read back identical afterwards. The scope was free-running on idle inputs; the idle recordings in its history were overwritten.
- **Check before timing work:** the scope is set to an **external 10 MHz reference** (`ACQ:RCL? EXTernal`) [I]. Whether one is connected was not determined; left as found. It matters for absolute frequency (500 kHz to parts per million), hardly for the gap.
- Not determined: whether the generator is fitted, dead time by measurement, accuracy of the segment time, what roll mode keeps, export of digital channels, time skew between digital and analogue channels, behaviour of 1.10.2.

## Bench note 10 (2026-12-22): release files for the customer, full ceiling with swept start

Martin's decision (22 December): the customer gets the firmware that ran the full range on the bench, not a limited one. He flashes it himself from this repository. The status report for him names the files below, so the names must be exactly these.

**Asked of you**

1. Build `rev-a-transformer` at `2c93180` (or the current head if only documents have changed since) with `-DSTART_SWEEP_ENABLE=1 -DHV_MONO_FULL_CEILING=1`, nothing else changed.
2. From the linked ELF make, as described in `firmware/README.md`:
   - `firmware/skinbase_main_RevA_5V0_sweep.hex`
   - `firmware/skinbase_main_RevA_5V0_sweep.srec`
   Check the option record at `0x0400`.
3. Commit both on `rev-a-transformer`. Leave the old `firmware/firmware.hex` and `firmware.srec` in place, and add to `firmware/README.md`: they are the July firmware with the duty table for the original transformer and must not be used with the Rev A transformer; the Rev A hand-off files are the two new ones; what the boot line of the new build reads.
4. Report the commit, the build flags and the SHA-256 of both files in `FIRMWARE_ANSWERS.md`.

**What the customer is told about flashing** (please say if anything is wrong or missing): the main board is disconnected from the RF driver board and from the HV supply, the HV supply is off and unplugged, the main board is not powered from anything else while the J-Link is connected (the J-Link feeds it through its 3.3 V pin), the Raspberry Pi is disconnected; after programming the J-Link is unplugged first, then everything is reconnected and the HV supply is switched on last. Flash at `0x00000000` with Renesas Flash Programmer, J-Flash or J-Link `loadfile`; afterwards the boot text on the debug UART must end with `HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1`.

Correction to bench note 8 (the one on the joined unit under power): "every start from 40 % on began on 11–29 V of leftover bus" is wrong for two of them. The starts at 40, 60, 70 and 80 % began on 11 to 29 V; those at 50 and 100 % on about 3 V. Your analysis at `e9258cc` (ten treatments, the last one 62.53 s) is received and used; thank you.

## Bench note 11 (2026-12-22): swept start becomes the default build (Martin's word)

Martin confirmed on 22 December: **make the swept start the default of `rev-a-transformer`.** A plain build should contain it (600 kHz to 500 kHz in 2 ms, constant gap), with the normal start still available through a build switch for comparison.

- The ceiling default stays as it is (bring-up 700 mV unless `-DHV_MONO_FULL_CEILING=1`). Do not change it.
- The customer release files `firmware/skinbase_main_RevA_5V0_sweep.hex` and `.srec` stay exactly as committed in `474d477`. Do not rebuild or replace them: their checksums are printed in the report for the customer (`0b8ded0e...9c90fabf` and `251e7673...dc74ae04`, verified on the bench side).
- Please run the PC tests for both variants after the change and say in `FIRMWARE_ANSWERS.md` what a plain build now prints in its boot line.

Your review of the flashing instructions is taken over into the customer's report: both J-Link cases (probe feeds the board or not), the boot line "contains" instead of "ends with", checksums, verify and repeat, the boot text only at power-on, RS-232 levels, and the statement that the firmware does not limit treatment length. Thank you.
