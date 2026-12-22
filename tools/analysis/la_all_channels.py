import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = float(sys.argv[2])
print(len(d), "samples", len(d)/rate, "s")
for ch in range(16):
    b = ((d >> ch) & 1).astype(np.int8); idx = np.flatnonzero(np.diff(b)) + 1
    s = f"CH{ch:<2} starts {b[0]} edges {len(idx):>8} high {100*b.mean():6.2f}%"
    if 0 < len(idx) <= 40: s += "  " + ' '.join(f"{i/rate:.3f}s->{b[i]}" for i in idx)
    elif len(idx) > 40: s += f"  first {idx[0]/rate:.3f}s last {idx[-1]/rate:.3f}s"
    print(s)
