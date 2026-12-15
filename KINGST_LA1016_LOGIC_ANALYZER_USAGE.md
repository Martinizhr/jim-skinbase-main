# Kingst LA1016 Logic Analyzer — Usage (sigrok)

How to capture logic signals from, and drive the PWM outputs of, the Kingst
LA1016 logic analyzer using a locally built sigrok, as set up on this machine.

## Background

sigrok was cross/native-built from `~/Downloads/sigrok-util/cross-compile/linux`
and installed into `~/sr`. The Kingst LA2016/LA1016 needs proprietary FX2 MCU
firmware and FPGA bitstreams that sigrok cannot ship; these were extracted from
the **KingstVIS** vendor software and installed locally. This document assumes
that one-time setup is already done (see [One-time setup](#one-time-setup) to
reproduce it).

- Tools: `~/sr/bin/{sigrok-cli,pulseview}` (`sigrok-cli 0.8.0-git`, libsigrok 0.6.0-git)
- Firmware: `~/.local/share/sigrok-firmware/kingst-*`
- udev rule: `/etc/udev/rules.d/61-kingst-la.rules` (grants `plugdev` access to `77a1:01a2`)
- Driver: `kingst-la2016` (handles both LA2016 and LA1016)
- Channels: the device exposes `CH0`–`CH15` (plus `PWM1`, `PWM2`). "Channel 1" = `CH1`.
  The **current CH→board‑signal map** lives in `BOARD.md` ("Logic analyzer" table)
  — e.g. CH0=P500 PWM‑DAC, CH1=P106 LED, CH8=P111 PiTreatEn, CH9=P200 PiEN,
  CH11=P104 PiPWM, CH14/CH15=P400/P401 RH/LH.
- **Tip:** the LA can capture all 16 channels while the Pi (or any external source)
  drives the inputs; it can only *generate* PWM1/PWM2 when not capturing.

## Environment

`~/sr` is not on the system library path, so the tools need their lib dir.
This is already added to `~/.bashrc`:

```sh
export PATH="$HOME/sr/bin:$PATH"
export LD_LIBRARY_PATH="$HOME/sr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
```

A new shell picks these up automatically. For a one-off in the current shell:

```sh
export PATH="$HOME/sr/bin:$PATH" LD_LIBRARY_PATH="$HOME/sr/lib"
```

## Verify the device is detected

```sh
sigrok-cli --scan
```

Expected (device connected, firmware + udev in place):

```
kingst-la2016:conn=2.15 - Kingst LA1016 with 18 channels: CH0 CH1 ... CH15 PWM1 PWM2
```

If you instead see `LIBUSB_ERROR_ACCESS` / `MCU firmware upload failed`, see
[Troubleshooting](#troubleshooting).

## Capture channel 1 (CH1)

Capture 1,000,000 samples at 1 MHz on CH1 and save to a sigrok session file:

```sh
sigrok-cli -d kingst-la2016 --config samplerate=1mhz --channels CH1 --samples 1M -o la1016-ch1.sr
```

- `-d kingst-la2016`   select the driver/device
- `--config samplerate=1mhz`   sampling rate (e.g. `1mhz`, `10mhz`, `100mhz`)
- `--channels CH1`   capture only channel 1 (comma-separate for more, e.g. `CH0,CH1,CH2`)
- `--samples 1M`   number of samples (or use `--time 500ms` for a duration)
- `-o FILE.sr`   output file (omit to print to the terminal)

### Quick look at the live waveform (no file)

```sh
sigrok-cli -d kingst-la2016 --config samplerate=1mhz --channels CH1 --samples 64 -O bits
```

### Confirm the line is actually toggling

Counts highs vs. lows over a window — a healthy signal shows both:

```sh
sigrok-cli -d kingst-la2016 --config samplerate=1mhz --channels CH1 --samples 200k -O bits \
  | tr -cd '01' \
  | awk '{n=length($0); ones=gsub(/1/,"1"); print "samples="n", high="ones", low="n-ones}'
```

### Trigger on a rising edge of CH1 (optional)

```sh
sigrok-cli -d kingst-la2016 --config samplerate=1mhz --channels CH1 --samples 1M \
  --triggers CH1=r -o la1016-ch1.sr
```

(`r` = rising, `f` = falling, `0`/`1` = level.)

## View the capture in PulseView

```sh
pulseview la1016-ch1.sr
```

## Drive the PWM outputs

Besides capturing, the `kingst-la2016` driver also acts as a **signal
generator**: the device has two PWM output pins, exposed as the `PWM1` and
`PWM2` channel groups. Each group supports three options:

- `enabled` — `on` / `off`
- `output_frequency` — in Hz (e.g. `2000` for 2 kHz)
- `output_duty_cycle` — in percent (e.g. `25` for 25%)

Set them with `--set` (applies the options to the device and exits):

```sh
sigrok-cli -d kingst-la2016 --channel-group PWM1 \
  --config output_frequency=2000:output_duty_cycle=25:enabled=on --set
```

Use `--channel-group PWM2` for the second output. To stop an output:

```sh
sigrok-cli -d kingst-la2016 --channel-group PWM1 --config enabled=off --set
```

Notes / gotchas:

- **Read-back is not reliable.** `sigrok-cli --channel-group PWM1 --show`
  reports the driver's *defaults* (1000 Hz / 50% / the listed `enabled`
  states), not the live hardware registers. A successful `--set` (exit code 0)
  is the indication it was applied; verify the actual waveform with a scope or
  a loopback capture (jumper `PWM1` → e.g. `CH0` and capture that channel).
- **One channel group per command.** `sigrok-cli` applies `--channel-group` to
  *all* `--config` options in the invocation, so you cannot set PWM options and
  a global option like `samplerate` in the same command (you'll get
  `Failed to set device option 'samplerate': not applicable.`). Configure PWM in
  its own `--set` command, separate from any capture command.

This was verified on hardware: `PWM1` set to 2 kHz / 25% produced the expected
signal on a scope.

## One-time setup

Already completed on this machine; documented here for reproduction (e.g. on a
fresh box or after an OS reinstall).

### 1. Build & install sigrok

```sh
cd ~/Downloads/sigrok-util/cross-compile/linux
./sigrok-cross-linux        # installs into ~/sr
```

> Note: the script runs each project's `make check`. libsigrok/libsigrokdecode
> use libcheck, whose default *fork* test mode can hang the first
> `sr_init()`/`sr_exit()` child on some systems and trip a "Test timeout
> expired" error, which (under `set -e`) aborts the whole build. The script sets
> `export CK_FORK=no` to run the unit tests without forking. Building the FX2
> firmware also requires `sdcc` (`sudo apt-get install -y sdcc`).

### 2. Extract & install the Kingst firmware

Download the Linux KingstVIS vendor software (e.g. `KingstVIS_v3.6.5.tar.gz`),
then:

```sh
tar -xzf KingstVIS_v3.6.5.tar.gz KingstVIS/KingstVIS
~/Downloads/sigrok-util/firmware/kingst-la/sigrok-fwextract-kingst-la2016 KingstVIS/KingstVIS
mkdir -p ~/.local/share/sigrok-firmware
mv kingst-la*.fw kingst-*-fpga.bitstream ~/.local/share/sigrok-firmware/
```

This produces the FX2 firmware (`kingst-la-01a2.fw` for this device) and the
FPGA bitstreams (`kingst-la1016*-fpga.bitstream`, etc.).

### 3. Install the udev rule (USB permissions)

`/etc/udev/rules.d/61-kingst-la.rules`:

```
# Kingst LA2016/LA1016 USB logic analyzer (libsigrok kingst-la2016 driver).
# Grant access to members of the "plugdev" group.
ATTRS{idVendor}=="77a1", ATTRS{idProduct}=="01a2", MODE="0664", GROUP="plugdev", ENV{ID_SIGROK}="1"
```

Then reload and **replug the device**:

```sh
sudo udevadm control --reload-rules && sudo udevadm trigger
# physically unplug and reconnect the LA1016
```

The user must be in the `plugdev` group (`id` to check).

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `command not found: sigrok-cli` | `~/sr/bin` not on PATH — open a new shell or export it (see [Environment](#environment)). |
| `error while loading shared libraries: libsigrok.so.4` | `LD_LIBRARY_PATH` not set to `~/sr/lib`. |
| `LIBUSB_ERROR_ACCESS` | udev rule missing/not applied — install it and **replug** the device. Check the node: `ls -l /dev/bus/usb/<bus>/<dev>` should be `root plugdev` `0664`. |
| `MCU firmware upload failed` | Firmware blobs missing — ensure `~/.local/share/sigrok-firmware/kingst-la-01a2.fw` and the matching bitstreams exist (re-run the extraction). |
| Only `demo` device shows in `--scan` | Device not detected: check `lsusb` for `77a1:01a2`, the USB cable, and the two issues above. |
| All-zero / static capture | The probed line may simply be idle. Capture a longer window and count highs/lows (see above), and verify the probe + ground clip are connected. |

## Both generator outputs at once: `la_pwm`

`sigrok-cli` resets the other output every time it sets one, so it cannot hold a
Pi PWM on `PWM2` while moving the footswitch on `PWM1`. `tools/la_pwm.c` (build
once with `tools/la_pwm_build.sh`, result `~/sr/bin/la_pwm`) sets both in one
process and can run a timed sequence:

```sh
la_pwm 2=1000:75 1=1000:100                      # Pi PWM 1 kHz 75 %, footswitch released
la_pwm 2=1000:75 1=1000:100 wait=300 1=off wait=4000 1=1000:100   # press for 4 s
```

`N=FREQ:DUTY` enables output N, `N=off` disables it (the pin then sits LOW =
footswitch pressed), `wait=MS` pauses. Give the full state of both outputs at the
start of every call: opening the device resets them. Changing the Pi PWM duty
without an interruption is only possible inside one call. A duty of 100 is a
constant high, which the firmware reads as "no Pi PWM".

`la_pwm` can also **capture while generating**, which `sigrok-cli` cannot: add a
step `capture=FILE:RATE_HZ:SAMPLES`. It records CH0 to CH15 in the background while
the following steps run, and the program waits for it at the end. The file holds
one little-endian 16-bit word per sample (bit n = CHn).

```sh
# one start and stop at 2 MHz: release, start recording, press 400 ms, release
la_pwm 2=1000:75 1=1000:100 wait=300 capture=seq.raw:2000000:1600000 wait=100 1=off wait=400 1=1000:100 wait=400
```
Verified up to 100 MHz with 8 million samples.
