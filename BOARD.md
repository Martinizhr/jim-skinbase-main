# BOARD.md — custom R7FA6T1AD3CFM board wiring

Physical pin map for the custom board (RA6T1, **LQFP-64** package, part
R7FA6T1AD3CFM#AA0). This tracks what each MCU pin is connected to and how it is
probed. Update this as more of the board is brought up.

MCU facts: Cortex-M4F, 512 KB flash @ 0x0, 64 KB SRAM @ 0x1FFE0000, core clock
**120 MHz** (PLL ×12 ÷2 from the 20 MHz HOCO; PCLKD 120 MHz, PCLKB/FCLK 60 MHz).
See `CLAUDE.md` for build/flash + clock details.

## Signal connections

| Signal | MCU pin | LQFP-64 pin | Peripheral / function | Logic-analyzer ch | Notes |
|--------|---------|-------------|-----------------------|-------------------|-------|
| Fault light (LED) | P106 | 42 | GPIO output | CH1 | Active-high LED; used as blink/heartbeat |
| **RH** | **P400** | 1 | **GTIOC6A** (GPT ch6) | **CH14** | Phase-shifted PWM, lags LH by 180°; 5 V-tolerant |
| **LH** | **P401** | 2 | **GTIOC6B** (GPT ch6) | **CH15** | Phase-shifted PWM (same duty as RH); 5 V-tolerant |
| **PWM-DAC** | **P500** | 49 | **GTIOC11A** (GPT ch11) | **CH0** | 1 kHz PWM → RC low-pass = DC; duty set from PiPWM (gated by PiEN) |
| **Footswitch** | **P410** | 13 | GPIO input (polled, debounced) | (drive via LA PWM1 for test) | **Low = depressed**; internal pull-up; 5 V-tolerant |
| **Pi_Footswitch** | **P207** | 21 | GPIO output | **CH13** | To Raspberry Pi; mirrors the footswitch state |
| **I2C SCL** | **P205** | 23 | **SCL1_A** (IIC ch1) | — | LM75BD clock; 100 kHz; 5 V-tolerant (middle drive) |
| **I2C SDA** | **P206** | 22 | **SDA1_A** (IIC ch1) | — | LM75BD data; needs bus pull-ups; 5 V-tolerant |
| **Temp_OS** | **P409** | 14 | GPIO input | — | LM75BD OS (overtemp) open-drain; **active-low**; pull-up; 5 V-tolerant |
| **Pi_Temp_OS** | **P112** | 37 | GPIO output | **CH12** | To Raspberry Pi; **inverse** of Temp_OS (P409) — cool=LOW, over-temp=HIGH |
| **PiSounder** | **P101** | 47 | GPIO input | **CH10** | Sounder command from Raspberry Pi; drive via LA **PWM2** for test |
| **Sounder** | **P407** | 16 | GPIO output | — | Drives the buzzer; mirrors PiSounder (P101); idle low; 5 V-tolerant |
| **PiTreatEn** | **P111** | 36 | GPIO input | **CH8** | Mode from Pi (Pi-inverted): **HIGH = Bipolar, LOW = Monopolar**. RLY = its electrical inverse |
| **PiEN** | **P200** | 27 | GPIO input | **CH9** | Master enable from Pi: **high = Enabled, low = Disabled**. NMI pin (NMI off) |
| **PiPWM** | **P104** | 44 | **GTIOC1B** (GPT ch1) | **CH11** | PWM from Pi; duty measured by GPT1 input capture; not 5 V-tolerant |
| **RLY** | **P408** | 15 | GPIO output | — (no probe) | Relay; driven to the **inverse** of PiTreatEn; 5 V-tolerant |
| **Debug TX** | **P302** | 30 | **TXD2** (SCI ch2) | — | Debug console out → TRS3232ECDR → RS-232; 115200-8N1 |
| **Debug RX** | **P301** | 31 | **RXD2** (SCI ch2) | — | Debug console in (wired, unused) |
| SWDIO | P108 | 33 | SWD data (TMS/SWDIO) | — | J-Link debug |
| SWCLK | P300 | 32 | SWD clock (TCK/SWCLK) | — | J-Link debug |
| VTref | VCC | — | 3.3 V | — | J-Link senses target voltage here |

## Logic analyzer — Kingst LA1016

Channel assignments currently in use (see `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md` for capture how-to):

| LA channel | Probes | Signal |
|------------|--------|--------|
| CH0  | P500 | PWM-DAC (GTIOC11A) |
| CH1  | P106 | Fault LED |
| CH8  | P111 | PiTreatEn (input from Pi) |
| CH9  | P200 | PiEN (input from Pi) |
| CH10 | P101 | PiSounder (input from Pi; drive via PWM2 to test) |
| CH11 | P104 | PiPWM (input from Pi; GTIOC1B) |
| CH12 | P112 | Pi_Temp_OS (output to Pi) |
| CH13 | P207 | Pi_Footswitch (output to Pi) |
| CH14 | P400 | RH (GTIOC6A) |
| CH15 | P401 | LH (GTIOC6B) |

The footswitch **input** (P410) has no capture channel; for testing, jumper the
LA's **PWM1** output to P410. Drive it as:
- **Released (idle):** PWM1 `enabled=on`, `output_duty_cycle=100` → constant HIGH.
  Keep PWM1 here by default so the footswitch doesn't read depressed all the time.
  (When PWM1 is `enabled=off` it drives P410 **low**, i.e. reads as pressed.)
- **Pressed:** PWM1 `enabled=off` (or a low duty) → P410 low.

Note: a `sigrok-cli` capture reinitializes the device and **stops PWM1**, so you
cannot drive PWM1 and capture at the same time — verify forwarding with a scope,
with the real footswitch while capturing CH13, or by reading P410/P207 over
J-Link (`PIDR 0x40040086` bit10 = P410, `PODR 0x40040040` bit7 = P207).

> History: the RH/LH pair was initially probed on CH6/CH7 by mistake — the
> correct wiring is **RH=CH14, LH=CH15**.

## Functional blocks brought up

- **Fault LED (P106)** — GPIO blink. Validated 5.00 Hz / 50% on the LA.
- **Phase-shifted PWM (GPT channel 6 → P400/P401)** — two interleaved pulses
  that share one duty, with RH delayed 180° from LH (NOT complementary):
  - 500 kHz (PCLKD 120 MHz, **240-count** full cycle → ~0.42 % duty resolution).
  - LH (GTIOC6B) pulse at phase 0; RH (GTIOC6A) the same-width pulse half a
    period later (120-count offset).
  - GPT **one-shot pulse mode** (saw-wave) — lets each output's leading/trailing
    edge be placed independently (LH = GTCCRE/F, RH = GTCCRC/D).
  - **Duty is set from the HV-PSU calibration curve** (below), not a fixed/swept
    value. **Hard cap 45 %** (`PWM_MAX_DUTY_PM`): at ≥50 % the two pulses overlap;
    staying below means no dead time needed.
- **PWM-to-DC / PWM DAC (GPT channel 11 → P500)** — 1 kHz saw-wave PWM through an
  RC low-pass = the **HV-PSU control voltage** (DAC 100 % duty = 5 V). Its duty is
  set each GPT11 overflow (the 1 kHz "tick" ISR, NVIC IRQ0) from the measured
  PiPWM duty; gated off (P500 low) when PiEN is disabled.
- **HV-PSU control + LH/RH calibration (PiPWM → DAC + LH/RH duty).** PiPWM maps
  linearly to the HV-PSU control voltage (= PWM-DAC level; DAC 100 % = 5 V), and
  the LH/RH duty drops as the HV voltage rises to keep the RF output stable. Both
  the input range and the curve are **per treatment mode** (PiTreatEn → `g_treaten`;
  curves `g_lhrh_curve_bipolar` / `g_lhrh_curve_monopolar` in `src/main.c`). Read
  live with `tools/pi_state.sh` (`mode | PiPWM% → HV V, DAC%, LH/RH%`).

  **Bipolar (PiTreatEn HIGH → RLY LOW): PiPWM 50–85 % → HV 0–2.5 V → DAC 0–50 %.**

  | HV-PSU V | PiPWM duty | PWM-DAC duty | LH/RH duty |
  |---------:|-----------:|------------:|-----------:|
  | 0.0–0.9  | 50–62.6 %  | 0–18 %      | 45 %       |
  | 1.0      | 64.0 %     | 20 %        | 42 %       |
  | 1.1      | 65.4 %     | 22 %        | 40 %       |
  | 1.5      | 71.0 %     | 30 %        | 35 %       |
  | 2.0      | 78.0 %     | 40 %        | 30 %       |
  | 2.5      | 85.0 %     | 50 %        | 30 %       |

  **Monopolar (PiTreatEn LOW → RLY HIGH): PiPWM 50–100 % → HV 0–3.5 V → DAC 0–70 %** (capped
  at 3.5 V, the bench upper stress limit).

  | HV-PSU V | PiPWM duty | PWM-DAC duty | LH/RH duty |
  |---------:|-----------:|------------:|-----------:|
  | 0.0–1.5  | 50–71.4 %  | 0–30 %      | 35 %       |
  | 2.0      | 78.6 %     | 40 %        | 30 %       |
  | 2.5–3.0  | 85.7–92.9 %| 50–60 %     | 30 %       |
  | 3.5      | 100.0 %    | 70 %        | 22 %       |

  **Validated on the LA at 120 MHz** (Pi driving, both modes, ~59 % PiPWM):
  Bipolar → LH/RH **45.0 % @ 500.6 kHz**, DAC 12.7 % @ 1 kHz; Monopolar → LH/RH
  **35.0 % @ 500.7 kHz**, DAC 12.5 % @ 1 kHz. The mode tracks the Pi UI (with the
  inverted P111 polarity) and the LH/RH duty steps per the curve; 500 kHz + exact
  duties confirm the 240-count period and ~0.42 % resolution.
- **Footswitch → Pi forwarding (P410 → P207)** — the footswitch input (P410,
  active-low) is mirrored onto Pi_Footswitch (P207) with **debounce**. P410 is
  polled inside the 1 kHz PWM-DAC ISR; a change is forwarded only after the level
  holds for 20 ms (`FS_DEBOUNCE_TICKS`), rejecting mechanical bounce. Straight-
  mirror polarity (P410 low/pressed → P207 low). No dedicated interrupt — reuses
  the GPT11 1 kHz tick. Verified: P207 tracks P410 (released→pressed→released).
- **LM75BD temperature sensor (I2C ch1, P205/P206) + Temp_OS → Pi (P409 → P112).**
  The LM75BD is on **IIC channel 1** (SCL1_A=P205, SDA1_A=P206) at 7-bit address
  **0x48** (A2:A0 all to GND). FSP `r_iic_master` at 100 kHz (interrupt-driven:
  IIC1 RXI/TXI/TEI/ERI = NVIC slots 1–4). At boot the firmware programs the OS
  output (Conf=0x00: **comparator mode, OS active-low, 1-fault queue**) and the
  trip points **Tos=60 °C / Thyst=55 °C** (5 °C hysteresis; change
  `LM75_TOS_DEGC`/`LM75_THYST_DEGC` in `main.c`). Temperature is read every ~500 ms
  from the main loop. The OS output (open-drain, **active-low** → idle/cool = HIGH)
  is wired to **Temp_OS=P409** and mirrored **INVERTED** (no debounce — it is a
  clean comparator output with built-in hysteresis) onto **Pi_Temp_OS=P112** (LA
  CH12) on the 1 kHz tick, i.e. **P112 = !P409** so the Pi sees **cool=LOW,
  over-temp=HIGH** (the Pi expects active-high over-temp). Verified over J-Link:
  Conf/Tos read back exactly, temperature ≈ 26.5 °C (sane, < 60 °C) → P409 HIGH,
  P112 LOW (no warning). The LM75BD
  needs SDA/SCL bus pull-ups; the OS line needs a pull-up too (the firmware also
  enables the internal pull-up on P409).
- **PiSounder → Sounder forwarding (P101 → P407).** The Raspberry Pi commands the
  buzzer on **PiSounder=P101** (LA CH10); the firmware **straight-mirrors** that
  level onto **Sounder=P407** (drives the buzzer) on the 1 kHz tick — no debounce
  (the command line is clean and latency on an audible enable is undesirable).
  This forwards a **level/enable**, which is correct for the **active
  (self-oscillating) buzzer** on this board. (A 1 kHz poll can't reproduce an
  audio-rate tone, so a *passive* buzzer driven by a Pi waveform would need a
  different scheme — e.g. gate a GPT tone on P407 with the P101 enable.) Test
  without the Pi by jumpering the LA's **PWM2** to P101: `enabled=on,
  output_duty_cycle=100` = DC high = sounder ON; `enabled=off` = low = silent.
  Verified: PWM2 high → `g_sounder`=1, P407 high, **buzzer sounds** (steady tone,
  confirmed by ear); PWM2 off → `g_sounder`=0, P407 low, silent. P101 has no
  internal pull-down, so it must always be driven (Pi or PWM2).
- **Pi master enable + treatment mode (PiEN / PiPWM / PiTreatEn → signals + RLY).**
  Three Pi-driven control lines reshape the front-end:
  - **PiEN (P200) gating.** HIGH = enabled, LOW = disabled. While disabled,
    **LH/RH (P400/P401) and the PWM-DAC (P500) are held LOW**; enabled, they
    generate as usual (LH/RH keep the 10/20/30/40 % test sweep). Done by re-muxing
    those three pins between their GPT function and GPIO-output-LOW on the 1 kHz
    tick — the GPT counters and the 1 kHz heartbeat never stop, so the
    footswitch/Temp_OS/Sounder mirrors and RLY keep running while disabled. The
    three pins **boot LOW** (safe-off) until PiEN is read HIGH.
  - **PiPWM (P104 = GTIOC1B) → PWM-DAC duty.** GPT1 input capture measures the
    incoming PWM duty continuously; PiPWM **50–100 %** maps to PWM-DAC **0–X %**
    (X = `DAC_MAX_DUTY_PCT`, default 100). No PiPWM edge for 50 ms → duty 0 (safe).
    The old 0→100 % self-sweep is gone.
  - **PiTreatEn (P111) → RLY (P408).** RLY is the **inverse** of PiTreatEn
    (LOW/Bipolar → RLY HIGH; HIGH/Monopolar → RLY LOW), straight on the 1 kHz tick.
  - Verify with `tools/pi_state.sh` (decodes `g_pien`, `g_signals_enabled`,
    `g_pipwm_permille`, `g_dac_duty`, `g_treaten`, `g_rly` over J-Link). With the
    Pi off (floating) the logic already reads correctly: PiEN low → disabled,
    PiTreatEn floating-high → RLY low, no PiPWM → DAC 0.
  - **No internal pull-down** on P200/P111 — drive them from the Pi or fit external
    pull-downs so an undriven bus = Disabled / Bipolar. P104 is **not 5 V-tolerant**
    (Pi GPIO is 3.3 V → fine).

- **Debug UART console (SCI ch2 → P302 TXD / P301 RXD → TRS3232ECDR → RS-232).**
  Mirrors the J-Link debug state (the `pi_state.sh` / `temp_watch` values) as a
  periodic **115200-8N1** ASCII status line (~every 250 ms) so it can be read on a
  serial terminal — no debugger needed. TX-only in practice (RX wired, unused).
  Line: `PiEN sig mode | PiPWM% HV mV DAC% LH/RH% RLY | T(°C) FS SND OS`, integer-
  formatted (no float printf). Read it via the RS-232 / USB-serial adapter:
  `stty -F /dev/ttyUSB0 115200 raw -echo && cat /dev/ttyUSB0`. (In a VM the
  USB-serial adapter must be passed through first.) The 60/120 MHz SCI clock is
  handled by `R_SCI_UART_BaudCalculate` at runtime, so the baud is exact.

## RA6T1 pin facts worth remembering

- GPT GTIOC pins use PSEL `00011b` → FSP `IOPORT_PERIPHERAL_GPT1`.
- IIC (I2C) pins use PSEL `00111b` → FSP `IOPORT_PERIPHERAL_IIC`. SCL1_A/SDA1_A
  (P205/P206) require **middle drive** (`IOPORT_CFG_DRIVE_MID`) per the DS.
- 5 V-tolerant pins include P205, P206, **P400, P401**, P407–P415, P708.
- Other functions multiplexed on the pins we use (for future reference):
  - P400: AGTIO1, GTIOC6A, SCK4, SCL0_A, ADTRG1
  - P401: GTETRGA, GTIOC6B, CTX0, CTS4_RTS4, SDA0_A
  - P106: KR06, AGTOB0, GTIOC8B, SCK8, SSLA3_A
  - P500: AGTOA0, GTIU, GTIOC11A, AN016, IVREF0
  - P410: IRQ5, AGTOB1, GTOVLO, GTIOC9B, RXD0/MISO0, SCK3 (5 V-tolerant)
  - P207: plain GPIO (no peripheral multiplexing)
  - P205: CLKOUT, IRQ1, AGTO1, GTIV, GTIOC4A, TXD4/MOSI4, SCL1_A (IIC ch1)
  - P206: IRQ0, GTIU, RXD4/MISO4, SDA1_A (IIC ch1)
  - P409: IRQ6, GTOWUP, GTIOC10A (used as plain GPIO input for Temp_OS)
  - P112: VCOUT, SCK9, RSPCKB (used as plain GPIO output for Pi_Temp_OS)
  - P101: IRQ1/KR01, AGTEE0, GTETRGB, GTIOC5A, TXD0/MOSI0, SDA1_B (plain GPIO in)
  - P407: AGTIO0, CTS4_RTS4, SDA0_B, ADTRG0 (plain GPIO out; 5 V tolerant)
  - P104: IRQ1/KR04, GTETRGB, GTIOC1B, RXD8/MISO8/SCL8, SSLA1_A (used: GTIOC1B capture)
  - P111: IRQ4, GTIOC3A_A, SCK2/SCK9, RSPCKB_B (used as plain GPIO input)
  - P200: NMI only (used as plain GPIO input; NMI stays disabled)
  - P408: IRQ7, GTOWLO, GTIOC10B, RXD3/MISO3/SCL3, SCL0_B (plain GPIO out; 5 V tolerant)
  - P302: IRQ5, GTOUUP, GTIOC4A, TXD2/MOSI2/SCK2, SSLB3_B (used: TXD2 debug TX)
  - P301: IRQ6, AGTIO0, GTOULO, GTIOC4B, RXD2/MISO2/SCK2, SSLB2_B (used: RXD2 debug RX)
- SCI (UART/SPI/simple-I2C) pins use PSEL `00100b` (even ch 0/2/4/6/8 →
  `IOPORT_PERIPHERAL_SCI0_2_4_6_8`) or `00101b` (odd ch →
  `IOPORT_PERIPHERAL_SCI1_3_5_7_9`). SCI2 (P301/P302) is the even group.
- **All GPT channels 0–12 are 32-bit** (`BSP_FEATURE_GPT_32BIT_CHANNEL_MASK`), so
  GPT1 input capture at PCLKD/1 (50 ns) measures any PiPWM frequency without a
  prescaler. GPT capture sources are OR-able bitmasks — OR the `_WHILE_GTIOCA_LOW`
  and `_WHILE_GTIOCA_HIGH` variants to capture GTIOCB edges regardless of the
  unconnected GTIOC1A.
- **Reading pin levels over J-Link:** PODR (output data) = port base + 0x02,
  PIDR (input data) = port base + 0x04 (port stride 0x20; PORT0 @ 0x40040000, so
  PORT4 @ 0x40040080). PIDR reads over a *running* J-Link have been unreliable
  here (output ports read back 0). Prefer reading a firmware RAM mirror variable
  (e.g. `g_temp_os_in`/`g_temp_os_out`, `g_lm75_*`) for ground truth.
