# Function starts the disassembler missed. A 32-bit value anywhere in the XBE
# that points into code, is not a known function start, follows padding or the
# end of a function, and decodes cleanly to a ret / tail jump.
# scan_gaps.py [write]: write = add them to analysis/seed_functions.json
import json, struct, sys, os, bisect, re, glob
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
d = open('game_files/DEFAULT.XBE', 'rb').read()
base = struct.unpack_from('<I', d, 0x104)[0]
nsec = struct.unpack_from('<I', d, 0x11C)[0]; sh = struct.unpack_from('<I', d, 0x120)[0] - base
secs = [struct.unpack_from('<5I', d, sh + i*56) for i in range(nsec)]
CODE = [(0x11000,0x11000+0x448824),(0x459840,0x46A000),(0x46D980,0x46FA5C),(0x46FA60,0x482D40),(0x482D40,0x4A1700),(0x4A1700,0x4A1940),(0x4A1940,0x4AC140),(0x4AC140,0x4B52E0),(0x6289C0,0x62FB40)]
def off(va):
    for fl, a, vs, ro, rs in secs:
        if a <= va < a + rs: return ro + va - a
iv = lambda v: int(v, 16) if isinstance(v, str) else v
F = json.load(open('xboxrecomp/tools/disasm/output/functions.json'))
if os.path.exists('analysis/seed_functions.json'):      # judge our own seeds again
    own = {int(s['start'], 16) for s in json.load(open('analysis/seed_functions.json')) if s['note'].startswith('scan_gaps')}
    F = [f for f in F if (int(f['start'], 16) if isinstance(f['start'], str) else f['start']) not in own]
starts = {iv(f['start']) for f in F}
rng = sorted((iv(f['start']), iv(f['end'])) for f in F)
ks = [a for a, b in rng]
def inside(va):
    i = bisect.bisect_right(ks, va) - 1
    return i >= 0 and rng[i][0] < va < rng[i][1] and rng[i]
vals = {}
for k in range(4):
    n = (len(d) - k) // 4
    for i, v in enumerate(struct.unpack_from('<%dI' % n, d, k)):
        if 0x11000 <= v < 0x62FB40 and v not in starts: vals.setdefault(v, []).append(i*4 + k)
md = Cs(CS_ARCH_X86, CS_MODE_32)
out = []
for v in sorted(vals):
    if not any(a <= v < b for a, b in CODE): continue
    o = off(v)
    if o is None or o < 8: continue
    p = d[o-1]
    ended = p in (0xCC, 0x90, 0xC3) or d[o-3] == 0xC2 and d[o-1] == 0 or d[o-5] == 0xE9 or d[o-2] == 0xEB
    prologue = d[o:o+3] == b'\x55\x8b\xec'
    if not (ended or prologue) or inside(v): continue
    # Unaligned code after a ret, with no immediate that names it, is an arm
    # of a jump table: the lifter finds those itself.
    def imm(q): return d[q-1] == 0x68 or 0xB8 <= d[q-1] <= 0xBF or d[q-6] == 0xC7 or d[q-7] == 0xC7 or d[q-5] == 0xC7
    # (A switch's table is in the code; one in a data section is a table of
    # functions, such as the C runtime's x87 case routines.)
    def indata(q): return any(ro <= q < ro + rs and not any(a <= x + q - ro < b for a, b in CODE) for fl, x, vs, ro, rs in secs) and q % 4 == 0
    if p not in (0xCC, 0x90) and not prologue and v % 16 and not any(imm(q) or indata(q) for q in vals[v]): continue
    # inside a jump table: this dword and a neighbour are code addresses
    def codeptr(q): return 0x11000 <= struct.unpack_from('<I', d, q)[0] < 0x4B52E0
    if any(codeptr(o - s) and (codeptr(o - s + 4) or codeptr(o - s - 4)) for s in range(4)): continue
    if d[o] in (0xCC, 0x90, 0x00): continue
    ok = False; n = 0
    for ins in md.disasm(d[o:o+20000], v):
        n += 1
        if ins.mnemonic in ('ret', 'jmp'): ok = True; break
        if ins.mnemonic == 'int3' and n > 8: ok = True; break     # ends in a call that does not return
        if ins.mnemonic in ('int3','hlt','in','out','insb','outsb','insd','outsd','arpl','les','lds','bound','daa','das','aaa','aas','into','retf','iretd'): break
        if ins.mnemonic == 'add' and ins.bytes == b'\0\0': break
        if v + 20000 and ins.address in starts and ins.address != v: ok = True; break
    if ok: out.append((v, n))
print(len(out), 'candidates', file=sys.stderr)
if 'write' in sys.argv:
    P = 'analysis/seed_functions.json'
    S = json.load(open(P)) if os.path.exists(P) else []
    S = [s for s in S if not s['note'].startswith('scan_gaps')]
    have = {iv(s['start']) for s in S}
    for v, n in out:
        if v not in have: S.append({'start': '0x%08X' % v, 'note': 'scan_gaps: referenced code after padding', 'observed': True})
    json.dump(S, open(P + '.tmp', 'w'), indent=1); os.replace(P + '.tmp', P); print(len(S), 'seeds')
else:
    for v, n in out: print('%08X %d' % (v, n))
