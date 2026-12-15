# Footswitch and mirrors, I2C / LM75, UART console

Moved unchanged from `CLAUDE.md`.

- **Footswitch debounce = polling on the 1 kHz tick (not an edge IRQ).** P410 is
  a plain input (pull-up); it's sampled in the GPT11 1 kHz overflow ISR and only
  forwarded to P207 after holding a new level for `FS_DEBOUNCE_TICKS` (20) ms,
  which rejects ms-scale mechanical bounce. An edge interrupt was tried first
  (P410 = IRQ5, `r_icu`, `IOPORT_CFG_IRQ_ENABLE` → PFS.ISEL, both-edge) but
  dropped because the ICU digital filter maxes at ~19 µs — far too short to
  debounce a switch — and polling reuses an existing tick with no extra IRQ. (If
  you ever want the edge IRQ back: r_icu + a vector slot, see git history.)
- **GPIO mirrors all ride the 1 kHz GPT11 tick.** Footswitch (P410→P207, with
  20 ms press / 3 ms release debounce), Temp_OS (P409→P112, straight/active-low), and PiSounder (P101→P407,
  straight) are each polled-and-copied inside `pwm_dac_overflow_cb`. This is a
  **level mirror** — fine for on/off enables and for the **active** buzzer on
  P407, but a 1 kHz poll cannot carry an audio-rate **tone**, so a passive buzzer
  driven by a Pi waveform would need a different scheme (gate a GPT tone on P407
  with the P101 enable). Test PiSounder with the LA's **PWM2** like PWM1 for the
  footswitch: `enabled=on, output_duty_cycle=100` = DC high = buzzer ON;
  `enabled=off` = low = silent. Confirm via the `g_sounder` RAM global (1/0) and
  by ear. (P101 has no internal pull-down — keep it driven.)
- **I2C / `r_iic_master` on this board (LM75BD, IIC ch1, P205/P206).** P205=SCL1_A,
  P206=SDA1_A → **IIC channel 1**, the `_A` pin variant (datasheet pin table:
  use the *second* of the two pin-number columns for the LQFP-64 package). Pins
  need `IOPORT_CFG_DRIVE_MID | IOPORT_CFG_PERIPHERAL_PIN | IOPORT_PERIPHERAL_IIC`
  (PSEL `00111b`). The driver is interrupt-driven and needs **four NVIC slots**
  (RXI/TXI/TEI/ERI) — added as g_vector_table slots 1–4 in `common_data.c` with
  `EVENT_IIC1_{RXI,TXI,TEI,ERI}` and the `VECTOR_NUMBER_IIC1_*` macros + ISR
  prototypes (`iic_master_*_isr`) in `vector_data.h` (same archive-pull rules as
  every other interrupt here). **Clock divider must be hand-computed** (RASC does
  it normally): RIIC formula #1 (SCLE=0) is `rate ≈ IICφ/((BRH+1)+(BRH... BRL+1))`,
  IICφ = PCLKB/2^CKS, **PCLKB = ICLK/2 = 10 MHz** here. For 100 kHz:
  `cks_value=1` (→5 MHz), `brh_value=23`, `brl_value=25` (BRL>BRH = spec-OK).
  Driver calls are non-blocking → spin on a `done` flag set in the callback;
  read a register = `Write(ptr,1,restart=true)` then `Read(buf,n,false)`.
- **LM75BD register quick-ref (addr 0x48, A2:A0=GND).** Pointer bytes: Temp=0x00
  (read 2B, 11-bit, 0.125 °C/LSB, `(int16)raw>>5`), Conf=0x01 (1B; B0 shutdown,
  B1 comp/int, B2 OS_POL active-high, B3:4 fault-queue; **0x00** = comparator +
  active-low + 1-fault), Thyst=0x02 / Tos=0x03 (2B, 9-bit two's-comp, 0.5 °C/LSB,
  **left-justified `value<<7`**, e.g. 50 °C → `(50*2)<<7 = 0x3200`). Chip defaults
  are Tos=80/Thyst=75 °C; the firmware programs the **production Tos=50/Thyst=45 °C**
  (`LM75_TOS_DEGC`/`LM75_THYST_DEGC`). OS is open-drain → needs a pull-up.
- **SCI2 UART debug console (`r_sci_uart`, P302=TXD2 / P301=RXD2).** Even SCI
  channels (0/2/4/6/8) use PSEL `00100b` = `IOPORT_PERIPHERAL_SCI0_2_4_6_8`. Four
  NVIC slots (RXI/TXI/TEI/ERI) = g_vector_table slots 7–10 with the
  `EVENT_SCI2_*` events + `VECTOR_NUMBER_SCI2_*` macros + `sci_uart_*_isr`
  prototypes (same archive-pull rules as I2C/GPT). **Baud is set at runtime** with
  `R_SCI_UART_BaudCalculate(115200, true, 5000, &baud)` — it reads the live SCI
  clock (`R_FSP_SystemClockHzGet`), so it's correct at 120 MHz with no hand-calc;
  point the extended cfg's `p_baud_setting` at that RAM struct. `R_SCI_UART_Write`
  is interrupt-driven → spin on a `done` flag set in the callback
  (`UART_EVENT_TX_COMPLETE`), with a guard so a misconfig can't hang the loop.
  Status line is **integer-formatted** (no `%f`) to avoid pulling float printf.
  **Validate** by reading `/dev/ttyUSB*` (`stty -F /dev/ttyUSB0 115200 raw -echo;
  cat`) — note a VM must pass the USB-serial adapter through first — or capture
  P302 on the LA and use sigrok's UART decoder. The LED still blinking (~50 Hz)
  proves the main loop isn't stuck in the TX wait.
