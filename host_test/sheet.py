import sys,glob
from PIL import Image
files=sys.argv[2:]
ims=[Image.open(f) for f in files]
cols=min(len(ims),5)
rows=(len(ims)+cols-1)//cols
W,H=240,320
sheet=Image.new('RGB',(cols*(W+8),rows*(H+8)),(90,90,90))
for i,im in enumerate(ims): sheet.paste(im,((i%cols)*(W+8)+4,(i//cols)*(H+8)+4))
sheet.save(sys.argv[1])
