import sys, gzip, numpy as np
rate = 1e7
for T0, F in zip(sys.argv[1::2], sys.argv[2::2]):
    d = np.frombuffer(gzip.open(F).read(), dtype='<u2')
    def ed(n):
        b = ((d >> n) & 1).astype(np.int8); i = np.flatnonzero(np.diff(b)) + 1; return i, b[i], b
    print(f"\n== {T0} {F.split('/')[-1]} {len(d)/rate:.2f}s  levels at start: %04x" % d[0])
    ev = []
    for n, nm in ((13,'P207'),(9,'PiEN'),(3,'SD'),(2,'HVDC'),(8,'mode'),(4,'FSin')):
        i, v, b = ed(n)
        for x, y in zip(i, v): ev.append((x, nm, int(y)))
    i14, v14, b14 = ed(14); i15, v15, b15 = ed(15)
    r = i14[v14 == 1]
    if len(r):
        st = np.r_[0, np.flatnonzero(np.diff(r) > rate*1e-3) + 1]; en = np.r_[st[1:]-1, len(r)-1]
        f14 = i14[v14 == 0]
        for s, e in zip(st, en):
            ev.append((r[s], 'DRIVE first rise', 1)); ev.append((f14[f14 > r[e]][0] if (f14 > r[e]).any() else len(d), 'DRIVE last fall', 0))
            # widths and gaps in the first 3 ms
            rr = r[s:e+1]; rr = rr[rr < rr[0] + 0.003*rate]
            if len(rr) > 100 and rr[0] > 10:
                w14 = np.array([f14[f14 > x][0] - x for x in rr])*100
                r15 = i15[v15 == 1]; f15 = i15[v15 == 0]
                a = np.array([r15[r15 > x][0] - x for x in rr])*100           # CH14 rise -> CH15 rise
                g1 = a - w14                                                  # CH14 fall -> CH15 rise
                w15 = np.array([f15[f15 > x][0] for x in rr]) ; nxt = rr[1:]
                g2 = (nxt - w15[:-1])*100                                     # CH15 fall -> next CH14 rise
                print(f"   start at {rr[0]/rate:.4f}s, first 3 ms: CH14 width {w14.min():.0f}-{w14.max():.0f} ns (first {w14[0]:.0f}), gap CH14->CH15 {g1.min():.0f}-{g1.max():.0f}, gap CH15->CH14 {g2.min():.0f}-{g2.max():.0f}, n={len(rr)}")
    i0, v0, b0 = ed(0); r0 = i0[v0 == 1]
    i11, v11, b11 = ed(11); r11 = i11[v11 == 1]
    if len(r11) > 10: print(f"   Pi PWM duty {b11[r11[0]:r11[-1]].mean()*100:.1f}%  {(len(r11)-1)/((r11[-1]-r11[0])/rate):.1f} Hz")
    if len(r0) > 10: print(f"   P500 duty over last 100 pulses {b0[r0[-min(100,len(r0))]:r0[-1]].mean()*100:.2f}%  first P500 rise {r0[0]/rate:.4f}s")
    for x, nm, y in sorted(ev): print(f"   {x/rate:9.5f}s {nm} -> {y}")
    print("   both high samples:", int((b14 & b15).sum()))
