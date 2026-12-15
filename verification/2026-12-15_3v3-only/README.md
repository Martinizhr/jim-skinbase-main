# Measurements of 15 December 2026, board on 3.3 V only

Board powered through the J-Link's 3.3 V reference pin; no mains, no 12 V, no HV.
PiEN tied to 3.3 V; the logic analyser's generator outputs drive the footswitch
input (PWM1 -> P410) and Pi PWM (PWM2 -> P104, 1 kHz). Monopolar.

| File | What |
|---|---|
| `reset_la_5MHz.sr`, `reset_scope.*` | outputs through a processor reset (sigrok session file; scope CSV/PNG) |
| `T1_start_*.csv` | oscilloscope, 250 MS/s, first pulses of 11 starts (default build) |
| `T2_running_250MSps.*` | oscilloscope, running drive (default build) |
| `S1_S4_sequence_2MHz.raw.gz` | logic analyser, 2 MHz, one complete start and stop (default build) |
| `T9_sweep_*.csv`, `T9_after_sweep_running_250M.csv` | oscilloscope, swept start at several time scales |
| `T9_sweep_whole_100MHz.raw.gz` | logic analyser, 100 MHz, 80 ms containing one whole swept start |

Oscilloscope CSV: time in seconds from the trigger, then volts at the probe tip for
CH1 LH, CH2 RH, CH3 charger, CH4 HV command (the last two carry nothing here).

Logic analyser `.raw.gz`: after gunzip, one little-endian 16-bit word per sample,
bit n = analyser channel CHn (CH0 P500, CH1 LED, CH9 PiEN, CH11 Pi PWM,
CH13 Pi_Footswitch, CH14 and CH15 the LH/RH pair). Written by `tools/la_pwm`.
