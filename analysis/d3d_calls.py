"""Which D3D-section functions the game's own code calls, and from where."""
import json,re,collections
f=json.load(open('xboxrecomp/tools/disasm/output/functions.json'))
iv=lambda v:int(v,16) if isinstance(v,str) else v
sy={}
for l in open('analysis/xbsymbols.txt'):
    m=re.match(r'(\S+?)\(?.*= 0x([0-9a-f]+)$',l.strip())
    if m:
        n=l.split('(')[0].split(' =')[0].split('__')[-1]; sy[int(m.group(2),16)]=n
c=collections.defaultdict(list)
for fn in f:
    if iv(fn['start'])<0x459824:
        for t in fn['calls_to']:
            t=iv(t)
            if 0x459840<=t<0x46D980: c[t].append(iv(fn['start']))
for t in sorted(c): print('%08X %-45s %s'%(t,sy.get(t,'?'),' '.join('%X'%x for x in c[t][:8])))
print(len(c))
