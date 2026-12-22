import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = 1e5
def ch(n): return ((d >> n) & 1).astype(np.int8)
def edges(b): 
    i = np.flatnonzero(np.diff(b)) + 1; return i, b[i]
# PiEN windows
en = ch(9); i, v = edges(en); rises = i[v==1]; falls = i[v==0]
pw = ch(11); pi_, pv = edges(pw); pr = pi_[pv==1]
dac = ch(0); di, dv = edges(dac); dr = di[dv==1]
print("== PiPWM per PiEN window")
for a, b_ in zip(rises, falls):
    r = pr[(pr>=a)&(pr<b_)]
    if len(r) < 3: print(f"PiEN {a/rate:.3f}-{b_/rate:.3f}: PiPWM rises {len(r)}  level mean {pw[a:b_].mean():.3f}"); continue
    per = np.diff(r)/rate
    seg = pw[r[0]:r[-1]]
    # duty per second
    dut = [pw[r[k]:r[min(k+500,len(r)-1)]].mean()*100 for k in range(0, len(r)-1, 500)]
    print(f"PiEN {a/rate:.3f}-{b_/rate:.3f}: first PiPWM rise +{(r[0]-a)/rate*1e3:.2f}ms last edge {(pi_[(pi_<b_+2000)&(pi_>=a)][-1]-b_)/rate*1e3:+.2f}ms rel PiEN fall; period mean {per.mean()*1e3:.4f}ms min {per.min()*1e3:.2f} max {per.max()*1e3:.2f} -> {1/per.mean():.1f}Hz; duty {seg.mean()*100:.2f}%  chunks {' '.join(f'{x:.1f}' for x in dut)}")
print("== P500 per HVDC window (CH2)")
h = ch(2); hi, hv = edges(h)
for a, b_ in zip(hi[hv==1], hi[hv==0]):
    r = dr[(dr>=a-500)&(dr<b_+500)]
    if len(r)<3: print(f"HVDC {a/rate:.3f}-{b_/rate:.3f} P500 rises {len(r)}"); continue
    per = np.diff(r)/rate
    dut = [dac[r[k]:r[min(k+100,len(r)-1)]].mean()*100 for k in range(0, len(r)-1, 100)]
    print(f"HVDC {a/rate:.3f}-{b_/rate:.3f}: P500 first rise {(r[0]-a)/rate*1e3:+.2f}ms, period {per.mean()*1e3:.4f}ms, duty/100ms: {' '.join(f'{x:.1f}' for x in dut[:12])} ... final {dut[-2] if len(dut)>1 else dut[-1]:.2f}; LH high {ch(15)[a:b_].mean()*100:.1f}% RH {ch(14)[a:b_].mean()*100:.1f}%")
print("== LED"); li, lv = edges(ch(1)); p = np.diff(li)/rate
vals, cnt = np.unique(np.round(p,3), return_counts=True); print(list(zip(vals[np.argsort(-cnt)][:8], cnt[np.argsort(-cnt)][:8])))
print("LED slow segments:", [(f"{li[k]/rate:.2f}", f"{p[k]:.3f}") for k in np.flatnonzero(p>0.15)[:40]])
print("== CH4 edges"); i4, v4 = edges(ch(4)); print(' '.join(f"{x/rate:.4f}->{y}" for x,y in zip(i4,v4)))
print("== CH5"); i5, v5 = edges(ch(5)); g = np.diff(i5)/rate
print("gaps>5ms count", (g>0.005).sum(), "burst spacing", np.round(np.diff(i5[1:][g>0.005])/rate,3)[:20])
k = np.flatnonzero(g>0.005)[3]; seg = ch(5)[i5[k+1]-5:i5[k+1]+600]; print(''.join(map(str,seg)))
