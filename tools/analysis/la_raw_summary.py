"""raw.py FILE RATE_HZ [maxlist]: per channel summary of an la_pwm capture (16-bit words)."""
import sys, numpy as np
d = np.fromfile(sys.argv[1], dtype='<u2'); rate = float(sys.argv[2]); lim = int(sys.argv[3]) if len(sys.argv) > 3 else 8
names = {0:'P500 DAC',1:'LED',8:'PiTreatEn',9:'PiEN',10:'PiSounder',11:'PiPWM',12:'Pi_Temp_OS',13:'Pi_Footswitch',14:'RH',15:'LH'}
print(f"{len(d)} samples, {len(d)/rate*1000:.2f} ms at {rate:g} Hz")
for ch in sorted(names):
    b = ((d >> ch) & 1).astype(np.int8); idx = np.flatnonzero(np.diff(b)) + 1
    print(f"CH{ch:<2} {names[ch]:<13} starts {b[0]}, {len(idx)} edges, high {100*b.mean():5.1f}%  " +
          ' '.join(f"{i/rate*1000:.4f}ms->{b[i]}" for i in idx[:lim]))
