import csv, glob, re, sys
import numpy as np

D = sys.argv[1]


def ts(f):
    m = re.search(r'_(\d{6})_(\d{3})\.csv', f)
    h = m.group(1)
    return int(h[:2]) * 3600 + int(h[2:4]) * 60 + int(h[4:]) + int(m.group(2)) / 1000


fs = sorted(glob.glob(D + '/auto_*.csv'), key=ts)
print(len(fs), 'captures saved')
for f in fs:
    r = np.array([[float(y) for y in x] for x in list(csv.reader(open(f)))[1:]])
    c4, c3, lh = r[:, 4], r[:, 3], r[:, 1]
    dt = (r[1, 0] - r[0, 0]) * 1e3
    if c4.max() > 0.15:
        i = np.flatnonzero(c4 > 0.15)
        k = np.argmax(c4)
        print(f[-14:-4], 'HV cmd peak %.2f V at %.0f ms of %.0f; >0.15 V from %.0f to %.0f ms; >1 V for %.1f ms; '
              'median while >0.15 V %.2f V; charger %.2f..%.2f; LH %.2f..%.2f'
              % (c4.max(), k * dt, len(c4) * dt, i[0] * dt, i[-1] * dt, (c4 > 1).sum() * dt,
                 np.median(c4[i]), c3.min(), c3.max(), lh.min(), lh.max()))
d = np.fromfile(D + '/la_100k.raw', dtype='<u2')
R = 1e5
print('analyser: %.0f s recorded' % (len(d) / R))
for ch, name in ((0, 'P500 pin'), (13, 'Pi_Footswitch'), (9, 'PiEN')):
    b = ((d >> ch) & 1).astype(np.int8)
    i = np.flatnonzero(np.diff(b)) + 1
    out, st = [], (0 if b[0] else None)
    for j in i:
        if b[j] == 1:
            st = j
        elif st is not None:
            out.append((st / R, (j - st) / R * 1e3))
            st = None
    m = []
    for s, l in out:
        if m and s - (m[-1][0] + m[-1][1] / 1e3) < 0.05:
            m[-1] = (m[-1][0], (s - m[-1][0]) * 1e3 + l)
        else:
            m.append((s, l))
    print(name, 'high intervals (start s: length ms):', ' '.join('%.2f:%.1f' % x for x in m[:14]))
led = ((d >> 1) & 1).astype(np.int8)
i = np.flatnonzero(np.diff(led)) + 1
g = np.diff(i) / R
print('LED pauses > 1 s (start s, length s):', ' '.join('%.2f:%.2f' % (i[k] / R, g[k]) for k in np.flatnonzero(g > 1)))
