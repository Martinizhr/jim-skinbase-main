# What the firmware does (status)

Moved unchanged from `CLAUDE.md`. `BOARD.md` is the authoritative pin and behaviour description; this is the running summary.

## What this is

PlatformIO + Renesas FSP firmware for a **custom board built around the
R7FA6T1AD3CFM#AA0** (RA6T1 group, Cortex-M4F). Current app: blink the **fault
light on P106** (`src/main.c`). It boots directly from the application — there
is **no bootloader**.

**Status:** builds clean, flashes over J-Link. Brought up and LA-validated so far:
P106 fault-LED blink (5.00 Hz/50%), and a **500 kHz PWM pair on GPT ch6 →
P400 (RH) / P401 (LH)**. Current mode: **two same-duty pulses 180° out of phase**
(RH lags LH by half a period), hard cap 45%, no dead time; the timer runs only
during treatment. Earlier it was complementary-with-dead-time — see the GPT gotcha for both
recipes. Also a **PWM-to-DC (PWM DAC) on P500 = GPT ch11 → CH0**: 1 kHz PWM whose
duty is the slew-limited HV command, set each GPT11 overflow (see Pi master-control
below). And
**Footswitch forwarding: P410 (low=pressed) → P207 (Pi_Footswitch, CH13)**,
polled + debounced (press 20 ms, release 3 ms) inside that same 1 kHz GPT11 ISR
(straight mirror). And
**Pi master-control + safety interlock + Rev A start/stop sequence (branch
`rev-a-transformer`, Dec 2026 — NOT yet flashed or LA-verified; see
`FIRMWARE_ANSWERS.md`):** treatment runs only with the **permit** = PiEN (P200)
HIGH AND footswitch (P410) pressed AND PiPWM present AND no fault AND "armed"
(a press that begins after the last stop/reset/fault and after the restart pause). Start: **SD (P102, LOW=run) → 100 ms → LH/RH on,
HV command 0 → 20 ms → HVDC (P014, HIGH=on) → HV command ramps to the Pi's target
(slew 500 ms full scale)**. Stop: **LH/RH, HV command and HVDC off in one 1 ms
tick**, SD shutdown 100 ms later, then a **3 s restart pause** (after every stop
where the drive ran, and after every reset; a minimum pause, NOT a discharge
guarantee — the bus decays with ~54 s; a press during it is discarded). All of that logic is hardware-free in **`src/treat_seq.c`** (constants in
`treat_seq.h`), tested on the PC with **`tools/host_test.sh`** (run it after any change to `treat_seq.c` or `drive_wave.c`); `main.c` only reads
pins and applies outputs. **PiPWM (P104=GTIOC1B, CH11) duty is measured by GPT1
input capture** and mapped **per mode** (PiTreatEn): **Bipolar PiPWM 50–85 % → HV
0–2.5 V**, LH/RH per the bench curve 45 %→30 % (unchanged); **Monopolar PiPWM
50–100 % → 0 … ceiling, LH/RH fixed 40 %** (`MONO_LHRH_DUTY_PM`). **Monopolar
ceiling: a normal build has the 700 mV BRING-UP ceiling; the decided 5000 mV is
built only with `-DHV_MONO_FULL_CEILING=1`** (platformio.ini) — never add that flag
casually (40 % duty is bench-measured only up to 150 V bus). DAC full scale 100 % = 5 V (assumed, unmeasured). **Clock is
now 120 MHz (PLL)** so 500 kHz PWM = 240 counts = ~0.42 % duty steps. And
**PiTreatEn (P111, CH8) → mode + RLY (P408)** — **Pi-inverted polarity: P111
HIGH=Bipolar, LOW=Monopolar** (the Pi drives the line opposite to its UI label);
RLY = electrical inverse of P111 (Bipolar→RLY low, Monopolar→RLY high), **but the
relay only moves while everything is off** (a mode change mid-treatment = stop,
switch, pause, wait for a fresh press). And a
**UART debug console on SCI ch2** (TXD2=P302, RXD2=P301 → TRS3232ECDR → RS-232,
115200-8N1, `r_sci_uart`): a periodic status line (~250 ms) mirroring the J-Link
debug globals, so the state is readable on a serial terminal without a debugger.
Also
an **LM75BD temperature sensor over I2C** (IIC ch1: SCL1_A=P205, SDA1_A=P206,
addr 0x48, 100 kHz, `r_iic_master`): the firmware programs its OS output
(comparator/active-low) + trip points (Tos=50 °C/Thyst=45 °C) and reads temp every
~500 ms (bounded `lm75_wait`); the OS line **Temp_OS=P409 is inverted-mirrored →
P112 (Pi_Temp_OS, CH12)** (P112=!P409, active-high: cool=LOW, over-temp=HIGH — the
real Pi expects active-high, verified on hardware)
on the 1 kHz tick. And **PiSounder forwarding: P101 (sounder cmd from the Pi,
CH10) → P407 (Sounder, buzzer)**, a straight level mirror on that same 1 kHz tick
(active buzzer; LA-verified by ear via PWM2).
Companion docs:
`BOARD.md` (pin map / wiring — keep current),
`README.md` (user-facing summary), `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md` (logic-analyzer how-to),
`docs/` (all datasheets + User's Manuals: RA6T1 DS/UM, LM75B).

Device facts (confirmed from the RA6T1 datasheet Table 1.12 + User's Manual
R01UH0897 Table 14.2):
- Code flash 512 KB @ `0x00000000`
- **SRAM 64 KB @ `0x1FFE0000`** (NOT 0x20000000 — this is the RA6M1-era layout)
- Data flash 8 KB @ `0x40100000`
- Cortex-M4F, 112 vector-table entries (16 core + 96 IRQ)
- HOCO options 16/18/20 MHz; `BSP_CFG_MCU_PART_SERIES = 6`; package FM = LQFP-64
