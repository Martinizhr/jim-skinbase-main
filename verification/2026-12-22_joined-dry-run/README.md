# 22 December 2026 — joined unit, dry run (HV supply mains off, J-Link unplugged)

Request: bench note 7. Results: `FIRMWARE_ANSWERS.md`, section "Joined unit, dry run".

Setup: main board, Raspberry Pi with the production app, HV supply (mains OFF) and
Rev A RF driver board wired together. The footswitch was a jumper pushed on and off by
hand, not the pedal. The analyser's generator outputs were not connected. P500 pull-up
not reworked.

Analyser channels as found: CH0 P500, CH1 LED, CH2 HVDC (P014), CH3 SD (P102),
CH4 footswitch input (P410), CH5 debug UART TX (P302), CH6 and CH7 constant high (not
identified), CH8 PiTreatEn, CH9 PiEN, CH10 PiSounder, CH11 Pi PWM, CH12 Pi_Temp_OS,
CH13 Pi_Footswitch, CH14 and CH15 the LH/RH pair (CH14 pulses first).

Files (one little-endian 16-bit word per sample, bit n = CHn; `gunzip -k` first):
- `session_100kHz_300s.raw.gz` — 300 s at 100 kHz. Mode to bipolar at 33.7 s, back to
  monopolar at 80.4 s. Presses: bipolar 20 % (45 s), bipolar 50 % (71 s), monopolar
  20 % (84 s), 50 % (99 s), 100 % (163 s), 0 % (174 s).
- `start_mono50_10MHz_2s8.raw.gz` — 2.8 s at 10 MHz, cut from a 15 s recording (from
  12.2 s on): one start, monopolar, slider 50 %. The release is not in it.

Scripts (`tools/analysis/`): `la_all_channels.py FILE RATE`, `la_pi_session.py FILE`
(100 kHz file), `la_first_pulses.py FILE` and `la_uart_ramp.py FILE` (10 MHz file; the
times they print are relative to the start of the cut file).
