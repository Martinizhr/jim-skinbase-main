"""la_presses.py T0 FILE.raw[.gz] [T0 FILE ...]: every footswitch press in 100 kHz la_pwm recordings.
T0 = clock time of the first sample, HH:MM:SS.s. Channels as found on 22 Dec 2026."""
import sys, gzip, numpy as np
rate = 1e5
def clk(t0, s):
    t = t0 + s; return "%02d:%02d:%06.3f" % (t//3600, (t%3600)//60, t%60)
def load(f):
    return np.frombuffer(gzip.open(f).read() if f.endswith('.gz') else open(f,'rb').read(), dtype='<u2')
for T0, F in zip(sys.argv[1::2], sys.argv[2::2]):
    h, m, s = T0.split(':'); t0 = int(h)*3600 + int(m)*60 + float(s)
    d = load(F); N = len(d)
    def ch(n): return ((d >> n) & 1).astype(np.int8)
    def ed(n):
        b = ch(n); i = np.flatnonzero(np.diff(b)) + 1; return i, b[i], b
    E = {n: ed(n) for n in (0, 2, 3, 4, 8, 9, 11, 13)}
    drv = ((d >> 14) | (d >> 15)) & 1
    di = np.flatnonzero(drv)
    print(f"\n=== {F.split('/')[-1]}  {clk(t0,0)} to {clk(t0,N/rate)}  start levels: FS(P207)={E[13][2][0]} PiEN={E[9][2][0]} HVDC={E[2][2][0]} SD={E[3][2][0]} mode={'BIPOLAR' if E[8][2][0] else 'mono'}")
    for x, v in zip(E[8][0], E[8][1]): print(f"  mode -> {'BIPOLAR' if v else 'mono'} at {clk(t0, x/rate)}")
    fi, fv, fb = E[13]
    falls = list(fi[fv == 0]); rises = list(fi[fv == 1])
    if fb[0] == 0: falls = [0] + falls
    for a in falls:
        r = [x for x in rises if x > a]; b = r[0] if r else N
        def first(n, val, lo, hi):
            i, v, _ = E[n]; k = i[(v == val) & (i >= lo) & (i < hi)]; return k[0] if len(k) else None
        f = lambda x, ref=a: "   --  " if x is None else "%+8.2f" % ((x - ref)/rate*1e3)
        raw_p = E[4][0][(E[4][1] == 0) & (E[4][0] <= a)]; raw_p = raw_p[-1] if len(raw_p) else None
        raw_r = E[4][0][(E[4][1] == 1) & (E[4][0] <= b)]; raw_r = raw_r[-1] if len(raw_r) and b < N else None
        en = first(9, 1, a - 100, b); sd = first(3, 0, a, b); hv = first(2, 1, a, b)
        k = di[(di >= a) & (di < b + 1000)]; p1 = k[0] if len(k) else None; pl = k[-1] if len(k) else None
        hvoff = first(2, 0, hv, b + 1000) if hv is not None else None
        sdoff = first(3, 1, b - 10, b + 30000); enoff = first(9, 0, b - 10, b + 60000)
        # Pi PWM duty and P500 duty over the last second (or whole) of the press
        pr = E[11][0][(E[11][1] == 1) & (E[11][0] >= a) & (E[11][0] < b)]
        pduty = ch(11)[pr[0]:pr[-1]].mean()*100 if len(pr) > 5 else float('nan')
        pfreq = (len(pr)-1)/((pr[-1]-pr[0])/rate) if len(pr) > 5 else float('nan')
        dr = E[0][0][(E[0][1] == 1) & (E[0][0] >= a) & (E[0][0] < b)]
        tail = dr[-min(len(dr), 500):]
        dduty = ch(0)[tail[0]:tail[-1]].mean()*100 if len(tail) > 5 else float('nan')
        mode = 'BIPO' if ch(8)[min(a + 100, N - 1)] else 'mono'
        ran = hv is not None
        print(f"press {clk(t0, a/rate)} {mode} held {(b-a)/rate:7.2f}s{'(to file end)' if b == N else ''}{'(from file start)' if a == 0 else ''}  PiPWM {pduty:5.1f}% {pfreq:6.1f}Hz  "
              + (f"RAN {((hvoff if hvoff else N)-hv)/rate:7.2f}s  P500 {dduty:5.2f}%" if ran else "NO TREATMENT (discarded or no permit)"))
        print(f"      ms after P207 low: input low {f(raw_p)}  PiEN {f(en)}  SD low {f(sd)}  first pulse {f(p1)}  HVDC {f(hv)}")
        if b < N:
            print(f"      release {clk(t0, b/rate)}; ms after P207 high: input high {f(raw_r, b)}  last drive sample {f(pl, b) if ran else '   --  '}  HVDC low {f(hvoff, b)}  SD high {f(sdoff, b)}  PiEN low {f(enoff, b)}"
                  + (f"   => pedal release to drive off {(pl - raw_r)/rate*1e3:.2f} ms" if ran and raw_r is not None and pl is not None else ""))
    # interruptions of the raw input inside presses
    i4, v4, _ = E[4]; print("  footswitch input edges:", len(i4), " P207 edges:", len(fi))
