import sys, numpy as np
d=np.fromfile(sys.argv[1],dtype='<u2'); rate=float(sys.argv[2]); ms=lambda i:i/rate*1000
ch=lambda n:((d>>n)&1).astype(np.int8)
def ed(b): return np.flatnonzero(np.diff(b))+1
fs=ch(13); lh=ch(15); rh=ch(14); dac=ch(0)
fe=ed(fs); press=fe[0]; release=fe[1]
le=ed(lh); re_=ed(rh); de=ed(dac)
print("Pi_Footswitch (P207, debounced press) falls at %.3f ms = t0; rises at t0+%.3f ms"%(ms(press),ms(release-press)))
print("first LH rise: t0+%.3f ms   first RH rise: t0+%.3f ms"%(ms(le[0]-press),ms(re_[0]-press)))
print("last LH fall:  release+%.3f ms   last RH fall: release+%.3f ms"%(ms(le[-1]-release),ms(re_[-1]-release)))
rises=de[dac[de]==1]; falls=de[dac[de]==0]
print("first P500 rise: t0+%.3f ms (= first LH + %.3f ms)"%(ms(rises[0]-press),ms(rises[0]-le[0])))
print("last P500 fall: release+%.3f ms"%ms(falls[-1]-release))
print("P500 pulses: n=%d, period %.4f ms"%(len(rises),ms(np.median(np.diff(rises)))))
w=[ms(falls[falls>r][0]-r) for r in rises if (falls>r).any()]
print("P500 high time per pulse, us (ramp):",' '.join("%.0f"%(x*1000) for x in w[:45]))
print("P500 high time last 5 pulses, us:",' '.join("%.0f"%(x*1000) for x in w[-5:]))
print("LH edges between first and last: %d, RH: %d; LH high %.1f%% of run"%(len(le),len(re_),100*lh[le[0]:le[-1]].mean()))
