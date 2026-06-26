# Custom RA6T1 board — P106 blink (FSP)

PlatformIO project for a **custom board using the Renesas R7FA6T1AD3CFM#AA0**
(RA6T1 group, Arm Cortex‑M4F, 120 MHz capable, 512 KB flash / 64 KB SRAM /
8 KB data flash, LQFP‑64). The application blinks the **fault light on P106**
twice a second using the Renesas FSP IOPORT driver — a "hello world" to prove
the toolchain, clocks and board bring‑up.

## Build / upload

```
pio run            # build -> .pio/build/custom_ra6t1/firmware.{elf,bin}
pio run -t upload  # flash via J-Link (SWD)
```

The image boots directly from address 0x0 (no bootloader): CPU vectors at 0x0,
the MCU option‑setting registers (OFS0/OFS1/MPU) at 0x400, code, then `.data`/
`.bss`/stack in SRAM at 0x1FFE0000.

## What makes up the board support

The `renesas-ra` PlatformIO platform ships board/variant support only for the
Arduino RA boards, so three pieces were added for this MCU. **Two of them live
outside this repository**, inside the installed PlatformIO packages — re‑apply
them if the platform/framework is reinstalled or used on another machine.

1. **`boards/custom_ra6t1.json`** (in this repo) — board definition: `ra6t1`
   MCU, Cortex‑M4, 512 KB/64 KB, FSP framework, J‑Link debug.

2. **FSP variant `CUSTOM_RA6T1`** (in the framework package):
   `~/.platformio/packages/framework-renesas-fsp/variants/CUSTOM_RA6T1/`
   This is the equivalent of what the Renesas Smart Configurator (RASC) would
   generate. Key files:
   - `memory_regions.ld` — RA6T1 memory map (flash 0x0/512 KB, **SRAM
     0x1FFE0000/64 KB**, data flash 0x40100000/8 KB), `FLASH_IMAGE_START = 0x0`.
   - `fsp.ld` — linker script. Unlike the Arduino script it **places
     `.rom_registers` at 0x400** so the OFS registers are in the image.
   - `includes/ra_cfg/fsp_cfg/bsp/bsp_mcu_family_cfg.h` — `BSP_MCU_GROUP_RA6T1`,
     112 vector entries, HOCO 16/18/20 MHz map, OFS0/OFS1, MPU defaults.
   - `includes/ra_cfg/fsp_cfg/bsp/bsp_mcu_device_pn_cfg.h` — `BSP_MCU_R7FA6T1AD3CFM`,
     sizes, LQFP‑64.
   - `includes/ra_gen/bsp_clock_cfg.h` — clock tree (see below).
   - `tmp_gen_c_files/pin_data.c` — pin table; **P106 = output**.
   - `tmp_gen_c_files/common_data.c` — IOPORT instance + the OFS/ID‑code arrays
     (see note below), `tmp_gen_c_files/vector_data.c` — empty (no IRQs).

3. **Builder patch** `~/.platformio/platforms/renesas-ra/builder/frameworks/fsp.py`
   — added an `ra6t1` branch that compiles `bsp/mcu/ra6t1` + `r_ioport` and
   defines `_RA_CORE=CM4`.

### Why OFS lives in `common_data.c`

FSP's `bsp_rom_registers.c` only exports *static* symbols, so when the FSP
sources are compiled into a static archive the linker never pulls that object
in and the OFS registers/ID code get dropped. For a no‑bootloader image they
must be present, so identical definitions (driven by the same config macros)
are placed in `common_data.c`, which is always linked. The OFS values are
verified in the build: OFS0 = `0xFFFFFFFF` (watchdogs disabled), OFS1 =
`0xFFFFFDFF` (HOCO field = 20 MHz).

## Clock configuration

Default is a **conservative, crystal‑free clock: ICLK = HOCO @ 20 MHz, no PLL**.
This is chosen so the firmware boots on the board regardless of whether a main
crystal is fitted. To run at the full **120 MHz**, edit `bsp_clock_cfg.h` in the
variant. All‑internal option (no crystal):

```
BSP_CFG_PLL_SOURCE  = BSP_CLOCKS_SOURCE_CLOCK_HOCO   /* 20 MHz */
BSP_CFG_PLL_DIV     = BSP_CLOCKS_PLL_DIV_1
BSP_CFG_PLL_MUL     = BSP_CLOCKS_PLL_MUL_6_0          /* 20 x6 = 120 MHz */
BSP_CFG_CLOCK_SOURCE= BSP_CLOCKS_SOURCE_CLOCK_PLL
BSP_CFG_ICLK_DIV    = BSP_CLOCKS_SYS_CLOCK_DIV_1      /* 120 MHz */
BSP_CFG_PCLKB_DIV   = BSP_CLOCKS_SYS_CLOCK_DIV_2      /* <= 60 MHz */
BSP_CFG_FCLK_DIV    = BSP_CLOCKS_SYS_CLOCK_DIV_2      /* <= 60 MHz */
```

If the board has a crystal, set `BSP_CFG_XTAL_HZ`, switch `BSP_CFG_PLL_SOURCE`
to `MAIN_OSC` and pick a multiplier giving 120–240 MHz PLL output, then keep the
`f_cpu` in `boards/custom_ra6t1.json` in sync.

## Values worth confirming against your hardware / RASC

These were derived from the RA6T1 datasheet + User's Manual and RA6‑family FSP
files (the per‑project headers are not published by Renesas). High confidence,
but a one‑time RASC blinky for R7FA6T1AD3CFM is the definitive cross‑check:

- **OFS1** base and **MPU PC0/PC1** values (taken from the RA6M1 sibling).
- The exact `BSP_CFG_MCU_PART_*` spellings.

Confirmed from primary docs: SRAM @ 0x1FFE0000 (UM Table 14.2), 512 K/64 K/8 K
(datasheet Table 1.12), 112 vector entries, HOCO 16/18/20 MHz, `PART_SERIES = 6`.
