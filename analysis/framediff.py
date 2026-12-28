# framediff.py <out.png> <a.bmp> <b.bmp>: a, and below it |a - b| x 5
import sys
from PIL import Image,ImageChops
o,a,b=sys.argv[1],*[Image.open(p).convert('RGB') for p in sys.argv[2:4]]
S=Image.new('RGB',(a.width,a.height*2)); S.paste(a,(0,0)); S.paste(ImageChops.difference(a,b).point(lambda v:min(255,v*5)),(0,a.height)); S.save(o)
