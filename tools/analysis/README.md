# Analysis scripts used for `verification/`

Kept as they were run on 15 December 2026 (short, no options beyond those shown). Run from
the repository root. Analyser `.raw.gz` files must be unpacked first (`gunzip -k`).
The scope scripts need numpy; `scope_autowatch.py` needs the scope environment
(`tools/scope_setup.sh`, run with `~/.local/share/jim-scope/bin/python`).

| Script | Input | Gives |
|---|---|---|
| `scope_edges.py FILE.csv` | scope capture of LH/RH (T1, T2) | pulse widths, LH→RH delay, gaps, period, overlap |
| `scope_sweep.py` | the `T9_sweep_*.csv` files (paths inside) | swept start: period against time, compared with the expected line |
| `la_sweep.py FILE.raw` | `T9_sweep_whole_100MHz.raw` | every period of one sweep: widths, gaps, overlap, time to 500 kHz |
| `la_sequence.py FILE.raw RATE_HZ` | `S1_S4_sequence_2MHz.raw` 2e6 | start and stop times relative to Pi_Footswitch (P207) |
| `scope_power_cycles.py DIR` | folder of `power_HHMMSS_mmm.csv` from `scope_autowatch.py` | joins the captures in time; HV command and charger levels around power-on/off |
| `la_raw_summary.py FILE.raw RATE_HZ [n]` | any `la_pwm` capture | per channel: start level, edges, first n edge times |
| `la_sr_summary.py FILE.sr [n]` | sigrok session file | the same for `.sr` |
| `scope_autowatch.py OUTDIR SECONDS TIME_DIV_INDEX` | the scope | free-running recorder; saves captures with activity |

Capture tools: `tools/scope.py` (scope), `~/sr/bin/la_pwm` built from `tools/la_pwm.c`
(analyser, with stimulus). See `docs/notes/bench-tools.md`.
