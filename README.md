# Custom RA6T1 board firmware (PlatformIO + Renesas FSP)

Firmware for a **custom board built around the Renesas R7FA6T1AD3CFM#AA0**
(RA6T1 group, Arm Cortex‑M4F, 512 KB flash / 64 KB SRAM / 8 KB data flash,
LQFP‑64). It boots **directly from the application at 0x0 — no bootloader**.
Core clock is **120 MHz** (PLL ×12 ÷2 from the internal 20 MHz HOCO, crystal‑free;
see Clock below).

This started as a P106 "hello‑world" blink and has grown into the analog
front‑end controller for a Raspberry‑Pi‑driven treatment device.

## What it does

All of the following are implemented and validated on a Kingst LA1016 logic
analyzer and over a SEGGER J‑Link. See **`BOARD.md`** for the full pin map / LA
channel assignments and **`CLAUDE.md`** for build details and hard‑won gotchas.

- **Fault LED (P106)** — heartbeat blink.
- **LH/RH phase PWM (GPT6 → P401/P400)** — 500 kHz pair, same duty, RH 180° out
  of phase with LH (two interleaved pulses, ≤45 % duty, no overlap).
- **PWM‑DAC (GPT11 → P500)** — 1 kHz PWM → RC low‑pass = the HV‑PSU control
  voltage (DAC 100 % = 5 V); duty driven by the measured PiPWM duty (below).
- **LM75BD temperature sensor (I2C, `r_iic_master`, IIC1 → P205/P206, addr 0x48)**
  — programs the OS over‑temp output + trip points, reads temperature; the OS
  line **Temp_OS (P409) is inverted-mirrored → Pi_Temp_OS (P112)** (active-high:
  cool=LOW, over-temp=HIGH — the real Pi expects active-high). Trip points
  Tos=50 °C / Thyst=45 °C.
- **Footswitch (P410) → Pi_Footswitch (P207)** — debounced level mirror.
- **PiSounder (P101) → Sounder/buzzer (P407)** — level mirror.
- **Safety interlock + start/stop sequence (Rev A, branch `rev-a-transformer` —
  not yet verified on hardware)** — treatment runs only when **PiEN (P200) HIGH,
  the footswitch (P410) pressed and PiPWM present**. Start: **SD run → 100 ms →
  LH/RH on with HV command 0 → 20 ms → HVDC on → HV command ramps up (500 ms full
  scale)**. Stop: LH/RH, HV command and HVDC off in the same 1 ms tick, SD shutdown
  100 ms later, then a **3 s restart pause** (a minimum pause, not a discharge
  guarantee). RF starts only on a footswitch press that begins after the pause;
  after any stop, reset or fault a held footswitch does nothing. Logic in `src/treat_seq.c`, PC test
  `tools/host_test.sh`. Safe boot = everything off.
- **Pi master‑control:**
  - **PiEN (P200)** — master enable (one half of the treatment permit; see above).
  - **PiPWM (P104 = GTIOC1B)** — incoming PWM whose duty is measured continuously
    by GPT1 input capture and mapped (**per mode**) to the HV‑PSU voltage = PWM‑DAC
    duty: Bipolar **50–85 % → 0–2.5 V**, Monopolar **50–100 % → 0 … ceiling**
    (default build: **0.7 V bring-up ceiling**; 5.0 V only with
    `-DHV_MONO_FULL_CEILING=1`). LH/RH duty: **Monopolar fixed 40 %**, Bipolar per
    its bench curve 45 %→30 % (see BOARD.md).
  - **PiTreatEn (P111) → RLY (P408)** — relay driven to the inverse of the mode
    line (Pi‑inverted polarity: **HIGH = Bipolar → RLY LOW; LOW = Monopolar →
    RLY HIGH**); the relay only switches while everything is off.
- **Debug UART console (SCI ch2 → P302/P301)** — a 115200‑8N1 status line
  (~every 250 ms) mirroring the live state (mode, PiPWM/HV/DAC/LH‑RH, temperature,
  mirrors) out to a TRS3232ECDR → RS‑232, readable on a serial terminal without a
  debugger.

The footswitch/Temp_OS/Sounder mirrors, PiEN/PiTreatEn polling and the PWM‑DAC
duty update all ride one **1 kHz GPT11 overflow "tick"**.

## Build / flash

```
pio run                       # -> .pio/build/custom_ra6t1/firmware.{elf,bin}
pio run -t clean && pio run   # REQUIRED after editing any FSP variant/builder
                              # file (the cached archive otherwise ignores it)
```

**Do not use `pio run -t upload`** — its J‑Link reset sequence is unreliable on
this MCU. Flash with the manual J‑Link recipe (full script in `CLAUDE.md`):

```
JLinkExe -device R7FA6T1AD -if SWD -speed 1000 -NoGui 1 -CommanderScript <script>
#   connect / halt / loadbin firmware.bin,0x0 / verifybin firmware.bin,0x0 / r / g
```

SWD wiring: SWDIO→P108, SWCLK→P300, GND, VTref→3V3.

## Tools

- **`tools/temp_watch.sh [s]`** — live LM75BD temperature over J‑Link.
- **`tools/pi_state.sh [s]`** — live Pi‑control state (PiEN, signals, PiPWM→DAC
  duty, PiTreatEn/RLY) over J‑Link.
- **`tools/sync_fsp_support.sh {save|restore|diff}`** — snapshot/restore the
  out‑of‑package board support (see below).

> Only one host can own the SWD probe at a time — stop these watchers before
> flashing or other J‑Link reads.

## Board support (and where it lives)

The stock `renesas-ra` PlatformIO platform only ships Arduino RA boards, so three
pieces were hand‑authored for this MCU:

1. **`boards/custom_ra6t1.json`** (in this repo) — board definition.
2. **FSP variant `CUSTOM_RA6T1`** — the equivalent of Renesas Smart Configurator
   output: `memory_regions.ld` (SRAM @ **0x1FFE0000**), `fsp.ld` (places
   `.rom_registers` at 0x400 for a no‑bootloader image), the `bsp`/clock/pin
   config headers, `pin_data.c`, `common_data.c` (IOPORT + OFS arrays + the
   relocatable vector table), and `vector_data.h`.
3. **Builder patches** — `frameworks/fsp.py` (an `ra6t1` branch building
   `bsp/mcu/ra6t1` + `r_ioport`, `r_gpt`, `r_iic_master`; `_RA_CORE=CM4`) and
   `main.py` (J‑Link upload feeds the `.bin` to `loadbin`).

**Items 2 and 3 live in the installed PlatformIO packages under `~/.platformio`,
not where git can see them.** They are snapshotted into **`vendor/`** and synced
with `tools/sync_fsp_support.sh` — run `save` after editing them (then commit),
and `restore` (+ `pio run -t clean`) on a fresh install or new machine. See
`vendor/README.md`.

### Why OFS lives in `common_data.c`

FSP's `bsp_rom_registers.c` and `vector_data.c` only export weakly/locally
referenced symbols, so when FSP is compiled into a static archive the linker
drops them — the OFS option registers and the interrupt vector table go missing.
For a no‑bootloader image they must be present, so they are defined in
`common_data.c` (always linked via `g_ioport`). Verify in the image:
OFS0 = `0xFFFFFFFF`, OFS1 = `0xFFFFFDFF` (HOCO field = 20 MHz), and the vector
slots hold real ISR addresses (`xxd -s 0x40 firmware.bin`).

## Clock

**120 MHz from the PLL** (HOCO 20 MHz → ×12 ÷2). ICLK/PCLKA/PCLKC/PCLKD =
120 MHz, PCLKB/FCLK = 60 MHz. PCLKD = 120 MHz gives the fine PWM duty resolution
(500 kHz = 240 counts). The PLL was already configured in `bsp_clock_cfg.h`;
selecting it is the one line `BSP_CFG_CLOCK_SOURCE = ..._PLL`, with `f_cpu` =
120000000L kept in sync. Crystal‑free (HOCO is the PLL source). See `CLAUDE.md`
for the recomputed timer/I2C dividers and how to verify the live clock.

## Documentation map

- **`BOARD.md`** — pin map, LA channel assignments, per‑function details.
- **`CLAUDE.md`** — build/flash specifics and every hard‑won gotcha.
- **`KINGST_LA1016_LOGIC_ANALYZER_USAGE.md`** — sigrok capture / PWM‑generator how‑to.
- **`vendor/README.md`** — the out‑of‑package board‑support snapshot + sync.
- **`docs/`** — datasheets and User's Manuals (RA6T1 DS/UM, LM75B).
