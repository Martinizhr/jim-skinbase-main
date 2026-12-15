# Bench tools: J-Link, logic analyser, oscilloscope, live-state scripts

Moved from `CLAUDE.md` (unchanged), plus the oscilloscope section (new, December 2026).

- **LA PWM1 and capture are mutually exclusive on the LA1016.** A `sigrok-cli`
  capture reinitializes the device and stops the PWM1/PWM2 generator, so you
  cannot drive an input with PWM1 *and* capture on the same Kingst at once. To
  verify the footswitch forwarding (P410 driven by PWM1 → P207), read P410/P207
  over J-Link (`PIDR 0x40040086` bit10, `PODR 0x40040040` bit7) while PWM1 runs,
  or use the real footswitch while capturing CH13, or a scope. P207 mirrors P410.
- **Driving/testing P410 with the LA's PWM1:** PWM1 at `output_duty_cycle=100`
  `enabled=on` = constant HIGH = footswitch released (keep it here by default).
  PWM1 `enabled=off` drives P410 **low** (not hi-Z) = pressed. Duty 0% is glitchy
  on this generator — use `enabled=off` for a clean low. The LA can't capture
  while generating PWM (see LA gotcha), so check forwarding via J-Link: P410 =
  `PIDR 0x40040086` bit10, P207 = `PODR 0x40040040` bit7.
- **Rev A work is an exchange with a bench-side assistant over GitHub.** Its
  requirements, replies and measurements are on branch **`origin/bench`** under
  `bench/` (`FIRMWARE_REQUIREMENTS_RevA.md`, `REPLIES.md`). **`git fetch origin` and
  read them before each session.** We write only on `rev-a-transformer` (answers in
  `FIRMWARE_ANSWERS.md`, LA exports under `verification/`), push after each step,
  never commit to `main` or `bench`, never merge. Never flash a board that is
  connected to the RF driver / HV supply; T1+T2 on the LA come first.
- **Probe dropping off USB:** the J-Link re-enumerated mid-session
  (`1366:0101` ↔ `1366:1020`). Re-seat the cable / use a solid USB port. Check
  with `lsusb | grep -i segger`.
- **Verifying GPIO levels over J-Link is unreliable while the CPU runs** (output
  ports' PIDR read back 0; an earlier footswitch note even used the EIDR offset by
  mistake). Correct offsets: **PODR = portbase+0x02, PIDR = portbase+0x04**, port
  stride 0x20 (PORT4 @ 0x40040080). The dependable method is to have the firmware
  copy the level into a RAM variable and read *that* (e.g. `g_temp_os_in/out`,
  `g_lm75_conf_rb`, `g_lm75_tos_rb`, `g_lm75_temp_c10` at their `nm` addresses).
  Good end-to-end I2C check: temporarily set Tos below ambient → OS asserts → both
  P409 and the P112 mirror go LOW; restore Tos=50 °C → both HIGH.
- **Datasheets/UMs live in `docs/`** (checked into the repo): RA6T1 datasheet
  (R01DS0339), RA6T1 User's Manual (R01UH0897), LM75B datasheet. Put every new
  part's datasheet there.

## Verifying behavior

- Build sanity: `arm-none-eabi-objdump -d firmware.elf` — `main` should call
  `R_IOPORT_Open`, `R_IOPORT_PinWrite(..,0x106,..)` (0x106 = P106), and
  `R_BSP_SoftwareDelay`. Delay arg is the ms value (e.g. `movs r0,#100`).
- Hardware: a **KINGST LA1016 logic analyzer** is connected, **LED/P106 on CH1**.
  Full how-to in `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md`. Quick version:
  ```sh
  export PATH="$HOME/sr/bin:$PATH" LD_LIBRARY_PATH="$HOME/sr/lib"
  sigrok-cli --scan                                  # expect "Kingst LA1016"
  sigrok-cli -d kingst-la2016 --config samplerate=50khz --channels CH1 \
    --samples 75000 -O bits | grep '^CH1:' | sed 's/^CH1://' | tr -cd '01'
  ```
  Then run-length the 0/1 stream (1 char = 1 sample; ms = run/samplerate*1000)
  to get period/freq/duty. **Last validated result (100 ms blink):** HIGH
  99.96 ms, LOW 99.93 ms, period 199.89 ms = 5.003 Hz, duty 50.0%, jitter
  0.08 ms — i.e. the LED toggles correctly at the intended rate.
  Min sample rate is 20 kHz; 50 kHz gives ample resolution for a ~5 Hz signal.
- **Live temperature:** `tools/temp_watch.sh [interval_s]` prints a timestamped
  live LM75BD reading (Ctrl-C to stop). It polls the on-chip `g_lm75_temp_c10`
  global over the J-Link — no UART needed — and re-derives the symbol address from
  `firmware.elf` each launch, so it survives rebuilds. Each sample opens its own
  J-Link session (~0.5 s), so stop it before flashing. (The same values are also
  streamed over the **SCI2 UART console** at 115200-8N1 on P302 — see the UART
  gotcha — readable on a serial terminal without J-Link.)
- **Live Pi-control state:** `tools/pi_state.sh [interval_s]` decodes the
  control globals over J-Link — PiEN, footswitch, permit/armed, sequencer state
  (`g_seq_state`, last stop reason, lockout left), SD/HVDC, `g_drive_on`,
  PiPWM duty + frequency (`g_pipwm_permille`/`g_pipwm_period`) → HV target /
  applied / ceiling → PWM-DAC duty (`g_dac_duty`), LH/RH duty, PiTreatEn/`g_rly`. Omit the interval for a one-shot snapshot.
  Re-derives symbol addresses from `firmware.elf` each launch.


## USB oscilloscope (Hantek 6074BC) and the analyser's generator outputs

- **Scope:** `tools/scope.py probe | capture | monitor` (setup once: `tools/scope_setup.sh`;
  driver in `~/.local/share/jim-scope`, udev rule `70-hantek-usb.rules`). 4096 samples on
  all four channels per capture, trigger in the middle, 250 MS/s to 1.25 kS/s. Bench
  wiring Dec 2026: CH1 = LH, CH2 = RH, CH3 = charger, CH4 = HV command after the analogue
  stage; probes x10 (the script's default). `--min-high 0.05` discards captures that
  only contain a contact spike and re-arms.
- **Capture and generate at the same time is possible** with `la_pwm`'s
  `capture=FILE:RATE:SAMPLES` step (one process). The older notes above that call PWM
  and capture mutually exclusive are true for `sigrok-cli` only.
- **Both generator outputs at once:** `~/sr/bin/la_pwm` (source `tools/la_pwm.c`, build
  `tools/la_pwm_build.sh`). `sigrok-cli` resets the other output on every call. Bench
  wiring: PWM1 -> P410 footswitch (off = LOW = pressed), PWM2 -> P104 PiPWM. Press for
  4 s: `la_pwm 2=1000:75 1=1000:100 wait=300 1=off wait=4000 1=1000:100`. Details in
  `KINGST_LA1016_LOGIC_ANALYZER_USAGE.md`.
- **This J-Link powers the board** through its 3.3 V reference pin, whatever `power off`
  says. Unplug it before mains is connected.
- **Never `pkill -f` a pattern that also appears in your own command line**; it kills
  the shell that runs it. Use `pkill -x NAME` or a PID.
