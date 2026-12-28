import sys
from PIL import Image
for p in sys.argv[1:]:
    Image.open(p).convert('RGB').resize((640,480)).save(p[:-4]+'.png')
