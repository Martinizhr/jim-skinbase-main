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
| `la_all_channels.py FILE.raw RATE_HZ` | any `la_pwm` capture | all 16 channels without names: start level, edges, edge times (to identify wires) |
| `la_pi_session.py FILE.raw` | `session_100kHz_300s.raw` (22 Dec) | Pi PWM frequency and duty per PiEN window, P500 duty per treatment, LED, footswitch input edges |
| `la_first_pulses.py FILE.raw` | 10 MHz capture of a start | LH/RH periods and widths from the first pulse, which channel leads, overlap |
| `la_uart_ramp.py FILE.raw` | 10 MHz capture of a start | decodes the UART status lines on CH5; P500 ramp; Pi PWM jitter |
| `la_presses.py T0 FILE.raw[.gz] ...` | 100 kHz recordings of the joined unit (22 Dec) | every press: clock time, mode, Pi PWM, PiEN, start and stop times, pedal release to drive off, discarded presses |
| `la_sweep_starts.py FILE.raw RATE_HZ` | 10 MHz capture with one or more starts | per start: first periods, period at 0.5 to 2.5 ms, time to 2000 ns |
| `la_roll_detail.py T0 FILE.raw.gz ...` | the same files | all events in order; widths and gaps in the first 3 ms of each start |
| `scope_autowatch.py OUTDIR SECONDS TIME_DIV_INDEX` | the scope | free-running recorder; saves captures with activity |

Capture tools: `tools/scope.py` (scope), `~/sr/bin/la_pwm` built from `tools/la_pwm.c`
(analyser, with stimulus). See `docs/notes/bench-tools.md`.
