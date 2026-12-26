"""Gun sounds from real recordings: the Free Firearm Sound Library (CC0).

  python make_gun_audio.py <Prepared SFX Library> <out folder>

S_<Set>_Close_1..4: the near microphone's crack with the echo from the mid-distance one under it. S_<Set>_Far: the echo, dulled by air.
Needs numpy and soundfile. "speed" below 1 makes a gun heavier than the one recorded. Times are the shots, in seconds.
"""
import pathlib,sys
import numpy as np,soundfile as sf
SR=48000
AK=("AK-47/C_28P",(.61,3.26,6.02,9.16),"AK-47/C_34P",(5.36,9.30));AR=("AR-15/D_32P",(.70,5.64),"AR-15/D_24P",(.67,4.02));NINE=("Carl Gustav M45/G_31P",(.31,3.50,6.72),"Carl Gustav M45/G_20P",(.52,2.43));AUTO=("1911/A_42P",(.94,5.00),"1911/A_34P",(1.64,6.76))
SETS=dict(        # near file and shots, mid file and shots, speed, echo, drive, dull (Hz, for silenced)
    Pistol=("Walther PPQ/X_39P",(1.40,6.44,10.66),"Walther PPQ/X_31P",(1.08,5.24),1.,.5,2.2,0),
    Deagle=(*AUTO,.84,.5,2.8,0),Revolver=("Smith & Wesson 642/V_27P",(.80,6.22),"Smith & Wesson 642/V_22P",(.76,5.59),.86,.45,2.8,0),
    SMG=(*NINE,1.03,.45,2.2,0),UMP=(*AUTO,.97,.35,2.2,0),
    Rifle=(*AR,1.,.45,2.4,0),AK=(*AK,1.,.45,2.5,0),LMG=(*AR,.92,.5,2.8,0),
    Heavy=("SKS/U_14P",(3.58,6.75,10.21,13.29),"Mosin Nagant/M_26P",(1.30,),.93,.5,2.7,0),
    Sniper=("Tikka/W_29P",(.58,5.66),"Tikka/W_24P",(.86,5.49),.97,.6,2.8,0),
    Quiet=(*NINE,.95,.10,1.4,2300))   # No silenced gun was recorded. This one is a 9 mm with its crack taken away.
def cut(lib,file,at,length,speed):
    info=sf.info(str(lib/(file+".wav")));r=info.samplerate;x,_=sf.read(str(lib/(file+".wav")),start=max(0,int((at-.05)*r)),frames=int((length*speed+.12)*r),dtype="float32");x=x.mean(1) if x.ndim>1 else x
    f=np.abs(x);k=int(np.argmax(f>.25*f[:int(.15*r)].max()));x=x[max(0,k-int(.0015*r)):]          # Start right on the crack.
    X=np.fft.rfft(x);X[np.fft.rfftfreq(len(x),1/r)>21000*min(1,1/speed)]=0;x=np.fft.irfft(X,len(x));y=np.interp(np.arange(int(length*SR))*r/SR*speed,np.arange(len(x)),x,right=0.);return y/np.abs(y).max()
def shelf(x,hz,order=2,high=False):f=np.fft.rfftfreq(len(x),1/SR);g=1/np.sqrt(1+(f/hz)**(2*order));return np.fft.irfft(np.fft.rfft(x)*(np.sqrt(np.maximum(0,1-g*g)) if high else g),len(x))
def finish(x,level,fade):
    n=int(fade*SR);x=x-x.mean();x[-n:]*=np.linspace(1,0,n)**2;a=int(.0004*SR);x[:a]*=np.linspace(0,1,a);return x/np.abs(x).max()*10**(level/20)
def build(lib,out):
    lib,out=pathlib.Path(lib),pathlib.Path(out);out.mkdir(parents=True,exist_ok=True);rng=np.random.default_rng(5)
    for name,(near,shots,mid,echoes,speed,echo,drive,dull) in SETS.items():
        for v in range(4):
            s=speed*(1+rng.uniform(-.012,.012));a=cut(lib,near,shots[v%len(shots)],1.1,s);b=cut(lib,mid,echoes[v%len(echoes)],1.1,s);t=np.arange(len(b))/SR
            x=np.tanh(shelf(a,38,high=True)*drive)/np.tanh(drive)+echo*b*np.clip(t/.03,.25,1)*np.exp(-t/.45)
            if dull:x=shelf(x,dull,1.5)*np.exp(-t/.09)
            sf.write(str(out/f"S_{name}_Close_{v+1}.wav"),finish(x,-1.5 if not dull else -4,.35),SR,subtype="PCM_16")
        b=cut(lib,mid,echoes[0],1.9,speed*.97);sf.write(str(out/f"S_{name}_Far.wav"),finish(shelf(np.tanh(b*2.2),1500,1),-4,.8),SR,subtype="PCM_16")
if __name__=="__main__":build(*sys.argv[1:3])
