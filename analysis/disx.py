import struct,sys
from capstone import *
d=open('game_files/DEFAULT.XBE','rb').read(); u=lambda o:struct.unpack_from('<I',d,o)[0]
b=u(0x104);n=u(0x11c);h=u(0x120)-b
S=[(u(h+i*0x38+4),u(h+i*0x38+8),u(h+i*0x38+12)) for i in range(n)]
md=Cs(CS_ARCH_X86,CS_MODE_32)
for a in sys.argv[1:]:
    s,e=[int(x,16) for x in a.split('-')]
    for va,vs,ra in S:
        if va<=s<va+vs:
            for i in md.disasm(d[ra+s-va:ra+e-va],s): print('%08X %s %s'%(i.address,i.mnemonic,i.op_str))
    print()
