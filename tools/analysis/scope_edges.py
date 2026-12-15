import csv,sys
r=list(csv.reader(open(sys.argv[1])))[1:]
t=[float(x[0]) for x in r]; lh=[float(x[1]) for x in r]; rh=[float(x[2]) for x in r]
def edges(v,th=1.6):
    out=[]
    for i in range(1,len(v)):
        if (v[i-1]<th)!=(v[i]<th):
            f=(th-v[i-1])/(v[i]-v[i-1]); out.append((t[i-1]+f*(t[i]-t[i-1]), v[i]>v[i-1]))
    return out
L=edges(lh); R=edges(rh)
ns=lambda x:x*1e9
def stats(a): return f"min {min(a):.1f} / mean {sum(a)/len(a):.1f} / max {max(a):.1f} ns (n={len(a)})"
def widths(E): return [ns(E[i+1][0]-E[i][0]) for i in range(len(E)-1) if E[i][1] and not E[i+1][1]]
def periods(E):
    r=[e[0] for e in E if e[1]]; return [ns(b-a) for a,b in zip(r,r[1:])]
print("LH width  ",stats(widths(L))); print("RH width  ",stats(widths(R)))
print("LH period ",stats(periods(L))); print("RH period ",stats(periods(R)))
lr=[e[0] for e in L if e[1]]; lf=[e[0] for e in L if not e[1]]; rr=[e[0] for e in R if e[1]]; rf=[e[0] for e in R if not e[1]]
d=[ns(min(x for x in rr if x>a)-a) for a in lr if any(x>a for x in rr)]
print("LH rise -> RH rise",stats(d))
g1=[ns(min(x for x in rr if x>a)-a) for a in lf if any(x>a for x in rr)]
g2=[ns(min(x for x in lr if x>a)-a) for a in rf if any(x>a for x in lr)]
print("gap LH fall -> RH rise",stats(g1)); print("gap RH fall -> LH rise",stats(g2))
both=sum(1 for a,b in zip(lh,rh) if a>1.6 and b>1.6); print("samples with LH and RH both above 1.6 V:",both,"of",len(lh))
print("levels: LH",min(lh),max(lh),"RH",min(rh),max(rh))
if len(sys.argv)>2:
    print("first edges (ns from trigger):"); 
    print(" LH", [(round(ns(e[0]),1),'rise' if e[1] else 'fall') for e in L[:4]]); print(" RH", [(round(ns(e[0]),1),'rise' if e[1] else 'fall') for e in R[:4]])
    pre=[i for i,x in enumerate(t) if x<L[0][0]-20e-9]
    print(" before first LH edge: LH max %.2f V, RH max %.2f V over %.1f us"%(max(lh[i] for i in pre),max(rh[i] for i in pre),(t[pre[-1]]-t[pre[0]])*1e6))
