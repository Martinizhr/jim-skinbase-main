# 22 December 2026 — joined unit, treatments (bench scope recorded the power side)

Results: `FIRMWARE_ANSWERS.md`, section "Joined unit, treatments". Bench-side records
of the same presses are on `origin/bench`.

Setup as in `../2026-12-22_joined-dry-run/` (same analyser channels, same build:
default, 700 mV ceiling, no swept start). The state of the HV supply was not recorded
on this side. Analyser: four consecutive recordings of 300 s at 100 kHz, all 16
channels; 1.3 s are missing between the first and the second, 8 ms between the others.

| File | First sample (PC clock, +-0.3 s) | Content |
|---|---|---|
| `rec_0245_100kHz_300s.raw.gz` | 02:45:03.95 | 50 % press, one discarded press, two 100 % presses |
| `rec_0250_100kHz_300s.raw.gz` | 02:50:05.35 | one 74 s treatment at 100 % |
| `rec_0255_100kHz_300s.raw.gz` | 02:55:05.60 | four presses at 20 %, 3.5 to 4.9 s apart |
| `rec_0300_100kHz_300s.raw.gz` | 03:00:05.85 | no press. Board power off at 03:01:57.75, on again at 03:02:39.92, processor stopped 0.43 s later |

The press at about 02:41 that the bench scope has is not here: recording began at 02:45:04.

Script: `tools/analysis/la_presses.py T0 FILE [T0 FILE ...]` (T0 = the clock time above).
Format: one little-endian 16-bit word per sample, bit n = CHn.
