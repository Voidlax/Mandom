from PIL import Image,ImageDraw,ImageFont,ImageFilter
import numpy as np,json
from scipy import ndimage as nd
W,H=2048,1536
S=3   # work this much bigger, then down
atlas=np.zeros((H,W,4),np.float32)
rects={}
cx=cy=row=0
def put(name,a):
    global cx,cy,row
    h,w=a.shape[:2]
    if cx+w+8>W: cx=0;cy+=row+8;row=0
    assert cy+h<=H,(name,cy,h)
    atlas[cy:cy+h,cx:cx+w]=a; rects[name]=[cx,cy,w,h]; cx+=w+8; row=max(row,h)
def smoothmask(m,s): return nd.gaussian_filter(m.astype(float),s)
def poly(x,y): return np.stack([np.ones_like(x),x,y,x*y,x*x,y*y],-1)
def glyph(name,path,box,seeds,up,thr,rim,rimc=(0.02,0.0,0.03),height=None,groups=None,pad=30,white=0,inv=0):
    im=Image.open(path).convert('RGB').crop(box); im=im.resize((im.width*up,im.height*up),Image.LANCZOS)
    a=np.asarray(im).astype(float)/255; l=a@[.299,.587,.114]
    lab,n=nd.label(l<thr if inv else l>thr)
    out=None; H0,W0=l.shape
    P=pad*up//2
    fill=np.zeros((H0+2*P,W0+2*P,3)); al=np.zeros((H0+2*P,W0+2*P))
    for (x,y) in seeds:
        w_=lab[max(0,(y-9)*up):(y+9)*up,max(0,(x-9)*up):(x+9)*up].ravel(); w_=w_[w_>0]; k=np.bincount(w_).argmax()
        m=lab==k
        m=nd.binary_fill_holes(m)
        yy,xx=np.where(nd.binary_erosion(m,iterations=up))
        A=poly(xx/W0,yy/H0); c,*_=np.linalg.lstsq(A,a[yy,xx],rcond=None)
        Y,X=np.mgrid[-P:H0+P,-P:W0+P]
        col=np.clip(poly(X/W0,Y/H0)@c,0,1)
        big=np.pad(m,P); soft=np.clip((smoothmask(big,up*.9)-.5)*up*1.2+.5,0,1)
        fill=fill*(1-soft[...,None])+col*soft[...,None]; al=np.maximum(al,soft)
    d=nd.distance_transform_edt(al<.5)
    r=rim*up
    edge=np.clip(r-d+.5,0,1); edge=np.clip((nd.gaussian_filter(edge,up*.8)-.5)*up+.5,0,1)
    rgb=np.array(rimc)*(1-al[...,None])+fill*al[...,None]
    if white:
        e2=np.clip(r+white*up-d+.5,0,1); e2=np.clip((nd.gaussian_filter(e2,up*.8)-.5)*up+.5,0,1)
        rgb=rgb*edge[...,None]+(1-edge[...,None])*1.0; edge=e2
    pm=np.concatenate([rgb*edge[...,None],edge[...,None]],-1)
    ys,xs=np.where(edge>.01); pm=pm[ys.min():ys.max()+1,xs.min():xs.max()+1]
    save(name,pm,height)
def save(name,pm,height):
    h,w=pm.shape[:2]; k=height/h; size=(max(1,round(w*k)),height)
    ch=[np.asarray(Image.fromarray(pm[...,i].astype(np.float32)).resize(size,Image.LANCZOS)) for i in range(4)]
    put(name,np.clip(np.stack(ch,-1),0,1))
Z='ref/z1.jpg'; M='st/Ringo_Mandom.jpg'
glyph('do',Z,(0,90,300,560),[(160,272),(120,112),(213,92)],3,.29,13,height=420)
glyph('gu',Z,(460,280,786,1190),[(193,188),(251,248),(175,557)],3,.29,12,height=600)
glyph('oo',Z,(460,280,786,1190),[(207,725)],3,.29,11,height=280)
glyph('o1',Z,(0,1560,390,2330),[(124,267)],3,.29,12,height=520)
glyph('o2',Z,(60,2080,300,2576),[(106,192)],3,.29,10,height=380)
glyph('go1',M,(40,780,150,980),[(60,42),(90,45),(45,118)],10,.24,3.6,height=440)
glyph('go2',M,(430,1020,620,1160),[(82,68),(107,43),(127,51)],10,.24,3.6,height=330)
glyph('go3',M,(620,980,760,1160),[(100,30),(111,64),(116,95)],10,.80,2.6,(1,1,1),height=330,inv=1)
glyph('go4',M,(140,1050,260,1170),[(45,45),(84,28),(96,28)],10,.80,2.6,(1,1,1),height=330,inv=1)
# the name as it stands on the page
im=Image.open(M).convert('RGB').crop((445,293,716,352)); up=10
im=im.resize((im.width*up,im.height*up),Image.LANCZOS); a=np.asarray(im).astype(float)/255
l=a@[.299,.587,.114]; m=l<.42; lab,n=nd.label(m); ar=nd.sum(m,lab,range(1,n+1)); keep=np.isin(lab,[i+1 for i in range(n) if 1500<ar[i]]); keep[:,:60]=0
P=80; keep=np.pad(keep,P); al=np.clip((nd.gaussian_filter(keep.astype(float),5)-.5)*8+.5,0,1)
yy=np.where(al>.5)[0]; y0,y1=yy.min(),yy.max(); t=((np.arange(al.shape[0])-y0)/(y1-y0)).clip(0,1)[:,None,None]
top,mid,bot=np.array([.03,.0,.42]),np.array([.22,.02,.60]),np.array([.52,.0,.80])
col=np.where(t<.5,top+(mid-top)*t*2,mid+(bot-mid)*(t*2-1))
d=nd.distance_transform_edt(al<.5); ed=lambda r:np.clip((nd.gaussian_filter((d<r).astype(float),6)-.5)*8+.5,0,1)
w,p=ed(34),ed(46)
rgb=col*al[...,None]+(1-al[...,None])*1.0; rgb=rgb*w[...,None]+(1-w[...,None])*np.array([.98,.55,.86])
pm=np.concatenate([rgb*p[...,None],p[...,None]],-1); ys,xs=np.where(p>.01); save('name',pm[ys.min():ys.max()+1,xs.min():xs.max()+1],230)

# the digits on the dial: green while it goes back, red on the page where he explains it
def digits(name,box,h):
    up=12; im=Image.open(Z).convert('RGB').crop(box); im=im.resize((im.width*up,im.height*up),Image.LANCZOS)
    l=(np.asarray(im)/255.)@[.299,.587,.114]; m=l<.36; lab,n=nd.label(m); ar=nd.sum(m,lab,range(1,n+1)); m=np.isin(lab,[i+1 for i in range(n) if ar[i]>9000])
    m=np.pad(m,60); al=np.clip((nd.gaussian_filter(m.astype(float),9)-.5)*10+.5,0,1)
    d=nd.distance_transform_edt(al<.5); e=np.clip((nd.gaussian_filter((d<20).astype(float),6)-.5)*8+.5,0,1)
    for suf,c,rim in (('g',(.03,.20,.02),0),('r',(.86,.10,.02),1)):
        c=np.array(c); A=e if rim else al
        rgb=c*al[...,None]+(1-al[...,None])*np.array([1,.86,.2]) if rim else c*np.ones(al.shape+(1,))
        pm=np.concatenate([rgb*A[...,None],A[...,None]],-1); ys,xs=np.where(e>.01); save(name+suf,pm[ys.min():ys.max()+1,xs.min():xs.max()+1],h)
digits('60',(190,1455,275,1537),150); digits('5',(480,1445,535,1525),140)
# what he says, in the bubbles of the page
NAVY=(16,24,72); RED=(196,28,20)
ant='fonts/ShipporiAntique-Regular.ttf'; blk='fonts/ZenKakuBlack.ttf'
V={'「':'﹁','」':'﹂','『':'﹃','』':'﹄'}
def bubble(name,box,seed,cols,k,more=None):
    up=8; im=Image.open(M).convert('RGB').crop(box); W0,H0=im.size; im=im.resize((W0*up,H0*up),Image.LANCZOS)
    l=(np.asarray(im)/255.)@[.299,.587,.114]; lab,n=nd.label(l>.62); m=nd.binary_fill_holes(lab==lab[seed[1]*up,seed[0]*up])
    P=4*up; m=nd.binary_opening(np.pad(m,((P,P),(P+(16*up if more else 0),P))),iterations=5) if not more else nd.binary_opening(np.pad(m,P),iterations=5); lab,n=nd.label(m); m=lab==lab[seed[1]*up+P,seed[0]*up+P]
    if more:
        Y,X=np.mgrid[0:m.shape[0],0:m.shape[1]]; a=np.arctan2(Y-(more[1]-box[1])*up-P,X-(more[0]-box[0])*up-P); w=1+.012*np.sin(a*7+1)+.01*np.sin(a*11)
        m=m|((((X-P)/up+box[0]-more[0])/more[2]/w)**2+(((Y-P)/up+box[1]-more[1])/more[3]/w)**2<1)
    al=np.clip((nd.gaussian_filter(m.astype(float),4)-.5)*6+.5,0,1); d=nd.distance_transform_edt(al<.5)
    e=np.clip((nd.gaussian_filter((d<1.5*up).astype(float),4)-.5)*6+.5,0,1)
    t=Image.new('RGB',(al.shape[1],al.shape[0]),'white'); D=ImageDraw.Draw(t)
    for x,y,size,pitch,text,ruby in cols:
        x-=box[0];y-=box[1]; heavy=False; n=0; at_=[]; yy=y
        for ch in text:
            if ch=='<': heavy=True; continue
            if ch=='>': heavy=False; continue
            f=ImageFont.truetype(blk if heavy else ant,int(size*up)); c=RED if heavy else NAVY
            adv=pitch*(.62 if ch in V else 1); px,py=(x*up+P,(yy+(adv-pitch/2 if ch in '「『' else pitch/2))*up+P); at_.append(yy+adv/2); yy+=adv
            if ch in V:
                g=Image.new('L',(int(size*up*1.4),)*2,0); ImageDraw.Draw(g).text((g.width//2,g.height//2),ch,font=f,fill=255,anchor='mm'); g=g.rotate(-90)
                t.paste(c,(int(px-g.width/2),int(py-g.height/2)),g)
            elif ch in 'ッょ': D.text((px+size*up*.10,py-size*up*.08),ch,font=f,fill=c,anchor='mm')
            else: D.text((px,py),ch,font=f,fill=c,anchor='mm')
            n+=1
        for at,r in ruby:
            rs=size*.46 if size<24 else size*.33; f=ImageFont.truetype(ant,int(rs*up)); X=(x+size*.5+rs*.55)*up+P
            for i,ch in enumerate(r): D.text((X,(np.interp(at,range(len(at_)),at_)+(i-(len(r)-1)/2)*rs*.98)*up+P),ch,font=f,fill=NAVY if ch=='・' else NAVY,anchor='mm')
    rgb=np.asarray(t)/255.*al[...,None]+(1-al[...,None])*np.array([.05,.03,.06]); pm=np.concatenate([rgb*e[...,None],e[...,None]],-1)
    ys,xs=np.where(e>.01); pm=pm[ys.min():ys.max()+1,xs.min():xs.max()+1]; save(name,pm,int(pm.shape[0]/up*k))
bubble('b1',(490,45,760,285),(110,60) if False else (240,120),[(690,68,43,43,'ほんの',[]),(630,92,33,34,'<「6秒」>',[(2,'びょう')])],1.7)
bubble('b2',(595,345,760,505),(100,130),[(709,380,18.5,18.5,'それ以上',[(2.5,'いじょう')]),(679,380,18.5,18.5,'長くもなく',[(0,'なが')]),(650,380,18.5,18.5,'短くもなく',[(0,'みじか')])],2.1)
bubble('b3',(31,520,192,770),(70,30),[(112,539,17.5,17.3,'キッカリ<「6秒」>だけ',[(6,'びょう'),(8,'・'),(9,'・')]),(81,539,17.5,17.3,'<「時」>を戻す事が出来る',[(1,'とき'),(4,'もど'),(6,'こと'),(9.5,'でき')])],2.1,(97,636,61,112))
bubble('b4',(41,935,160,1140),(80,70),[(121,1008,28,28,'それが',[]),(82,1010,27,27,'<『能力』>',[(1.5,'のうりょく')])],1.8)
json.dump(rects,open('work/rects.json','w'))
np.save('work/atlas1.npy',atlas)
bg=np.zeros((H,W,3))+np.array([.75,.25,.3]); v=atlas[...,:3]+bg*(1-atlas[...,3:]); Image.fromarray((v*255).astype(np.uint8)).save('work/atlas.png'); print(rects,cy+row)
