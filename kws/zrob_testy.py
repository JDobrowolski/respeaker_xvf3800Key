import sys,glob,os,numpy as np,soundfile as sf,librosa
S=sys.argv[1]; K='E:/Projects/C/jacTcc/Clode/respeaker_xvf3800Key/kws/dataset/keyword/'
def ld(f):
    x,r=sf.read(f,dtype='float32'); return librosa.resample(x,orig_sr=r,target_sr=16000) if r!=16000 else x
def ext(x):
    z=x*32768;n=len(z)//320;e=10*np.log10((z[:n*320].reshape(n,320)**2).mean(1)+1);i=np.where(e>max(e.max()-25,30))[0];return i[0]*320,(i[-1]+1)*320
P=[]; skip=[]
for f in sorted(glob.glob(K+'*.wav')):
    x=ld(f);a,b=ext(x)
    if b-a>int(.95*15840): skip.append(os.path.basename(f)); continue
    P.append((os.path.basename(f),x,a,b))
print('przyjete',len(P),'pominiete',skip)
val=[p for i,p in enumerate(P) if i%7==3]; print('walidacja',[p[0] for p in val])
rng=np.random.default_rng(1)
def stream(L,name):
    o=[];t=0
    for n,x,a,b in L:
        g=10**(-22/20)/np.sqrt((x[a:b]**2).mean()); s=np.concatenate([np.zeros(32000,'f'),x*g,np.zeros(24000,'f')]); o.append(s)
        print(name,f'{(t+32000+a)/16000:.2f}',n); t+=len(s)
    y=np.concatenate(o); y+=rng.normal(0,10**(-50/20),len(y)); sf.write(S+'/'+name+'.wav',np.clip(y,-1,1),16000,subtype='PCM_16')
stream([p for p in val if p[0].startswith('punapu')],'t_prawdziwe')
L=[]
for f in sorted(glob.glob(K+'*.neg')):
    x,_=sf.read(open(f,'rb'),dtype='float32'); L.append((os.path.basename(f),x,*ext(x)))
stream(L[::3],'t_neg')
