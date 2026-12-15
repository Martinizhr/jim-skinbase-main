# Build, FSP variant, linker, clock

Moved unchanged from `CLAUDE.md`.

## Where the board support lives (3 pieces, 2 outside the repo)

1. `boards/custom_ra6t1.json` — in repo. Board def (`ra6t1`, Cortex-M4,
   512K/64K, fsp, jlink, `f_cpu=20000000`).
2. FSP variant **`CUSTOM_RA6T1`** at
   `~/.platformio/packages/framework-renesas-fsp/variants/CUSTOM_RA6T1/`
   — hand-authored equivalent of a Renesas Smart Configurator (RASC) output.
3. Builder patches in `~/.platformio/platforms/renesas-ra/builder/`:
   - `frameworks/fsp.py` — added an `ra6t1` branch (`bsp/mcu/ra6t1` +
     `sublibs_ra6t1 = ["r_ioport", "r_gpt", "r_iic_master"]`, `_RA_CORE=CM4`).
     Add more `r_*` modules here (+ their `fsp_cfg` headers) as peripherals grow.
   - `main.py` — J-Link upload now feeds the `.bin` to `loadbin` (was a `.hex`,
     which is wrong for `loadbin`).

**Items 2 and 3 live in the installed PlatformIO packages** (not where the build
looks them up from), so they are lost on a platform/framework reinstall or on
another machine. They are **snapshotted into `vendor/`** and kept in sync with
`tools/sync_fsp_support.sh`: run `save` after editing any variant/builder file
(then commit), and `restore` (+ `pio run -t clean`) after a clean install or on a
new machine. See `vendor/README.md`. The build still compiles the live
`~/.platformio` copies — `vendor/` is a tracked mirror, not the build input.


## Gotchas

- **Framework header changes need a clean rebuild (read this first).** Editing a
  variant header (e.g. `bsp_clock_cfg.h`, `bsp_mcu_family_cfg.h`) does NOT
  trigger recompilation of the cached `libFSPFramework.a` — `pio run` relinks the
  stale archive and your change is silently ignored. Always
  `pio run -t clean && pio run` after editing any variant/framework file. (This
  masked a clock change for a while and sent debugging down the wrong path.)
- **SRAM base is `0x1FFE0000`.** The MINIMA (ra4m1) base used 0x20000000; wrong
  for RA6T1. Set in the variant's `memory_regions.ld`.
- **The Arduino `fsp.ld` drops the OFS registers.** The stock variant linker
  script (copied from MINIMA) does not place `.rom_registers`, because Arduino
  boards keep OFS in a bootloader. For a no-bootloader image you MUST place them
  at absolute 0x400 — done in the variant `fsp.ld` (`. = __ROM_Start + 0x400;
  KEEP(*(.rom_registers*))`). Verify with `xxd -s 0x400 -l 8 firmware.bin`:
  expect OFS0=`ffffffff`, OFS1=`fffdffff` (HOCO field = 20 MHz).
- **Archive-pull trap: symbols only referenced weakly get dropped.** Two FSP
  generated TUs export symbols that nothing references strongly, so the linker
  never pulls them from the static archive and silent-wrong defaults win:
  (1) `bsp_rom_registers.c` → OFS/ID-code dropped; (2) `vector_data.c` →
  `g_vector_table` empty and `g_interrupt_event_link_select` falls back to the
  weak all-zero default in `bsp_irq.c`, so **no interrupt is ever routed to the
  NVIC** (symptom: ISR never fires, e.g. the PWM-DAC duty stuck at 0). Fix for
  both: define them in `tmp_gen_c_files/common_data.c`, which IS linked (main
  references `g_ioport`). When adding an interrupt, add its slot to the
  `g_vector_table` / `g_interrupt_event_link_select` initializers there and the
  `VECTOR_NUMBER_*` macro + ISR prototype in `ra_gen/vector_data.h`, then set the
  driver's `*_irq` to that `VECTOR_NUMBER_*` and `*_ipl` to a priority. Verify it
  linked: `xxd -s 0x40 -l 8 firmware.bin` should show the ISR address, not `FFFF`.
- **Do NOT emit the ID code (OSIS) array.** It links at ~`0x01010018`, which
  makes `objcopy -O binary` pad `firmware.bin` to ~16 MB and breaks flashing
  (`Verify failed @ 0x00080000`). Leave the ID code erased/unlocked. A healthy
  `firmware.bin` is only a few KB.
- **`pio run -t upload` is noisy/unreliable here.** PlatformIO's J-Link script
  uses `-autoconnect` + aggressive halt-after-reset that this RA6T1 rejects
  (`Failed to power up DAP`, `CPU could not be halted`). A plain
  `connect → halt → loadbin` (J-Link NORMAL reset) works. `pio` reports SUCCESS
  even when JLink failed to connect — always check JLink's own output.
- **J-Link speed:** 4000 kHz (default) was flaky; **1000 kHz** is reliable
  (`debug_speed = 1000` in `platformio.ini`).
- **`R_BSP_SoftwareDelay` runs ~25% long with the default settings.** Its delay
  loop actually costs ~5 cycles/iteration here, but FSP assumes
  `BSP_DELAY_LOOP_CYCLES = 4`, so every software delay is ~1.25× too long
  (measured on the logic analyzer: 100 ms request → 125 ms, clock-independent).
  Fixed with `build_flags = -DBSP_DELAY_LOOP_CYCLES=5` in `platformio.ini`
  (re-measured: 99.95 ms, 5.00 Hz). For timing that must be exact/jitter-free,
  use a hardware timer (GPT/AGT) instead of software delay. NOTE: this is a
  delay-loop calibration issue, NOT a clock error — the registers confirm
  HOCO/SystemCoreClock = 20 MHz as configured.
- **Main stack is only 1 KB (`BSP_CFG_STACK_MAIN_BYTES 0x400`).** The UART text
  buffers in `main.c` are `static` for that reason; do not put large arrays on the
  stack.

## Clock

> **TODO (deferred — item 6):** switch the PLL source from **HOCO → the fitted
> external crystal** (`PLL_SOURCE = MAIN_OSC`, set `XTAL_HZ`), then **revalidate**
> 500 kHz PWM, 1 kHz PWM-DAC, I2C, and UART timing. Needs crystal-start
> verification. Not yet done — everything below still runs on the HOCO-sourced PLL.

**Current: 120 MHz from the PLL** (HOCO 20 MHz → PLL ×12 ÷2 = 120 MHz). ICLK =
PCLKA = PCLKC = PCLKD = 120 MHz; PCLKB = FCLK = 60 MHz. PCLKD = 120 MHz gives the
fine PWM duty resolution (500 kHz = 240 counts ≈ 0.42 %). HOCO is still the 20 MHz
PLL source (OFS1 unchanged), and no external crystal is used.

- **The PLL was pre-configured to 120 MHz; only the *source* select changed.**
  `bsp_clock_cfg.h` already had `PLL_SOURCE=HOCO`, `PLL_MUL=×12`, `PLL_DIV=÷2`
  and all the dividers right — going to 120 MHz was the one line
  `BSP_CFG_CLOCK_SOURCE = BSP_CLOCKS_SOURCE_CLOCK_PLL` (was HOCO). FSP sets flash
  wait-states / high-speed mode automatically. Keep `f_cpu` in
  `boards/custom_ra6t1.json` in sync (120000000L).
- **Anything clocked off PCLKD/PCLKB had to be recomputed** for 120/60 MHz: GPT
  periods (LH/RH 240, PWM-DAC 120000, GPT1 capture counts ×6), and the I2C divider
  (`cks=4, brh=17, brl=18` for 100 kHz at PCLKB 60 MHz).
- **Verifying the live clock over J-Link:** `R_SYSTEM` base is **0x4001E000** (not
  0x40047000). `SCKSCR` @0x4001E026 = `5` (PLL). `SCKDIVCR` @0x4001E020 fields:
  PCKD[0] PCKC[4] PCKB[8] PCKA[12] BCK[16] **ICK[24] FCK[28]** (0=/1, 1=/2). Or
  just read `SystemCoreClock` in RAM (= 120000000) and check the LED/PWM rates.
  The software-delay LED runs ~5 % slow at 120 MHz (flash wait-states change the
  loop cost; cosmetic — PWM/I2C are hardware-timed; re-tune
  `BSP_DELAY_LOOP_CYCLES` if exact blink timing matters).

## Build / flash (original wording)

```
pio run                       # -> .pio/build/custom_ra6t1/firmware.{elf,bin}
pio run -t clean && pio run   # ALWAYS do this after editing a variant/framework
                              # file — header-only changes are otherwise silently
                              # ignored (cached archive). See gotchas.
```

**Flashing: use the manual J-Link recipe below, not `pio run -t upload`.**
The probe is a SEGGER J-Link (SWD). System `JLinkExe` is required (installed at
/usr/bin/JLinkExe). The inline script below is canonical (session copies under
`/tmp/claude-*` are ephemeral). Reliable sequence:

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
Expect: `Programming flash ... O.K.` and `Verify successful.`
SWD wiring: **SWDIO→P108, SWCLK→P300, GND, VTref→3V3** (J-Link reports
`VTref=3.3xxV` when wired right).
