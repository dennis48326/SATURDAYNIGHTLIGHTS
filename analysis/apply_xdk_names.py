"""Write XbSymbolDatabase names (as xdk_<name>) into the disassembler's functions.json."""
import json, os, re
FUNCS = 'xboxrecomp/tools/disasm/output/functions.json'
syms = {}
for l in open('analysis/xbsymbols.txt'):
    m = re.match(r'(\w+?)__FUN__\w+?__(\w+)\(', l) or re.match(r'(D3D8|DSOUND|XAPILIB|XONLINE\w*|XNET\w*|XGRAPHC|D3DX8|XACTENG)__(\w+)(?:\(.*)? =', l)
    a = re.search(r'= 0x([0-9a-f]+)$', l.strip())
    if m and a:
        syms[int(a.group(1), 16)] = 'xdk_' + m.group(2)
f = json.load(open(FUNCS))
iv = lambda v: int(v, 16) if isinstance(v, str) else v
used = set(fn['name'] for fn in f)
n = 0
for fn in f:
    s = iv(fn['start'])
    if s in syms and fn['name'].startswith('sub_'):
        name = syms[s]
        if name in used:
            name += '_%08X' % s
        used.add(name); fn['name'] = name; n += 1
tmp = FUNCS + '.tmp'
json.dump(f, open(tmp, 'w'), indent=1)
os.replace(tmp, FUNCS)
print('renamed', n)
