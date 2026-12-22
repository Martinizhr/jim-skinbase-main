import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = 1e7
print(len(d), "samples", len(d)/rate, "s")
def ch(n): return ((d >> n) & 1).astype(np.int8)
def edges(n):
    b = ch(n); i = np.flatnonzero(np.diff(b)) + 1; return i, b[i], b
E = {}
for n in range(16):
    i, v, b = edges(n); E[n] = (i, v)
    s = f"CH{n:<2} starts {b[0]} edges {len(i):>8}"
    if 0 < len(i) <= 24: s += "  " + ' '.join(f"{x/rate:.6f}->{y}" for x, y in zip(i, v))
    elif len(i): s += f"  first {i[0]/rate:.6f} last {i[-1]/rate:.6f}"
    print(s)
ms = lambda x: x/rate*1e3
for name, hi_ch in (("A=CH14", 14), ("B=CH15", 15)):
    i, v = E[hi_ch]
    if not len(i): continue
    r = i[v==1]; f = i[v==0]
    # split into bursts (gap > 1 ms)
    br = np.flatnonzero(np.diff(r) > rate*1e-3)
    starts = np.r_[0, br+1]; ends = np.r_[br, len(r)-1]
    for s, e in zip(starts, ends):
        rr = r[s:e+1]; ff = f[(f > rr[0])][:len(rr)]
        per = np.diff(rr)*100.0; w = (ff - rr[:len(ff)])*100.0
        print(f"{name} burst {rr[0]/rate:.6f}-{ff[-1]/rate:.6f}s  n={len(rr)} first periods ns {per[:8]} widths {w[:8]}")
        for a, b_ in ((0,50),(500,600),(900,1100),(2000,2200),(len(per)-1000,len(per))):
            if b_ <= len(per) and a>=0: print(f"    periods {a}-{b_}: mean {per[a:b_].mean():.1f} ns = {1e6/per[a:b_].mean():.2f} kHz, width {w[a:b_].mean():.1f}")
# ordering between CH14 and CH15 at burst starts
i14, v14 = E[14]; i15, v15 = E[15]
if len(i14) and len(i15):
    r14 = i14[v14==1]; r15 = i15[v15==1]
    g = np.r_[True, np.diff(r14) > rate*1e-3]
    for x in r14[g]:
        y = r15[np.argmin(abs(r15-x))]; near = r15[(r15>x-rate*1e-3)&(r15<x+rate*1e-3)]
        print(f"burst: first CH14 rise {x/rate:.7f}, first CH15 rise {near[0]/rate:.7f} -> CH15-CH14 = {(near[0]-x)*100} ns; last CH14 fall {0}")
    f14 = i14[v14==0]; f15 = i15[v15==0]
    print("last fall CH14", f14[-1]/rate, "CH15", f15[-1]/rate)
    b14 = ch(14); b15 = ch(15); print("both high samples:", int((b14 & b15).sum()))
# sequence relative
def first(n, val, after=0):
    i, v = E[n]; k = i[(v==val)&(i>=after)]; return k[0] if len(k) else None
