import sys
from PIL import Image
out,ps=sys.argv[1],sys.argv[2:]
n=len(ps); c=3; r=(n+c-1)//c
S=Image.new('RGB',(c*480,r*360))
for i,p in enumerate(ps): S.paste(Image.open(p).convert('RGB').resize((476,356)),((i%c)*480,(i//c)*360))
S.save(out)
