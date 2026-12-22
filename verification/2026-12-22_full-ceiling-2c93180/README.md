# 22 December 2026 — full-ceiling build `2c93180` on the board

Build: commit `2c93180` with `-DSTART_SWEEP_ENABLE=1 -DHV_MONO_FULL_CEILING=1`, nothing
else changed. Flashed over J-Link at 03:40 (first attempt timed out, second: verify
successful). Results: `FIRMWARE_ANSWERS.md`, section "Full-ceiling build on the board".

| File | Content |
|---|---|
| `boot_reset_2MHz_4s.raw.gz` | 4 s at 2 MHz around a debugger reset: boot text on CH5 (UART) |

No treatment has been recorded with this build yet.
