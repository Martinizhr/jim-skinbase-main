"""Free-running (auto) captures; log levels, save captures that show activity on CH1/CH2.
usage: autowatch.py OUTDIR SECONDS TIME_DIV_INDEX"""
import csv
import datetime
import os
import sys
import time

from hantek_linux import ChannelConfig, Scope, ScopeConfig

out, seconds, idx = sys.argv[1], float(sys.argv[2]), int(sys.argv[3])
ch = ChannelConfig(volts_per_div=0.1, lever=32)          # x10 probe: 1 V/div at the tip
cfg = ScopeConfig(channels=(ch,) * 4, time_div_index=idx, trigger_source=1,
                  trigger_level_v=0.16, trigger_sweep="auto")
sc = Scope()
saved = 0
n = 0
with sc.transport:
    sc.configure(cfg)
    t_end = time.time() + seconds
    print("running", datetime.datetime.now().strftime('%H:%M:%S'), flush=True)
    while time.time() < t_end:
        cap = sc.capture(timeout_s=5)
        n += 1
        v = [[x * 10 for x in cap.waveform(c).volts] for c in (1, 2, 3, 4)]
        act = (max(v[3]) > 0.15) or (min(v[2]) < 3.0)
        if act or n % 20 == 0:
            now = datetime.datetime.now().strftime('%H:%M:%S.%f')[:-3]
            print(now, n, ' '.join(f"CH{i + 1} {min(x):5.2f}/{sum(x) / len(x):5.2f}/{max(x):5.2f}"
                                   for i, x in enumerate(v)), flush=True)
        if act and saved < 400:
            rate = cap.waveform(1).sample_rate_hz
            name = f"auto_{saved:02d}_{datetime.datetime.now().strftime('%H%M%S_%f')[:-3]}.csv"
            with open(os.path.join(out, name), 'w', newline='') as f:
                w = csv.writer(f)
                w.writerow(['t_s', 'LH', 'RH', 'CHARGER', 'HV_CMD'])
                for i in range(4096):
                    w.writerow([f"{i / rate:.9g}"] + [f"{v[c][i]:.3f}" for c in range(4)])
            saved += 1
print("captures", n, "saved", saved)
