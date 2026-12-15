# CLAUDE.md — custom RA6T1 board (jim-skinbase)

PlatformIO + Renesas FSP firmware for a custom board with an R7FA6T1AD3CFM
(RA6T1, Cortex-M4F, LQFP-64). No bootloader. 120 MHz from the PLL (HOCO source).

## Read first
- `BOARD.md` — pin map, wiring, what each output does. Keep it current.
- `README.md` — user-facing summary.
- `FIRMWARE_ANSWERS.md` — Rev A answers and verification state.
- `docs/notes/` — detail per topic; read the one that matches the task:
  - `status.md` — what the firmware does today, in one long paragraph
  - `build-and-variant.md` — linker/OFS, interrupts in the variant, clock
  - `gpt-pwm.md` — LH/RH timer (GPT6), PWM-DAC, PiPWM capture, swept start
  - `peripherals.md` — footswitch and mirrors, I2C/LM75, UART console
  - `bench-tools.md` — J-Link, logic analyser, oscilloscope, live-state scripts
- `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md` — logic-analyser how-to.
- `docs/` — datasheets and user's manuals. Put every new part's datasheet there.

## Rules
- **Rev A work is an exchange with a bench-side assistant over GitHub.**
  `git fetch origin` and read `origin/bench:bench/` before each session. Write
  only on `rev-a-transformer`, push after each step, never commit to `main` or
  `bench`, never merge. Answers go in `FIRMWARE_ANSWERS.md`, measurement files
  under `verification/`.
- **Never flash a board that is connected to the RF driver or the HV supply.**
- **This J-Link powers the board** (3.3 V on its reference pin). It must be
  unplugged before mains is connected.
- **Never add `-DHV_MONO_FULL_CEILING=1` casually.** A normal build has the
  700 mV bring-up ceiling; 40 % duty is bench-measured only up to 150 V bus.
- After any change to `src/treat_seq.c` or `src/drive_wave.c`, run
  `tools/host_test.sh`. It tests arithmetic and sequence, not interrupt timing.
- After editing any FSP variant or builder file: `pio run -t clean && pio run`
  (header changes are otherwise silently ignored), then
  `tools/sync_fsp_support.sh save` and commit `vendor/`.
- Only the 1 ms tick ISR (GPT11) touches the pin function registers and GPT6
  (plus the sweep ISR while a sweep runs). GPT11 never stops.
- Main stack is 1 KB: no large arrays on the stack (UART buffers are `static`).

## Build and flash
```
pio run                       # -> .pio/build/custom_ra6t1/firmware.{elf,bin}
pio run -t clean && pio run   # after any variant/framework edit
```
Flash with the manual J-Link recipe, not `pio run -t upload`:
```
JLinkExe -device R7FA6T1AD -if SWD -speed 1000 -NoGui 1 -CommanderScript <script>
# script:
si SWD
speed 1000
connect
halt
loadbin <abs path>/.pio/build/custom_ra6t1/firmware.bin, 0x0
verifybin <abs path>/.pio/build/custom_ra6t1/firmware.bin, 0x0
r
g
qc
```
Expect `Programming flash ... O.K.` and `Verify successful.` Check JLink's own
output; `pio` reports success even when the probe failed. SWD: SWDIO→P108,
SWCLK→P300, GND, VTref→3V3. A healthy `firmware.bin` is a few KB, with
`ffffffff fffdffff` at offset 0x400.

## Device facts
- Code flash 512 KB @ `0x00000000`; **SRAM 64 KB @ `0x1FFE0000`** (not 0x20000000)
- Data flash 8 KB @ `0x40100000`; 112 vector-table entries (16 core + 96 IRQ)
- HOCO options 16/18/20 MHz; `BSP_CFG_MCU_PART_SERIES = 6`; package FM = LQFP-64
- PCLKD 120 MHz (500 kHz PWM = 240 counts); PCLKB 60 MHz

## Board support outside the repo
The FSP variant `CUSTOM_RA6T1` and two builder patches live in `~/.platformio`
and are mirrored in `vendor/` (`vendor/README.md`). The build compiles the live
copies. A new interrupt needs a slot in the variant's `common_data.c` and
`vector_data.h`; see `docs/notes/build-and-variant.md`.

## Paths
- PlatformIO: `~/.platformio/penv/bin/pio`
- GCC: `~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-*`
- FSP framework: `~/.platformio/packages/framework-renesas-fsp/`
- sigrok: `export PATH="$HOME/sr/bin:$PATH" LD_LIBRARY_PATH="$HOME/sr/lib"`
- Scratchpad (J-Link scripts etc.): the session scratchpad dir under `/tmp/claude-*`.

## Open
- Deferred: switch the PLL source from HOCO to the external crystal, then
  revalidate PWM, PWM-DAC, I2C and UART timing (`docs/notes/build-and-variant.md`).
