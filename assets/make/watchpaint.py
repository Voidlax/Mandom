import sys; sys.path[:0]=["tools"]
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
import watchmesh as M
K=4;N=512*K
def paint():
    al=np.zeros((N,N,4),float); sp=np.zeros((N,N,4),float); rng=np.random.default_rng(6)
    def rect(n,c,rough,met=1.,ao=1.,pad=3):
        x0,y0,x1,y1=[int(v*K) for v in M.TILE[n]]; p=pad*K; s=(slice(max(0,y0-p),y1+p),slice(max(0,x0-p),x1+p))
        al[s]=(*c,255); sp[s]=(met*255,rough*255,0,ao*255); return s
    gold=(250,206,98); al[:]=(*gold,255); sp[:]=(255,60,0,255)
    rect('gold',gold,.17); rect('rim',gold,.17); rect('hand',(250,200,96),.2); rect('dark',(92,66,22),.45,1,.5)
    rect('red',(196,24,30),.45,0); rect('yellow',(236,232,150),.4,0); s=rect('brush',(214,168,66),.42,1,.75)
    rect('glass',(255,255,255),.04,0); x0,y0,x1,y1=[int(v*K) for v in M.TILE['glass']]; al[y0-3*K:y1+3*K,x0-3*K:x1+3*K,3]=20
    for n,ro in (('centre',.15),('side',.24),('clasp',.24)):
        s=rect(n,gold,ro); x0,y0,x1,y1=[int(v*K) for v in M.TILE[n]]; Y,X=np.mgrid[y0:y1,x0:x1]
        d=np.minimum(Y-y0,y1-1-Y)/K; e=np.clip(d/7,0,1)[...,None]; box=(slice(y0,y1),slice(x0,x1))
        al[box][...,:3]*=.45+.55*e; sp[box][...,3]*=.35+.65*e[...,0]
        if n!='centre': g=rng.normal(0,1,(1,x1-x0)); g=np.repeat(g,y1-y0,0); sp[box][...,1]+=g*9; al[box][...,:3]*=(1+g*.012)[...,None]
        if n=='clasp':
            m=np.abs(Y-(y0+y1)/2)/K<1; al[box][m,:3]*=.4
    # the dial, brushed from the middle outwards
    cx,cy,r=[v*K for v in M.DIAL]; Y,X=np.mgrid[0:int(cy+r+5*K),0:int(cx+r+5*K)]; dx,dy=X-cx,cy-Y; q=np.hypot(dx,dy); on=q<r+5*K; a=np.arctan2(dx,dy)
    ray=rng.normal(0,1,2880); ray=np.convolve(np.r_[ray,ray[:8]],np.ones(5)/5,'valid')[:2880]; g=ray[((a/(2*np.pi)%1)*2880).astype(int)%2880]
    fan=np.cos(2*(a-.75))*.055+np.cos(4*a+.6)*.02
    base=np.array((228,229,234.))*(1+fan+g*.012)[...,None]; edge=1-.18*np.clip((q/r-.93)/.07,0,1)
    b=al[:Y.shape[0],:X.shape[1]]; b[on]=np.c_[np.clip(base*edge[...,None],0,255)[on],np.full(on.sum(),255)]
    t=sp[:Y.shape[0],:X.shape[1]]; t[on]=np.stack([np.full_like(q,150),np.clip(88+g*10+fan*120,30,200),np.zeros_like(q),255*edge],-1)[on]
    im=Image.fromarray(np.clip(al,0,255).astype('u1'),'RGBA'); dr=ImageDraw.Draw(im); mk=Image.new('L',(N,N)); dm=ImageDraw.Draw(mk)
    f=lambda p:(cx+p[0]/.0165*r,cy-p[1]/.0165*r); px=r/.0165
    for ang in np.radians(np.arange(0,360,30)):
        o=np.array([np.sin(ang),np.cos(ang)]);x=np.array([o[1],-o[0]]);z=.00055;x=x*1.35;c=o*M.MARK
        q4=[c-x*z-o*z,c+x*z-o*z,c+x*z+o*z,c-x*z+o*z]; big=[c+(p-c)*1.22 for p in q4]
        dr.polygon([f(p) for p in big],fill=(150,148,120,255)); dr.polygon([f(p) for p in q4],fill=(236,232,150,255)); dm.polygon([f(p) for p in big],fill=255)
    tri=[(-.0008,.01605),(.0008,.01605),(0,.01475)]; dr.polygon([f(p) for p in tri],fill=(228,210,96,255)); dm.polygon([f(p) for p in tri],fill=255)
    for p,q2,w in M.numerals():
        for D,c in ((dr,(196,24,30,255)),(dm,255)):
            D.line([f(p),f(q2)],fill=c,width=int(2*w*px)); 
            for e in (p,q2): u=f(e); D.ellipse([u[0]-w*px,u[1]-w*px,u[0]+w*px,u[1]+w*px],fill=c)
    sp[np.asarray(mk)>0]=(0,110,0,255)
    A=np.asarray(im).reshape(512,K,512,K,4).astype(float).mean((1,3)); P=sp.reshape(512,K,512,K,4).mean((1,3))
    return Image.fromarray(np.clip(A,0,255).astype('u1'),'RGBA'),Image.fromarray(np.clip(P,0,255).astype('u1'),'RGBA')
if __name__=='__main__':
    a,b=paint(); a.save('work/paint.png'); b.save('work/metal.png'); Image.new('RGB',(256,256),(128,128,255)).save('work/flat.png')
