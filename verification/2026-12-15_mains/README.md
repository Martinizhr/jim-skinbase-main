# 15 December 2026 — board on mains, J-Link removed, RF board not connected

Results and one row per file: `../INDEX.md`. Method and numbers:
`FIRMWARE_ANSWERS.md`, sections "First mains power-on" and "HV command as a voltage".

Setup: main board alone on its mains supply (3.3 V, 5 V, 12 V present), default
firmware build (700 mV ceiling, no swept start). PiEN tied to 3.3 V. Analyser PWM1 →
footswitch input (P410), PWM2 → Pi PWM (P104, 1 kHz). Scope (x10 probes): CH1 LH,
CH2 RH, CH3 charger output (no cell fitted), CH4 HV command after the analogue stage.
Analyser: CH0 P500 pin, CH1 LED, CH9 PiEN, CH11 Pi PWM, CH13 Pi_Footswitch.

Files:
- `power_HHMMSS_mmm.csv` — first power cycle, free-running scope captures; the name is
  the PC clock time of the capture. `0126*` = switch-off, `0127*` = switch-on.
- `cycle2_*`, `cycle3_*`, `cycle4_*` — three more off/on cycles, 5 kS/s.
- `hv_command_power_on.csv` — the three power-on captures as one table, for simulation.
- `*.raw.gz` — analyser recordings of the same cycles (format in `../INDEX.md`).
- `start_ramp_99pct.*`, `stop_99pct.*` — HV command voltage at a start and a stop.
- `*.png` — pictures of the above.

Scripts that produced the numbers: `tools/analysis/` (`scope_power_cycles.py`,
`la_raw_summary.py`).
