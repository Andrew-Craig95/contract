"""Lift cues, synthesised. Needs numpy. Output: ArtSource/Operator/Lifts/*.wav, 48 kHz mono 16-bit. Deterministic.

Each state has its own rhythm and pitch, so none depends on stereo or on seeing the lift:
Call rises in two notes, Board beeps evenly, Close sweeps down with a fast beat, Seal is one heavy clunk, Depart climbs away.
"""
import pathlib,wave
import numpy as np
SR=48000;OUT=pathlib.Path(__file__).resolve().parents[1]/"ArtSource/Operator/Lifts";R=np.random.default_rng(617)
def t(s):return np.arange(int(s*SR))/SR
def env(x,a,d):return np.minimum(1,x/a)*np.exp(-np.maximum(0,x-a)/d)
def band(s,lo,hi):
    f=np.fft.rfft(R.standard_normal(int(s*SR)));h=np.fft.rfftfreq(int(s*SR),1/SR);f*=np.exp(-(np.log(np.maximum(h,1)/np.sqrt(lo*hi))/np.log(hi/lo)*2)**2)
    x=np.fft.irfft(f,int(s*SR));return x/np.abs(x).max()
def bell(hz,s,d):x=t(s);return sum(g*np.sin(2*np.pi*hz*k*x)*env(x,.004,d/k**.7) for k,g in((1,1),(2.01,.35),(3.02,.16),(5.4,.06)))
def put(out,at,x,g=1):i=int(at*SR);n=min(len(x),len(out)-i);out[i:i+n]+=g*x[:n]
def sweep(a,b,s):x=t(s);return np.sin(2*np.pi*np.cumsum(a*(b/a)**(x/s))/SR)
def clunk(hz,s=.5):x=t(s);return np.sin(2*np.pi*np.cumsum(hz*(1+1.6*np.exp(-x/.02)))/SR)*env(x,.002,.12)+.5*band(s,900,3800)*env(x,.001,.025)
def save(name,x,p=.85):
    n=int(.015*SR);x[-n:]*=np.linspace(1,0,n);x=np.tanh(1.3*x/np.abs(x).max());x*=p/np.abs(x).max()
    w=wave.open(str(OUT/(name+".wav")),"wb");w.setnchannels(1);w.setsampwidth(2);w.setframerate(SR);w.writeframes((x*32767).astype("<i2").tobytes());w.close();print(name,f"{len(x)/SR:.2f} s")
OUT.mkdir(parents=True,exist_ok=True)
o=np.zeros(int(1.5*SR));put(o,0,bell(587,1.4,.42));put(o,.19,bell(880,1.2,.5));put(o,0,band(.45,500,2600)*env(t(.45),.05,.13),.35);save("S_Lift_Call",o)
o=np.zeros(int(.12*SR));put(o,0,bell(1175,.12,.035));save("S_Lift_Board",o,.6)
o=np.zeros(int(.72*SR));x=t(.7);put(o,0,(band(.7,90,420)+.35*band(.7,1200,4200))*(.35+.65*x/.7),.8)
for i in range(6):put(o,i*.115,bell(880-45*i,.1,.03),.75)
save("S_Lift_Close",o)
o=np.zeros(int(.8*SR));put(o,0,clunk(62));put(o,.055,clunk(95,.4),.5);put(o,.1,band(.65,2200,8000)*env(t(.65),.03,.16),.3);save("S_Lift_Seal",o,.95)
o=np.zeros(int(1.8*SR));x=t(1.75);put(o,0,sweep(70,420,1.75)*np.minimum(1,x/.25)*np.exp(-x/.9));put(o,0,sweep(141,845,1.75)*np.minimum(1,x/.3)*np.exp(-x/.7),.4);put(o,0,band(1.75,250,2400)*np.minimum(1,x/.4)*np.exp(-x/.6),.4);save("S_Lift_Depart",o)
o=np.zeros(int(.34*SR))
for a in(0,.15):put(o,a,np.sign(np.sin(2*np.pi*196*t(.11)))*env(t(.11),.004,.07)*.5+bell(185,.11,.06))
save("S_Lift_Refuse",o,.6)
