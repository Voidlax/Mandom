import sys,json,os,struct
sys.path[:0]=['tools','mce/tools/clothing/app']
from gta6imp import drawable as D, writer as W, cleanvest as CV
from gta6imp.name64 import name64
import numpy as np, watchmesh as M
P='wx/packs.rpf/packs/base/models/metapeds_w.rpf/'
DON='watchcrowex_mr1_001_regular_ws00_full'; NAME='watchsports_mr1_003_regular_ws00_full'
KEYS={0xf39230acffc6bc6e:0xa59b9c63a63cd54c,0xc57f04e24b8b7f94:0xf2317c886dfc29fd,0xad403d6942a9560b:0xdbddf636a9ba6776,0xb45a0a9ee510df06:0x64202dda4d01f8ac}
rows={json.loads(l)['name']:json.loads(l)['virtual'] for l in open('wls.json',encoding='utf8')}
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
PLAN={'':[M.metal(1),M.glass(1),M.metal(2)],'+hi':[M.metal(0),M.glass(0)],'+lo':[M.metal(3)]}
def w8(w):
    q=np.floor(w*255).astype(int); q[np.arange(len(q)),w.argmax(1)]+=255-q.sum(1); return q.astype('u1')
for suf,parts in PLAN.items():
    dr=W.Drawable.load(P+DON+suf+'.zdd',rows[DON+suf]); G=[dr.geometry(i) for i in range(len(dr.geos))]
    for i,(g,(p,n,t,w,f)) in enumerate(zip(G,parts)):
        nv=len(p); geo=dr.geos[i]; p=p-[0,0,1]; R={}
        for s,(fmt,b) in g['raw'].items():
            a=np.frombuffer(b,'u1').reshape(g['nv'],-1); u,c=np.unique(a,axis=0,return_counts=True)
            if suf=='+hi' or i==0: print(suf,i,'slot',s,hex(fmt),a.shape[1],len(u),u[c.argmax()].tolist())
            R[s]=np.tile(u[c.argmax()],(nv,1)).tobytes()
        R[2]=D.octa_encode(n).astype('<u4').tobytes()
        R[UV]=np.clip(np.rint(t*8192),-32768,32767).astype('<i2').tobytes() if (UV:=3) in g['raw'] else None
        ww=w8(w); o=np.argsort(-ww.astype(int),axis=1,kind='stable'); ww=np.take_along_axis(ww,o,1); R[6]=ww.tobytes(); R[8]=np.where(ww>0,o,0).astype('u1').tobytes()
        m=g['header']['mode']; base,step=D.fit_quantiser(D.model_to_slots(p,m)); q=D.encode_positions(D.model_to_slots(p,m),base,step)
        vb=W.encode_blob(dr.buf_bytes(geo['vb']),nv,R,q,base,step); ib,meta=W.build_ib(dr.buf_bytes(geo['ib']),f,p)
        dr.set_geometry(i,vb,ib,meta,nv,pos=p)
    raw,vv,ph=dr.write(); raw=bytearray(CV.rename(raw,vv,DON,NAME))
    for a,b in KEYS.items():
        a=struct.pack('<Q',a); at=raw.find(a,0,vv); k=0
        while at>=0: raw[at:at+8]=struct.pack('<Q',b); k+=1; at=raw.find(a,at+8,vv)
        print('  ref',k,end='')
    open(out+'/'+NAME+suf+'.zdd','wb').write(W.loose_file(bytes(raw),vv))
    d2=W.Drawable(bytes(raw),vv)
    for i,x in enumerate(parts):
        g=d2.geometry(i); print('\n ',suf or 'base',i,g['nv'],len(g['tris']),'pos',np.abs(g['pos']-(x[0]-[0,0,1])).max().round(7),'n',(g['normal']*x[1]).sum(1).min().round(4),'uv',np.abs(g['uv0']-x[2]).max().round(5),'flip',W.count_flipped(g),end='')
    print('\n ',vv,ph,'%016x'%name64(NAME+suf))
