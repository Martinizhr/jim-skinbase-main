import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = 1e7
def ch(n): return ((d >> n) & 1).astype(np.int8)
# UART decode CH5 (try normal and inverted)
b = ch(5); bit = rate/115200.0
def decode(b):
    out = []; t0s = []
    fall = np.flatnonzero((b[1:] == 0) & (b[:-1] == 1)) + 1
    pos = 0
    for f in fall:
        if f < pos: continue
        if b[int(f + bit*0.5)] != 0: continue
        byte = 0
        if f + bit*10 >= len(b): break
        for k in range(8): byte |= int(b[int(f + bit*(1.5+k))]) << k
        if b[int(f + bit*9.5)] != 1: pos = f + 1; continue
        out.append(byte); t0s.append(f); pos = int(f + bit*9.5)
    return out, t0s
out, ts = decode(b)
txt = bytes(out).decode('latin1')
lines = txt.split('\n')
print("bytes", len(out), "lines", len(lines))
# print with time of each line start
acc = 0
for ln in lines:
    t = ts[acc]/rate if acc < len(ts) else -1
    if t < 0.6 or t > 12.2: print(f"[{t:8.4f}] {ln.strip()}")
    acc += len(ln) + 1
# P500 ramp
dac = ch(0); i = np.flatnonzero(np.diff(dac)) + 1; v = dac[i]
r = i[v==1]; f = i[v==0]; n = min(len(r), len(f))
w = (f[:n]-r[:n])/rate*1e6; per = np.diff(r)/rate*1e6
print("P500 first rise", r[0]/rate, "period us mean", per.mean(), "min", per.min(), "max", per.max())
print("P500 widths us first 30:", np.round(w[:30],1))
print("P500 widths every 20th:", np.round(w[::20][:30],1), " final", np.round(w[-5:],1), "step/ms", np.round(np.diff(w[:60]).mean(),2))
k = np.flatnonzero(np.abs(w - w[-50:].mean()) < 0.3)[0]; print("reaches final at pulse", k, "=", (r[k]-r[0])/rate*1e3, "ms after first; final duty %", w[-50:].mean()/per.mean()*100)
# PiPWM
p = ch(11); i = np.flatnonzero(np.diff(p)) + 1; v = p[i]; r = i[v==1]; f = i[v==0]; n = min(len(r),len(f))
per = np.diff(r)/rate*1e6; w = (f[:n]-r[:n])/rate*1e6
print("PiPWM period us mean %.2f min %.1f max %.1f sd %.2f; high us mean %.2f min %.1f max %.1f; duty %.2f%%" % (per.mean(), per.min(), per.max(), per.std(), w.mean(), w.min(), w.max(), w.mean()/per.mean()*100))
# LED
l = ch(1); i = np.flatnonzero(np.diff(l)) + 1; g = np.diff(i)/rate*1e3
print("LED toggle intervals ms: mean %.2f min %.2f max %.2f" % (g.mean(), g.min(), g.max()), np.round(g[:20],2))
# CH4 bounce detail
c = ch(4); i = np.flatnonzero(np.diff(c)) + 1; print("CH4 edges", [(float(x/rate), int(c[x])) for x in i])
