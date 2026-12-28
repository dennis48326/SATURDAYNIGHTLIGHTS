"""benchsum.py <log>.. [from=<frame>]: a bench run's frame times, card ms and drawing thread ms; its late frames."""
import re,sys,numpy as np
start=next((int(a[5:]) for a in sys.argv if a.startswith('from=')),0)
for f in [a for a in sys.argv[1:] if '=' not in a]:
    s=open(f,errors='replace').read()
    m=re.search(r'\[BENCH\] start (\d+)',s); st=start or (int(m[1]) if m else 0)
    P=lambda r:{int(a[0]):[float(x) for x in a[1:]] for a in re.findall(r,s)}
    F=P(r'\[FRAMEF\] (\d+) dt ([\d.]+) busy ([\d.]+) draw ([\d.]+) decode ([\d.]+) present ([\d.]+) walk ([\d.]+) trap ([\d.]+)')
    G=P(r'\[GPUT\] (\d+) card ([\d.]+) ms, ([\d.]+) Mpixels, (\d+)')
    k=[i for i in F if i>=st]; a=np.array([F[i] for i in k]); g=np.array([G[i] for i in k if i in G])
    q=lambda v:'/'.join('%.1f'%x for x in np.percentile(v,[50,90,99,100]))
    d=a[:,0]; print(f'{f}: from {st}, {len(k)} frames, {1000/d.mean():.2f} fps; dt {q(d)}; late (>25 ms) {(d>25).sum()}; thread {q(a[:,1])} draw {q(a[:,2])} walk {q(a[:,5])} trap {q(a[:,6])}')
    if len(g): print('  card ms',q(g[:,0]),'Mpx',q(g[:,1]),'draws',q(g[:,2]),' >16.7 ms: %.2f%%'%((g[:,0]>16.7).mean()*100))
    try:
        c=np.genfromtxt(f.replace('bench-','smi-').replace('.log','.csv'),delimiter=','); print('  card clock %d MHz, busy %d%% (max %d), %d W'%(*np.nanmedian(c,0)[:2],c[:,1].max(),np.nanmedian(c[:,2])))
    except OSError: pass
    for i in sorted([i for i in k if F[i][0]>25],key=lambda i:-F[i][0])[:12]: print('  late',i,F[i],G.get(i))
