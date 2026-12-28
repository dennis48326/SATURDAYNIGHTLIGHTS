import struct
from capstone import *
d=open('game_files/DEFAULT.XBE','rb').read(); u=lambda o:struct.unpack_from('<I',d,o)[0]
b=u(0x104);n=u(0x11c);h=u(0x120)-b
S=[(u(h+i*0x38+4),u(h+i*0x38+8),u(h+i*0x38+12),u(h+i*0x38+16)) for i in range(n)]
v=lambda o:next((va+o-ra for va,vs,ra,rs in S if ra<=o<ra+rs),None)
k=u(0x158)^0x5B6D40B6
o=next(ra+k-va for va,vs,ra,rs in S if va<=k<va+vs); th={}
while u(o): th[u(o)&0x7fff]=v(o); o+=4
def refs(pat):
    i=-1
    while (i:=d.find(pat,i+1))>=0:
        a=v(i)
        if a: yield a
for ordn,nm in((24,'ExQueryNVS'),(2,'AvSendTV'),(3,'AvSetDisplayMode')):
    print(nm,hex(th.get(ordn,0)),[hex(a) for a in refs(b'\xff\x15'+struct.pack('<I',th.get(ordn,0)))])
def callers(t):
    r=[]
    for va,vs,ra,rs in S:
        for i in range(ra,ra+rs-5):
            if d[i] in(0xE8,0xE9) and (va+i-ra+5+struct.unpack_from('<i',d,i+1)[0])&0xffffffff==t: r.append(hex(va+i-ra))
    return r
import sys
for t in sys.argv[1:]: print(t,callers(int(t,16)))
