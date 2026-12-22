# 22 December 2026 — full-ceiling build `2c93180` on the board, treatments

Build: commit `2c93180` with `-DSTART_SWEEP_ENABLE=1 -DHV_MONO_FULL_CEILING=1`, nothing
else changed. Flashed over J-Link at 03:40 (first attempt timed out, second: verify
successful). Results: `FIRMWARE_ANSWERS.md`, section "Full-ceiling build on the board".

Real Pi and footswitch, monopolar. Analyser channels as in
`../2026-12-22_joined-dry-run/`; consecutive recordings of 300 s at 100 kHz, a few
milliseconds missing between them. The state of the RF board and the HV supply was
not recorded on this side.

| File | First sample (PC clock, +-0.3 s) | Treatments |
|---|---|---|
| `boot_reset_2MHz_4s.raw.gz` | 03:41 | none: boot text on CH5 (UART) after a debugger reset, 2 MHz |
| `rec_040316_100kHz_300s.raw.gz` | 04:03:16.9 | 1, 2, 3 |
| `rec_040816_100kHz_300s.raw.gz` | 04:08:16.4 | 4, start of 5 |
| `rec_041316_100kHz_300s.raw.gz` | 04:13:16.7 | end of 5, 6, start of 7 |
| `rec_041817_100kHz_300s.raw.gz` | 04:18:16.9 | end of 7, 8 |
| `rec_042317_100kHz_300s.raw.gz` | 04:23:17.2 | 9 |
| `rec_043317_100kHz_300s.raw.gz` | 04:33:17.7 | 10 |

The recording 04:28:17 to 04:33:17 held no press and was not kept.

Script: `tools/analysis/la_presses.py T0 FILE [T0 FILE ...]`. It treats a press that
continues over a file boundary as a new press "from file start" and prints "NO
TREATMENT" for it because it sees no HVDC edge; treatments 5 and 7 are such cases
and ran without interruption (HVDC high at the end of one file and at the start of the next).
