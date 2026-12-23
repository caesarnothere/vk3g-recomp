# pick.py out.png scale cols x0,y0,x1,y1 name:frame ... (screen points 960x544)
import sys,os
from PIL import Image
out,sc,cols,box=sys.argv[1],float(sys.argv[2]),int(sys.argv[3]),[int(v) for v in sys.argv[4].split(',')]
ims=[]
for a in sys.argv[5:]:
    n,f=a.split(':')
    for q in f.split(','):
        im=Image.open(f'work/stage3/{n}/shot_{int(q):05d}.ppm'); k=im.width/960
        im=im.crop([int(v*k) for v in box]); ims.append(im.resize((int((box[2]-box[0])*sc),int((box[3]-box[1])*sc))))
w,h=ims[0].size; r=(len(ims)+cols-1)//cols; s=Image.new('RGB',(w*cols+4*cols,(h+4)*r),'magenta')
for i,m in enumerate(ims): s.paste(m,(i%cols*(w+4),i//cols*(h+4)))
s.save(out)
