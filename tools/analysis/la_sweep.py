import sys, numpy as np
d=np.fromfile(sys.argv[1],dtype='<u2'); R=100e6; ns=1e9/R
a=((d>>15)&1).astype(np.int8); b=((d>>14)&1).astype(np.int8)
ea=np.flatnonzero(np.diff(a))+1; eb=np.flatnonzero(np.diff(b))+1
first='CH15' if ea[0]<eb[0] else 'CH14'
if ea[0]>eb[0]: a,b,ea,eb=b,a,eb,ea            # a = the output that pulses first
print("output that pulses first is on analyser",first,"; quiet before first edge: %.2f ms, no edge on either"%(ea[0]/R*1e3))
ar,af=ea[a[ea]==1],ea[a[ea]==0]; br,bf=eb[b[eb]==1],eb[b[eb]==0]
n=min(len(ar),len(af),len(br),len(bf))-1; ar,af,br,bf=ar[:n+1],af[:n+1],br[:n+1],bf[:n+1]
per=np.diff(ar)*ns; wa=(af-ar)[:n]*ns; wb=(bf-br)[:n]*ns; dl=(br-ar)[:n]*ns; g1=(br-af)[:n]*ns; g2=(ar[1:]-bf[:n])*ns
t=(ar[:n]-ar[0])/R*1e3
both=int(((a==1)&(b==1)).sum())
print("periods analysed:",n,"  samples with both high:",both)
cnt=per/(1e9/120e6)
print(" t ms | period ns (counts) | width A | width B | A->B delay | gap A-B | gap B-A   (means over 0.1 ms)")
for lo in np.arange(0,2.6,0.2):
    m=(t>=lo)&(t<lo+0.1)
    if m.any(): print(" %.1f | %7.1f (%5.1f) | %6.1f | %6.1f | %6.1f | %5.1f | %5.1f"%(lo,per[m].mean(),cnt[m].mean(),wa[m].mean(),wb[m].mean(),dl[m].mean(),g1[m].mean(),g2[m].mean()))
s=t<2.2
print("during the sweep (first 2.2 ms): gap A-B min %.0f max %.0f ns; gap B-A min %.0f max %.0f ns"%(g1[s].min(),g1[s].max(),g2[s].min(),g2[s].max()))
print("  width A min %.0f max %.0f; width B min %.0f max %.0f; |width A - width B| max %.0f ns"%(wa[s].min(),wa[s].max(),wb[s].min(),wb[s].max(),np.abs(wa[s]-wb[s]).max()))
print("  period: min %.0f max %.0f ns; largest change between consecutive periods %.0f ns"%(per[s].min(),per[s].max(),np.abs(np.diff(per[s])).max()))
print("  period ever shorter than the one 16 periods earlier by more than 10 ns:",bool((per[s][16:]<per[s][:-16]-10).any()))
# time at which mean period reaches 240 counts (2000 ns nominal, here scaled by oscillator)
end=per[(t>3)&(t<5)].mean(); sm=np.convolve(per,np.ones(16)/16,'same'); k=np.argmax(sm>=end-2)
print("steady period after the sweep: %.1f ns; sweep reaches it at t = %.3f ms"%(end,t[k]))
print("after the sweep (3..5 ms): width A %.1f, width B %.1f, delay %.1f, gaps %.1f / %.1f ns"%tuple(x[(t>3)&(t<5)].mean() for x in (wa,wb,dl,g1,g2)))
