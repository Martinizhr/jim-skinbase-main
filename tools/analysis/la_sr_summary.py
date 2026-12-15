import sys,zipfile,re
# usage: rle.py file.sr  -> per channel: initial level and list of transitions (time ms, new level), max 12 shown
z=zipfile.ZipFile(sys.argv[1]); meta=z.read('metadata').decode()
rate=re.search(r'samplerate=(.+)',meta).group(1).strip(); mult={'MHz':1e6,'kHz':1e3,'Hz':1}
v,u=rate.split(); rate=float(v)*mult[u]
unit=int(re.search(r'unitsize=(\d+)',meta).group(1))
probes={int(m.group(1)):m.group(2).strip() for m in re.finditer(r'probe(\d+)=(.+)',meta)}
names=sorted(n for n in z.namelist() if n.startswith('logic-1'))
import numpy as np
data=np.concatenate([np.frombuffer(z.read(n),dtype={1:'u1',2:'<u2',4:'<u4'}[unit]) for n in sorted(names,key=lambda s:int(s.split('-')[-1]) if s.count('-')>1 else 0)])
print(f"rate {rate:g} Hz, {len(data)} samples, {len(data)/rate*1000:.1f} ms")
lim=int(sys.argv[2]) if len(sys.argv)>2 else 12
for p,name in sorted(probes.items()):
    b=((data>>(p-1))&1).astype(np.int8); idx=np.flatnonzero(np.diff(b))+1
    print(f"{name}: starts {b[0]}, {len(idx)} transitions, high {100*b.mean():.1f}%", '; '.join(f"{i/rate*1000:.4f}ms->{b[i]}" for i in idx[:lim]))
