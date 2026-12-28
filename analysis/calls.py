# calls.py <fn hex> [depth]: call tree of a function (names from XbSymbolDatabase), via the listing
import re,sys,glob,json
F=json.load(open('xboxrecomp/tools/disasm/output/functions.json'))
iv=lambda v:int(v,16) if isinstance(v,str) else v
name={iv(f['start']):f['name'] for f in F}
calls={}
for p in glob.glob('xboxrecomp/tools/disasm/output/asm/*.asm'):
    cur=None
    for l in open(p,errors='replace'):
        m=re.match(r'sub_([0-9A-F]{8}):|(\w+):$',l)
        if l.startswith('; Function:') or l.startswith('; Start:'):
            m=re.match(r'; Start: 0x([0-9A-F]+)',l)
            if m: cur=int(m.group(1),16); calls[cur]=[]
        elif cur is not None and l.startswith('  0x'):
            m=re.search(r'\b(call|jmp)\s+0x([0-9a-f]+)',l[36:])
            if m:
                t=int(m.group(2),16)
                if t in name and t!=cur: calls[cur].append(t)
seen=set()
def show(a,d,mx):
    print('  '*d+'%08X %s'%(a,name.get(a,'')if name.get(a,'').startswith('xdk') else ''))
    if a in seen or d>=mx: return
    seen.add(a)
    for t in dict.fromkeys(calls.get(a,[])): show(t,d+1,mx)
show(int(sys.argv[1],16),0,int(sys.argv[2]) if len(sys.argv)>2 else 2)
