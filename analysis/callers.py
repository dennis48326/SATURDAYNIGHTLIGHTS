# callers.py <address inside a function> [levels]: who calls it
import json,sys,re,bisect
iv=lambda v:int(v,16) if isinstance(v,str) else v
F=sorted((iv(f['start']),iv(f['end']),f['name']) for f in json.load(open('xboxrecomp/tools/disasm/output/functions.json')))
ks=[f[0] for f in F]
def fn(a): return F[bisect.bisect_right(ks,a)-1]
C={}
for l in open('xboxrecomp/tools/disasm/output/asm/text.asm',errors='replace'):
    m=re.match(r'\s+0x([0-9A-F]+)\s+\S+\s+(call|jmp)\s+0x([0-9a-f]+)',l)
    if m: C.setdefault(int(m[3],16),[]).append(int(m[1],16))
def show(a,d,n):
    for c in C.get(a,[]):
        f=fn(c)
        if f[0]==a: continue
        print('  '*d+'%08X in %s'%(c,f[2]))
        if d<n: show(f[0],d+1,n)
f=fn(int(sys.argv[1],16)); print(f[2]); show(f[0],1,int(sys.argv[2]) if len(sys.argv)>2 else 1)
