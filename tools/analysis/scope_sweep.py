import csv,sys,numpy as np
V='verification/2026-12-15_3v3-only/'
def load(n):
    r=np.array([[float(y) for y in x] for x in list(csv.reader(open(V+n)))[1:]]); return r[:,0],r[:,1],r[:,2]
def edges(t,v,th=1.6):
    i=np.flatnonzero((v[:-1]<th)!=(v[1:]<th)); f=(th-v[i])/(v[i+1]-v[i]); return t[i]+f*(t[i+1]-t[i]), v[i+1]>v[i]
exp=lambda tt: 200+40*np.clip(tt/2e-3,0,1)           # expected period in counts
CNT=1e9/120e6                                       # ns per count (nominal)
# 250 MS/s: the first periods
t,lh,rh=load('T9_sweep_250M.csv'); el,rl=edges(t,lh); er,rr=edges(t,rh)
Lr,Lf,Rr,Rf=el[rl],el[~rl],er[rr],er[~rr]
print("250 MS/s, first periods: LH before first edge max %.2f V"%lh[t<Lr[0]-2e-8].max())
print("  LH widths ns:",np.round((Lf[:4]-Lr[:4])*1e9,1)," RH widths:",np.round((Rf[:4]-Rr[:4])*1e9,1))
print("  LH periods ns:",np.round(np.diff(Lr)*1e9,1))
print("  LH rise->RH rise ns:",np.round((Rr[:4]-Lr[:4])*1e9,1))
print("  gap LH fall->RH rise ns:",np.round((Rr[:4]-Lf[:4])*1e9,1)," gap RH fall->LH rise:",np.round((Lr[1:5]-Rf[:4])*1e9,1))
print("  both high samples:",int(((lh>1.6)&(rh>1.6)).sum()))
# 25 MS/s: period per group of 8
t,lh,rh=load('T9_sweep_25M.csv'); el,rl=edges(t,lh); Lr=el[rl]; er,rr=edges(t,rh); Rr,Rf=er[rr],er[~rr]; Lf=el[~rl]
t0=Lr[0]
print("25 MS/s: time after start (us) -> measured period (counts) / expected")
for k in range(0,len(Lr)-8,8):
    p=(Lr[k+8]-Lr[k])/8*1e9/CNT; tm=(Lr[k]+Lr[k+8])/2-t0
    print("  %6.1f  %.2f / %.2f"%(tm*1e6,p,exp(tm)))
n=min(len(Lf),len(Rr)); g=(Rr[:n]-Lf[:n])*1e9; g=g[(g>0)&(g<600)]
print("  gap LH fall->RH rise over the window: mean %.1f ns, min %.1f, max %.1f (n=%d); both high samples %d"%(g.mean(),g.min(),g.max(),len(g),int(((lh>1.6)&(rh>1.6)).sum())))
# slow captures: frequency by FFT in sliding windows
for name,fs,W in (('T9_sweep_2.5M.csv',2.5e6,256),('T9_sweep_1.25M.csv',1.25e6,128)):
    t,lh,rh=load(name); i0=np.argmax(lh>1.6); print(name,"time after start (us) -> period counts measured / expected")
    for s in range(i0,len(lh)-W,W):
        x=lh[s:s+W]-lh[s:s+W].mean(); X=np.abs(np.fft.rfft(x*np.hanning(W),8*W)); k=np.argmax(X[8:])+8
        a,b,c=X[k-1],X[k],X[k+1]; k=k+0.5*(a-c)/(a-2*b+c); f=k*fs/(8*W); tm=(s+W/2-i0)/fs
        print("  %7.1f  %.2f / %.2f"%(tm*1e6,120e6/f,exp(tm)))
