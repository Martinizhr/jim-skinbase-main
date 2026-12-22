# 22 December 2026 — swept-start build `c859d80` on the board, real Pi

Results: `FIRMWARE_ANSWERS.md`, section "Swept-start build on the board".

Build: commit `c859d80` with `-DSTART_SWEEP_ENABLE=1`, nothing else changed (700 mV
ceiling, 40 %, 600 kHz start, 2 ms). Flashed over J-Link with the Pi disconnected,
verify successful. Analyser channels as in `../2026-12-22_joined-dry-run/`.

| File | Content |
|---|---|
| `boot_reset_2MHz_4s.raw.gz` | 4 s at 2 MHz around a debugger reset, no Pi: boot text on CH5 (UART), pins during the reset |
| `roll_032537_10MHz_15s.raw.gz` | 15 s at 10 MHz from 03:25:37: two starts (the second runs past the end) |
| `roll_032554_10MHz_15s.raw.gz` | from 03:25:54: that stop, one discarded press, one start |
| `roll_032610_10MHz_15s.raw.gz` | from 03:26:10: one start and its stop |

About 0.8 s are missing between consecutive files. Real Pi and footswitch, monopolar,
slider 20 %. Whether the RF board and the HV supply were connected was not recorded
on this side.

Scripts (`tools/analysis/`): `la_sweep_starts.py FILE.raw 10000000` (period against time
for every start), `la_roll_detail.py HH:MM:SS FILE.raw.gz ...` (all events, widths, gaps).
