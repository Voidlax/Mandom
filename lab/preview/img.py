import sys,glob,os
from PIL import Image
d=os.path.dirname(os.path.abspath(__file__))
if sys.argv[1]=='in':
    for f in glob.glob(d+'/s_*.png'): open(f[:-4]+'.rgba','wb').write(Image.open(f).convert('RGBA').tobytes())
else: # out scale cols files...
    k=float(sys.argv[2]);c=int(sys.argv[3]);im=[Image.frombytes('RGBA',(1920,1080),open(f'{d}/o_{n}.raw','rb').read()).convert('RGB') for n in sys.argv[4:]]
    w,h=int(1920*k),int(1080*k);s=Image.new('RGB',(w*c,h*-(-len(im)//c)))
    for i,m in enumerate(im): s.paste(m.resize((w,h),Image.LANCZOS),(i%c*w,i//c*h))
    s.save(sys.argv[1])
