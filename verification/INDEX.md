# Measurements: where they are and what they showed

Index only. Numbers and method are in `FIRMWARE_ANSWERS.md`, section "Verification".
Firmware: branch `rev-a-transformer`. Monopolar only; bipolar not tested.
Instruments: Hantek 6074BC scope (x10 probes), Kingst LA1016, J-Link.

## Findings that need someone's attention

1. **HV command is not zero at mains power-on, nor at power-off.** On: 0.28 V for about
   0.35 s, then a spike to 2.26 V (above 1 V for 8.8 ms), the same in 4 of 4 cycles.
   Off: 0.38 V for about 0.29 s. Hardware (pull-up on P500), not fixable in
   firmware. Data for a simulation or a test setup:
   `2026-12-15_mains/hv_command_power_on.csv`, picture `poweron.png`.
   Not measured: what the HV bus does in response, and the level of HVDC (P014) then.
2. **P500 is high whenever the processor is held in reset** (77 ms in the test, set by
   the debugger). Same cause as 1. `2026-12-15_3v3-only/reset_la_5MHz.sr`.
3. **Swept start: first version never swept** (stayed at 600 kHz). Fixed in `d695e76`.
   The PC test cannot find this kind of fault (interrupt arrival time).
4. **Pi PWM at exactly 100 % is read as "signal lost".** The production Pi sends 99.0 %
   at full intensity (July data in `BOARD.md`), so no change made.
5. **LH/RH labels differ between scope and analyser** (which one pulses first). One of
   them is wired the other way round. Not settled.
6. **This J-Link powers the board** through its 3.3 V reference pin.
7. Pressing the real footswitch by hand put a spike of several volts (< 1 µs) on all
   scope channels. USB instruments dropped off the PC twice. Not investigated.

## `2026-12-15_3v3-only/` — board fed with 3.3 V only (no 5 V, 12 V, HV)

Stimulus: PiEN tied high, analyser PWM1 = footswitch, PWM2 = Pi PWM 1 kHz.

| File | Measurement | Result |
|---|---|---|
| `reset_la_5MHz.sr`, `reset_scope.*` | outputs through a processor reset | P500 high during reset; LH/RH stay low |
| `T1_start_250MSps.*`, `T1_start_01.csv` … `T1_start_10.csv` | scope 250 MS/s, first pulses of 11 starts | pass: first pulse positive, 798–801 ns, RH 996–999 ns later, never both high |
| `T2_running_250MSps.*` | scope, running drive | pass: 799 ns / 799 ns, 500.6 kHz, 996 ns apart, gaps 197 / 202 ns |
| `S1_S4_sequence_2MHz.raw.gz` | analyser 2 MHz, one start and stop | pass: 99.96 ms to first pulse; command ramp +2 µs PWM per ms from zero; all off within 13 µs at stop |
| `T9_sweep_250M.csv`, `T9_sweep_25M.csv`, `T9_sweep_2.5M.csv`, `T9_sweep_1.25M.csv`, `T9_sweep_500k.csv` | scope, swept start at five time scales | starts at 600 kHz, follows the line to 500 kHz |
| `T9_after_sweep_running_250M.csv` | scope, drive after a sweep | same as the base build |
| `T9_sweep_whole_100MHz.raw.gz` | analyser 100 MHz, one whole sweep, 22142 periods | pass: gap 190–210 ns throughout, no overlap, 500 kHz at 2.03 ms |

Behaviour read from the firmware state (no file): start, stop reasons, 3 s pause, press
during the pause discarded, fresh press needed after every stop, Pi PWM 60/75/99 % →
0.14/0.35/0.69 V. All as specified.

## `2026-12-15_mains/` — board on mains, J-Link removed, RF board not connected

| File | Measurement | Result |
|---|---|---|
| `poweron.png`, `power_0127*.csv` | scope 12.5 kS/s, mains switched on | HV command 0.28 V plateau then 2.26 V spike; charger output overshoots to 4.9 V, then 4.05 V; LH/RH quiet |
| `poweroff.png`, `power_0126*.csv` | scope, mains switched off (first cycle) | charger output falls to 1.3 V in 0.3 s. This recording looked 4 s too late for the HV command; see the next row |
| `cycle2_*.csv`, `cycle3_poweron.csv`, `cycle4_*.csv`, `power_cycle2.png` | scope 5 kS/s, three more off/on cycles | **power-on: 0.28 V plateau then 2.26 / 2.26 / 2.29 V spike, above 1 V for 8.8–9.0 ms, every time. Power-off: HV command rises to 0.38 V for about 0.29 s at the moment of switching off**, about 4 s before the charger output collapses. One 0.2 ms sample of 1.3 V on LH and 1.0 V on RH at one switch-on, not resolved |
| `four_power_cycles_la_100kHz_300s.raw.gz` | analyser 100 kHz, 300 s, the same cycles | P500 pin high 4.6 ms at each power-on and 172 ms at each power-off, identical in all four cycles |
| `power_cycle_la_100kHz_18s5.raw.gz` | analyser 100 kHz, 18.5 s around the same power cycle (P500 pin, LED, PiEN, Pi_Footswitch) | P500 pin high 4.6 ms at power-on (this is the 2.26 V spike after the filter) and 172 ms at power-off (no command voltage results then); first LED edge 37 ms after the pin goes low |
| `start_ramp_99pct.csv` | scope, HV command voltage at a start, Pi PWM 99 %, RF board absent | 0.053 V → 0.718 V; 5 % at 29 ms, 50 % at 61 ms, 95 % at 92 ms after the first LH pulse (firmware ramp ends at 91 ms); ripple 0.06 V peak to peak at 1 kHz |
| `stop_99pct.csv` | scope, HV command voltage at a stop | 50 % 5 ms, 10 % 10 ms, 2 % 14 ms after the last LH pulse |
| (no file, scope levels) | HV command voltage against Pi PWM, drive running | idle 0.05 V; 50 % → 0.05 V; 60 % → 0.19 V; 75 % → 0.39 V; 99 % → 0.72 V. Step per percent of PWM-DAC duty = 49 mV, i.e. **4.9 V at 100 % duty** (assumed 5.0 V) on top of a 0.05 V offset. Scope accuracy about 3 %, and its own zero error is not calibrated out |
| `hv_command_power_on.csv` | the three power-on captures as one table (t, HV command, charger, LH), 0.4 ms steps | for simulation; two 56 ms holes, marked in the header |

## `2026-12-22_joined-dry-run/` — joined unit with the real Pi, HV supply mains off

Footswitch = a jumper pushed on by hand. Channel map as found: the folder's README.

| File | Measurement | Result |
|---|---|---|
| `session_100kHz_300s.raw.gz` | analyser 100 kHz, 300 s: mode change, six presses at different slider values | documented channel map confirmed, four more wires identified (HVDC, SD, footswitch input, UART). Pi PWM 1000.0 Hz; 57 / 67 % (bipolar 20 / 50 %), 59 / 74 / 99 % (monopolar 20 / 50 / 100 %), none at 0 %. PiEN rises 100 ms after Pi_Footswitch and falls 100 ms after it. Five stops: all outputs off in the same 10 µs sample as Pi_Footswitch, SD 99.8 ms later. Two treatments cut short by an interrupted contact, then the held press discarded |
| `start_mono50_10MHz_2s8.raw.gz` | analyser 10 MHz, one start, monopolar 50 % | SD low 2.1 ms after PiEN; first pulse 99.81 ms after SD, 500 kHz from the first period (no sweep), 800 ns wide, second channel 1000 ns later, no overlap; HVDC 19.96 ms after the first pulse; P500 2.0 ms after HVDC, +2 µs per ms, final 6.68 % after 33 ms. UART: `CEIL=700mV`, `PER=240` |

## `2026-12-22_joined-treatments/` — joined unit, ten presses, then a power cycle

| File | Measurement | Result |
|---|---|---|
| `rec_0245_*`, `rec_0250_*`, `rec_0255_*` | analyser 100 kHz, 02:45 to 03:00 | 9 treatments (20, 50, 100 %, one of 74 s) and 1 discarded press (2.2 s after a stop). Every start: PiEN 100.2 to 101.0 ms after Pi_Footswitch, first pulse 201.7 to 202.8 ms, HVDC 221.7 to 222.8 ms. Every stop: drive, P500 and HVDC off in the same 10 µs sample as Pi_Footswitch; pedal release to drive off 2.1 to 2.9 ms |
| `rec_0300_*` | analyser 100 kHz, board power off and on | **with the processor not running the pins read P500 high, HVDC high, SD low (= run)**: for 56 to 61 ms at power-off, 6 ms at power-on, and continuously from 03:02:40.35 on (J-Link connected). LH/RH stay low |

## `2026-12-22_sweep-build-c859d80/` — swept-start build flashed, real Pi

| File | Measurement | Result |
|---|---|---|
| `boot_reset_2MHz_4s.raw.gz` | UART boot text after a reset | `Build: git c859d80, HV_MONO_FULL_CEILING=0 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2`. P500 high, HVDC high, SD low during the 79 ms of the reset, with the Pi disconnected |
| `roll_03*_10MHz_15s.raw.gz` | analyser 10 MHz, four starts with the real Pi | **4 of 4 starts sweep:** first 10 periods 1660 to 1670 ns (599 to 602 kHz), 1742-1746 / 1825-1829 / 1908-1910 / 1992-1994 ns at 0.5 / 1.0 / 1.5 / 2.0 ms, 2000 ns at 2.00 ms, never shorter afterwards, never both high. Sequence times as in the default build. One press 1.8 s after a stop discarded |

## `2026-12-22_full-ceiling-2c93180/` — full-ceiling build flashed, ten treatments

| File | Measurement | Result |
|---|---|---|
| `boot_reset_2MHz_4s.raw.gz` | UART boot text after a reset | `monopolar HV ceiling 5000mV (FULL)`, `Build: git 2c93180, HV_MONO_FULL_CEILING=1 START_SWEEP_ENABLE=1 START_SWEEP_START_HZ=600000 START_SWEEP_MS=2` |
| `rec_04*_100kHz_300s.raw.gz` (six files) | analyser 100 kHz, 04:03 to 04:38, ten treatments of 28 to 67 s at slider 20 to 100 % | P500 17.8 / 27.8 / 37.8 / 47.8 / 57.8 / 67.8 / 77.8 / 97.8 % for Pi PWM 59 / 64 / 69 / 74 / 79 / 84 / 89 / 99 %. No discarded press, no early stop. First pulse 201.9 to 203.8 ms after Pi_Footswitch; HVDC and P500 off within 0.02 ms of the release; release debounce 2.0 to 2.9 ms. Sweep not visible at this rate |

## File formats

- Scope `.csv`: time in s from the trigger (or capture start), then volts at the probe
  tip: CH1 LH, CH2 RH, CH3 charger output, CH4 HV command after the analogue stage.
- Analyser `.raw.gz`: gunzip, then one little-endian 16-bit word per sample, bit n =
  CHn (CH0 P500, CH1 LED, CH9 PiEN, CH11 Pi PWM, CH13 Pi_Footswitch, CH14/CH15 the
  LH/RH pair). `.sr` is a sigrok session file.

## How the numbers were obtained

Capture: `tools/scope.py` (scope), `la_pwm` from `tools/la_pwm.c` (analyser and
stimulus). Analysis: `tools/analysis/` (one script per kind of file, table in its
README). Setup of each session: the `README.md` in each dated folder.

## Not measured yet

The HV bus (also during treatments on mains without the RF board: the supply gets a command up to 0.72 V); anything with the RF board; bipolar mode;
PiEN removal during a treatment; mode change during a treatment; fault input; a 10 MHz capture of a stop on the joined unit; the real pedal.
