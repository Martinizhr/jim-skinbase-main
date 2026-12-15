#!/usr/bin/env python3
"""Read and control the Hantek 6074BC USB oscilloscope from the command line.

Setup once: tools/scope_setup.sh (driver + USB access rule).

Bench wiring (December 2026):
  CH1 = LH (P401)   CH2 = RH (P400)   CH3 = battery charger   CH4 = HV command (PWM-DAC out)

Commands
  tools/scope.py probe                    is the scope there, what is it
  tools/scope.py capture [options]        one 4-channel capture: table + CSV (+ PNG)
  tools/scope.py monitor [options]        repeat captures, one line of levels each

Every capture is 4096 samples on all four channels, trigger in the middle.
Pick the time base with --rate (samples per second) or --window (seconds):

  --rate 250M  -> 16.4 us window     --rate 250k -> 16.4 ms
  --rate 12.5M -> 328 us             --rate 1.25k -> 3.28 s (slowest)

Voltages are at the probe TIP: give the probe factor with --probe (default 10
for all four, i.e. probes switched to x10). Vertical range per channel is
8 divisions; --zero sets where 0 V sits (in divisions from the bottom).

Examples
  tools/scope.py capture --rate 25M --trigger 1 --level 1.6 --png lh_rh.png
  tools/scope.py capture --window 3 --vdiv 1,1,5,1 --auto
  tools/scope.py monitor --window 0.3 --vdiv 1,1,5,1
"""
import argparse
import csv
import datetime
import os
import sys
import time

VENV = os.path.expanduser("~/.local/share/jim-scope/venv")
VENV_PY = VENV + "/bin/python"
if os.path.realpath(sys.prefix) != os.path.realpath(VENV) and os.path.exists(VENV_PY) \
        and not os.environ.get("JIM_SCOPE_REEXEC"):
    os.environ["JIM_SCOPE_REEXEC"] = "1"
    os.execv(VENV_PY, [VENV_PY] + sys.argv)

try:
    from hantek_linux import ChannelConfig, HantekError, Scope, ScopeConfig
except ImportError:
    sys.exit("oscilloscope driver not installed: run tools/scope_setup.sh first")

NAMES = ("LH", "RH", "CHARGER", "HV_CMD")
RATES = {8: 250e6, 9: 125e6, 10: 50e6, 11: 25e6, 12: 12.5e6, 13: 5e6, 14: 2.5e6, 15: 1.25e6,
         16: 500e3, 17: 250e3, 18: 125e3, 19: 50e3, 20: 25e3, 21: 12.5e3, 22: 5e3, 23: 2.5e3,
         24: 1.25e3}
VDIVS = (0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0)
SAMPLES = 4096


def number(text):
    """'250M', '12.5k', '3m', '20u' -> float"""
    mult = {"G": 1e9, "M": 1e6, "k": 1e3, "K": 1e3, "m": 1e-3, "u": 1e-6, "n": 1e-9}
    text = text.strip()
    if text and text[-1] in mult:
        return float(text[:-1]) * mult[text[-1]]
    return float(text)


def four(text, kind=float):
    parts = [kind(p) for p in text.split(",")]
    if len(parts) == 1:
        parts *= 4
    if len(parts) != 4:
        raise argparse.ArgumentTypeError("give one value or four, comma separated")
    return parts


def pick_index(args):
    if args.rate is not None:
        want = number(args.rate)
        return min(RATES, key=lambda i: abs(RATES[i] - want) / want)
    if args.window is not None:
        want = number(args.window)
        ok = [i for i in RATES if SAMPLES / RATES[i] >= want * 0.999]
        return min(ok) if ok else 24
    return 11                                        # 25 MS/s, 164 us


def build_config(args):
    probe = args.probe
    chans = []
    for i in range(4):
        at_bnc = args.vdiv[i] / probe[i]             # V/div the scope itself must use
        best = min(VDIVS, key=lambda v: abs(v - at_bnc))
        if abs(best - at_bnc) > 1e-9:
            print(f"note: CH{i + 1} {args.vdiv[i]} V/div with a x{probe[i]:g} probe is not a "
                  f"scope range; using {best * probe[i]:g} V/div", file=sys.stderr)
        chans.append(ChannelConfig(volts_per_div=best, coupling=args.coupling[i],
                                   bandwidth_limit=args.bwl,
                                   lever=max(0, min(255, round(args.zero[i] * 255 / 8)))))
    src = args.trigger
    return ScopeConfig(channels=tuple(chans), time_div_index=pick_index(args),
                       trigger_source=src, trigger_level_v=args.level / probe[src - 1],
                       trigger_slope=args.slope, trigger_sweep="auto" if args.auto else "normal")


def analyse(volts, rate, min_span=0.0):
    """Levels and, if the signal switches, frequency / duty / pulse width."""
    lo, hi = min(volts), max(volts)
    r = {"min": lo, "max": hi, "mean": sum(volts) / len(volts), "vpp": hi - lo}
    span = hi - lo
    if span <= min_span:                             # only noise: no edges to count
        return r
    lo_t, hi_t, mid = lo + 0.35 * span, lo + 0.65 * span, lo + 0.5 * span
    state, rises, falls = volts[0] > mid, [], []
    for i in range(1, len(volts)):
        v = volts[i]
        if not state and v >= hi_t:
            state = True
            rises.append(i)
        elif state and v <= lo_t:
            state = False
            falls.append(i)
    r["edges"] = len(rises) + len(falls)
    r["first_rise"], r["first_fall"] = (rises[0] if rises else None), (falls[0] if falls else None)
    if len(rises) >= 3:
        period = (rises[-1] - rises[0]) / (len(rises) - 1)
        r["freq"] = rate / period
        highs = []
        for a in rises:
            nxt = [f for f in falls if f > a]
            if nxt:
                highs.append(nxt[0] - a)
        if highs:
            r["high_s"] = (sum(highs) / len(highs)) / rate
            r["duty"] = 100.0 * (sum(highs) / len(highs)) / period
    return r


def eng(value, unit):
    if value is None:
        return "-"
    for scale, prefix in ((1e6, "M"), (1e3, "k"), (1, ""), (1e-3, "m"), (1e-6, "u"), (1e-9, "n")):
        if abs(value) >= scale:
            return f"{value / scale:.4g} {prefix}{unit}"
    return f"0 {unit}"


def take(scope, args, first):
    cap = scope.capture(build_config(args) if first else None, timeout_s=args.timeout)
    rate = cap.waveform(1).sample_rate_hz
    data = [[v * args.probe[ch] for v in cap.waveform(ch + 1).volts] for ch in range(4)]
    clipped = [min(cap.waveform(ch + 1).codes) <= 0 or max(cap.waveform(ch + 1).codes) >= 255
               for ch in range(4)]
    return rate, data, clipped


def save_csv(path, rate, data):
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t_s"] + [f"CH{i + 1}_{NAMES[i]}_V" for i in range(4)])
        for i in range(SAMPLES):
            w.writerow([f"{(i - SAMPLES // 2) / rate:.9g}"] + [f"{data[ch][i]:.4f}" for ch in range(4)])


def save_png(path, rate, data, title):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    t = [(i - SAMPLES // 2) / rate for i in range(SAMPLES)]
    unit, k = ("s", 1.0)
    span = SAMPLES / rate
    if span < 2e-3:
        unit, k = "us", 1e6
    elif span < 2:
        unit, k = "ms", 1e3
    fig, axes = plt.subplots(4, 1, figsize=(11, 8), sharex=True)
    for ch, ax in enumerate(axes):
        ax.plot([x * k for x in t], data[ch], linewidth=0.8, color=f"C{ch}")
        ax.set_ylabel(f"CH{ch + 1} {NAMES[ch]} [V]")
        ax.grid(True, alpha=0.3)
    axes[-1].set_xlabel(f"time from trigger [{unit}]")
    axes[0].set_title(title)
    fig.tight_layout()
    fig.savefig(path, dpi=110)
    plt.close(fig)


def cmd_probe(_args):
    scope = Scope()
    with scope.transport:
        info = scope.transport.describe()
        ident = scope.identity()
        fpga = scope.initialize()
    print(f"scope found: USB {info['vid']}:{info['pid']} bus {info['bus']} address {info['address']}"
          f" ({info['product']})")
    print("identity:", ", ".join(ident["ascii_fields"]) or ident["raw_hex"])
    print(f"FPGA version: 0x{fpga:04x}")


def cmd_capture(args):
    scope = Scope()
    with scope.transport:
        rate, data, clipped = take(scope, args, True)
        # A contact spike (footswitch, relay) can fire the trigger. With --min-high
        # such captures are thrown away and the scope is re-armed at once (~30 ms).
        skipped = 0
        while args.min_high > 0:
            trig = data[args.trigger - 1]
            if sum(v > args.level for v in trig) / len(trig) >= args.min_high:
                break
            skipped += 1
            print(f"{datetime.datetime.now():%H:%M:%S.%f} discarded a spike capture "
                  f"(max {max(trig):.1f} V), re-arming", file=sys.stderr, flush=True)
            rate, data, clipped = take(scope, args, False)
        if skipped:
            print(f"note: {skipped} capture(s) discarded (trigger fired on a spike)")
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    print(f"sample rate {eng(rate, 'S/s')}, window {eng(SAMPLES / rate, 's')}, "
          f"trigger CH{args.trigger} {args.slope} at {args.level:g} V"
          f" ({'auto' if args.auto else 'normal'})\n")
    print("| CH | Signal | Min V | Max V | Mean V | Frequency | Duty % | High time | Edges | Clipped |")
    print("|---|---|---:|---:|---:|---:|---:|---:|---:|---|")
    for ch in range(4):
        a = analyse(data[ch], rate, 6 * 8 * args.vdiv[ch] / 255)
        duty = f"{a['duty']:.1f}" if "duty" in a else "-"
        print(f"| {ch + 1} | {NAMES[ch]} | {a['min']:.2f} | {a['max']:.2f} | {a['mean']:.2f} | "
              f"{eng(a.get('freq'), 'Hz')} | {duty} | {eng(a.get('high_s'), 's')} | "
              f"{a.get('edges', 0)} | {'YES' if clipped[ch] else 'no'} |")
    csv_path = args.csv or os.path.join(args.outdir, f"scope-{stamp}.csv")
    os.makedirs(os.path.dirname(os.path.abspath(csv_path)), exist_ok=True)
    save_csv(csv_path, rate, data)
    print(f"\nCSV: {csv_path}")
    if not args.no_png:
        png = args.png or csv_path[:-4] + ".png"
        save_png(png, rate, data, f"{stamp}  {eng(rate, 'S/s')}")
        print(f"PNG: {png}")


def cmd_monitor(args):
    args.auto = True
    scope = Scope()
    print("time      | " + " | ".join(f"CH{i + 1} {NAMES[i]} min/mean/max V" for i in range(4)))
    with scope.transport:
        first, n = True, 0
        try:
            while args.count == 0 or n < args.count:
                rate, data, _ = take(scope, args, first)
                first = False
                n += 1
                cells = []
                for ch in range(4):
                    a = analyse(data[ch], rate, 6 * 8 * args.vdiv[ch] / 255)
                    cells.append(f"{a['min']:7.2f} {a['mean']:7.2f} {a['max']:7.2f}")
                print(datetime.datetime.now().strftime("%H:%M:%S.%f")[:-4] + " | " + " | ".join(cells),
                      flush=True)
                if args.interval:
                    time.sleep(args.interval)
        except KeyboardInterrupt:
            pass


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("probe").set_defaults(fn=cmd_probe)
    for name, fn in (("capture", cmd_capture), ("monitor", cmd_monitor)):
        s = sub.add_parser(name)
        s.set_defaults(fn=fn)
        s.add_argument("--rate", help="sample rate, e.g. 250M, 25M, 250k")
        s.add_argument("--window", help="capture length in seconds, e.g. 300u, 20m, 3")
        s.add_argument("--vdiv", type=four, default=[1.0] * 4,
                       help="volts per division at the probe tip, one value or four (default 1)")
        s.add_argument("--probe", type=four, default=[10.0] * 4, help="probe factor (default 10)")
        s.add_argument("--zero", type=four, default=[1.0] * 4,
                       help="where 0 V sits, divisions from the bottom of 8 (default 1)")
        s.add_argument("--coupling", type=lambda t: four(t, str), default=["dc"] * 4)
        s.add_argument("--bwl", action="store_true", help="bandwidth limit on")
        s.add_argument("--trigger", type=int, default=1, help="trigger channel 1..4")
        s.add_argument("--level", type=float, default=1.6, help="trigger level in volts at the tip")
        s.add_argument("--slope", default="rising", choices=("rising", "falling"))
        s.add_argument("--auto", action="store_true", help="capture even without a trigger")
        s.add_argument("--timeout", type=float, default=10.0, help="seconds to wait for a trigger")
        if name == "capture":
            s.add_argument("--min-high", type=float, default=0.0,
                           help="discard captures where the trigger channel is above the level "
                                "for less than this fraction of the window, and re-arm")
            s.add_argument("--csv")
            s.add_argument("--png")
            s.add_argument("--no-png", action="store_true")
            s.add_argument("--outdir", default="/tmp/jim-scope")
        else:
            s.add_argument("--interval", type=float, default=0.0, help="pause between captures, s")
            s.add_argument("--count", type=int, default=0, help="stop after N captures (0 = forever)")
    args = p.parse_args()
    try:
        args.fn(args)
    except Exception as exc:                         # HantekError or a raw USB error
        if not (isinstance(exc, HantekError) or type(exc).__name__ == "USBError"):
            raise
        text = str(exc)
        if "Access denied" in text or "insufficient permissions" in text:
            sys.exit("no permission for the scope's USB device: install the access rule "
                     "(tools/scope_setup.sh prints the command), then re-plug the scope")
        sys.exit(f"scope error: {text}")


if __name__ == "__main__":
    main()
