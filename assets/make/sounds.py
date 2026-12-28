import wave,subprocess,numpy as np,os
from scipy.signal import resample_poly,butter,sosfilt
R=48000
def rd(f):
    p=subprocess.run(['ffmpeg','-v','error','-i',f,'-ac','1','-ar',str(R),'-f','f32le','-'],stdout=subprocess.PIPE)
    return np.frombuffer(p.stdout,np.float32).astype(float)
def cut(x,a,b,i=.004,o=.03):
    y=x[int(a*R):int(b*R)].copy();n=int(i*R);m=int(o*R)
    y[:n]*=np.linspace(0,1,n);y[-m:]*=np.cos(np.linspace(0,np.pi/2,m))**2;return y
def db(x,peak=None,rms=None):
    if rms is not None:
        e=np.sqrt((x**2).mean());x=x*10**(rms/20)/e
        a=abs(x).max()
        if a>.95:x=np.tanh(x/a*1.6)/np.tanh(1.6)*.95
        return x
    return x*10**(peak/20)/abs(x).max()
def hp(x,f):return sosfilt(butter(2,f,'high',fs=R,output='sos'),x)
def lp(x,f):return sosfilt(butter(2,f,'low',fs=R,output='sos'),x)
def mix(*p):
    n=max(int(t*R)+len(x) for x,t in p);y=np.zeros(n)
    for x,t in p:
        k=int(t*R);y[k:k+len(x)]+=x
    return y
S='snd/'
e=rd(S+'eL3GndYhMAg.wav');v=rd(S+'dm/htdemucs/eohv/vocals.wav');a=rd(S+'oLVy9iEJsQ8.wav')
w1=rd('wind/singlewind1.wav');w2=rd('wind/singlewind2.wav');w3=rd('wind/singlewind3.wav');mw=rd('wind/multiwind1.wav')
o={}
bw=cut(e,3.335,5.05,.002,.25)
hit=bw.copy();k=int(.8*R);hit[k:]*=np.linspace(1,0,len(hit)-k)**1.3
o['hit']=db(hit,-1)
o['tick']=db(cut(e,5.395,5.79,.001,.08),-3)
o['tock']=db(cut(e,5.795,6.28,.001,.1),-3)
# crown comes from crown.py
# back: the same stop the other way round, getting louder
r=bw[::-1].copy();r*=np.linspace(.15,1,len(r))**1.5
o['wind']=db(r[-int(1.1*R):]*np.r_[np.linspace(0,1,int(.2*R)),np.ones(int(1.1*R)-int(.2*R))],-5)
o['rush']=db(r[-int(.62*R):]*np.r_[np.linspace(0,1,int(.1*R)),np.ones(int(.62*R)-int(.1*R))],-4)
o['arrive']=db(mix((bw[:int(.9*R)]*np.linspace(1,0,int(.9*R))**1.5*.8,0),(cut(e,5.795,6.28,.001,.1)*1.1,0)),-1)
o['dull']=db(lp(mix((w1,0),(w2,.12)),2500),-9)
o['name']=db(hp(cut(v,.60,3.38,.01,.08),70),rms=-17)
o['regard']=db(hp(cut(v,4.47,6.68,.01,.08),70),rms=-17)
o['thanks']=db(hp(cut(a,44.3,45.75,.01,.06),60),rms=-17)
os.makedirs('out',exist_ok=True)
for k,x in o.items():
    with wave.open(f'out/{k}.wav','wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(R);w.writeframes((np.clip(x,-1,1)*32767).astype('<i2').tobytes())
    n=len(x)//24
    print('%-8s %.2fs'%(k,len(x)/R),' '.join('%d'%(20*np.log10(np.sqrt((x[i*n:i*n+n]**2).mean())+1e-9)) for i in range(24)))
