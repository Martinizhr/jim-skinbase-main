"""la_sweep_starts.py FILE.raw RATE_HZ [T0]: every drive start in an la_pwm capture; period against time (CH14)."""
import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = float(sys.argv[2]); t0 = sys.argv[3] if len(sys.argv) > 3 else ''
ns = 1e9/rate
b = ((d >> 14) & 1).astype(np.int8); r = np.flatnonzero((b[1:] == 1) & (b[:-1] == 0)) + 1
if len(r) < 10: print(f"{t0} {sys.argv[1].split('/')[-1]}: no drive"); sys.exit()
st = np.r_[0, np.flatnonzero(np.diff(r) > rate*1e-3) + 1]
for k, s in enumerate(st):
    e = st[k+1] if k+1 < len(st) else len(r)
    rr = r[s:e]
    if rr[0] < 10 or len(rr) < 3000: print(f"{t0} +{rr[0]/rate:7.3f}s: drive already running at file start or too short ({len(rr)} periods)"); continue
    per = np.diff(rr)*ns; t = (rr[:-1]-rr[0])/rate*1e3
    def at(ms): 
        m = (t >= ms-0.05) & (t < ms+0.05); return per[m].mean()
    sm = np.convolve(per, np.ones(20)/20, 'valid'); reach = np.flatnonzero(sm >= 1995)
    both = int((b & ((d >> 15) & 1)).sum())
    print(f"{t0} +{rr[0]/rate:7.3f}s START: first periods {per[:4].astype(int)} ns, mean of first 10 = {per[:10].mean():.0f} ns ({1e6/per[:10].mean():.0f} kHz); "
          f"at 0.5/1.0/1.5/2.0/2.5 ms: {at(0.5):.0f}/{at(1.0):.0f}/{at(1.5):.0f}/{at(2.0):.0f}/{at(2.5):.0f} ns; reaches 2000 ns at {t[reach[0]+10]:.2f} ms; "
          f"never shorter later: {bool(per[len(per)//2:].min() >= 2000-ns-1)}; both high samples in file: {both}")
