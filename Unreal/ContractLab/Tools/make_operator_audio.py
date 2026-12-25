"""Builds the layered operator sound set. Standard library only.

Gun attacks start from the CC0 recordings in assets/sounds (see CREDITS.md).
Bodies, tails, distant reports, cracks and impacts are synthesised here.
Output: ArtSource/Operator/Audio/*.wav, 48 kHz mono 16-bit. Deterministic.

Layers per gun:   S_<Gun>_Close_1..4   attack + body, played in the head
                  S_<Gun>_Far          low, soft report for distant fire
Shared:           S_Tail_Out/In, S_Mech_1..3, S_Crack_1..3, S_Whizz_1..3,
                  S_Impact_<surface>_1..3, S_Flesh_1..3, S_Shell_1..3, S_Dry,
                  S_Cloth_1..3, S_HitTick, S_HeadTick, S_KillTick
"""
import array,math,pathlib,random,wave
SR=48000
REPO=pathlib.Path(__file__).resolve().parents[3]
SRC=REPO/"assets/sounds"
OUT=pathlib.Path(__file__).resolve().parents[1]/"ArtSource/Operator/Audio"

def load(name,rate=1.0):
    w=wave.open(str(SRC/name));a=array.array("h",w.readframes(w.getnframes()))
    step=w.getframerate()/SR*rate;n=int(len(a)/step)-1;out=[]
    for i in range(n):
        x=i*step;j=int(x);f=x-j
        out.append((a[j]*(1-f)+a[min(j+1,len(a)-1)]*f)/32768)
    return out
def noise(n,seed):
    r=random.Random(seed);return [r.uniform(-1,1) for _ in range(n)]
def biquad(x,kind,hz,q=.707):
    w=2*math.pi*min(hz,SR*.45)/SR;c,s=math.cos(w),math.sin(w);al=s/(2*q)
    if kind=="lp":b=((1-c)/2,1-c,(1-c)/2)
    elif kind=="hp":b=((1+c)/2,-(1+c),(1+c)/2)
    else:b=(al,0,-al)
    a0=1+al;b0,b1,b2=(v/a0 for v in b);a1=-2*c/a0;a2=(1-al)/a0
    x1=x2=y1=y2=0.0;out=[]
    for v in x:
        y=b0*v+b1*x1+b2*x2-a1*y1-a2*y2
        x2,x1,y2,y1=x1,v,y1,y;out.append(y)
    return out
def decay(x,t,attack=.0008):
    return [v*min(1,i/(attack*SR))*math.exp(-i/(t*SR)) for i,v in enumerate(x)]
def mix(length,*layers):
    out=[0.0]*int(length*SR)
    for gain,delay,x in layers:
        d=int(delay*SR)
        for i,v in enumerate(x):
            if i+d>=len(out):break
            out[i+d]+=gain*v
    return out
def peak(x):return max(1e-9,max(abs(v) for v in x))
def norm(x,p=1.0):
    k=p/peak(x);return [v*k for v in x]
def drive(x,g):
    k=1/math.tanh(g);return [math.tanh(v*g)*k for v in x]
def thump(f0,f1,t,length):
    ph=0;out=[]
    for i in range(int(length*SR)):
        s=i/SR;ph+=2*math.pi*(f1+(f0-f1)*math.exp(-s/.018))/SR
        out.append(math.sin(ph)*math.exp(-s/t)*min(1,s/.0012))
    return out
def fade(x,t):
    n=min(len(x),int(t*SR))
    for i in range(n):x[-1-i]*=i/n
    return x
def save(name,x,level):
    """level is the peak, in dBFS."""
    x=fade(norm(x,10**(level/20)),.012)
    for i in range(16):x[i]*=i/16   # A hard first sample clicks.
    OUT.mkdir(parents=True,exist_ok=True)
    with wave.open(str(OUT/f"{name}.wav"),"wb") as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(SR)
        w.writeframes(array.array("h",[int(max(-1,min(1,v))*32767) for v in x]).tobytes())

def diffuse(length,seed,start,end,t,predelay):
    """Darkening noise tail: several bands, higher ones die sooner."""
    n=int(length*SR);out=[0.0]*n;bands=6
    for b in range(bands):
        hz=end*(start/end)**(b/(bands-1))
        x=decay(biquad(noise(n,seed+b),"bp",hz,.8),t*(1-.62*b/(bands-1)),.004+predelay)
        g=.9**b
        for i,v in enumerate(x):out[i]+=v*g
    return norm(out)
def echoes(x,taps,length):
    return mix(length,*[(g,d,biquad(x,"lp",hz)) for d,g,hz in taps])

GUNS={ # recording, pitch, body Hz, body decay, crack Hz, crack gain, body gain, seconds
    "Rifle":("shot_medium.wav",1.00,(168,58),.070,3300,.95,.36,.34),
    "Pistol":("shot_light.wav",1.04,(205,84),.045,2900,.80,.26,.28),
    "SMG":("shot_light.wav",1.16,(188,78),.042,3700,.95,.30,.24),
    "AK":("shot_medium.wav",.88,(152,50),.082,2500,.85,.42,.36),
    "Heavy":("shot_heavy.wav",.98,(138,46),.095,2350,.90,.48,.38),
    "LMG":("shot_heavy.wav",1.14,(160,56),.065,3000,.90,.36,.32),
    "Sniper":("shot_sniper.wav",.96,(122,38),.12,2900,1.0,.52,.42),
    "Quiet":("shot_light.wav",.74,(150,70),.035,820,.45,.30,.18),
}
def gun(name,file,pitch,body,bt,crack,cg,bg,length):
    for v in range(4):
        r=random.Random(f"{name}{v}");p=pitch*(1+r.uniform(-.022,.022))
        # Only the first report is used. Some recordings contain follow-up shots.
        raw=load(file,p)[:int(.30*SR)]
        attack=decay(biquad(norm(raw),"hp",95),.085)
        snap=decay(biquad(noise(int(.09*SR),r.random()),"bp",crack*r.uniform(.94,1.06),.6),.011,.0002)
        air=decay(biquad(noise(int(.2*SR),r.random()),"bp",crack*.38,.7),.038)
        low=thump(body[0]*r.uniform(.97,1.03),body[1],bt,length)
        x=mix(length,(1,0,attack),(cg,.0004,norm(snap)),(.62,.001,norm(air)),(bg,.0008,low))
        save(f"S_{name}_Close_{v+1}",drive(norm(x),1.9),-1.5)
    base=norm(load(file,pitch*.9)[:int(.3*SR)])
    far=mix(1.5,(1,0,biquad(biquad(decay(base,.09,.003),"lp",950),"lp",1300)),(.8,.002,thump(110,46,.12,.5)),
        (.42,.03,diffuse(1.4,77,900,150,.36,.02)))
    save(f"S_{name}_Far",far,-4)

def ring(freqs,t,length,seed):
    r=random.Random(seed);out=[0.0]*int(length*SR)
    for f,g in freqs:
        f*=r.uniform(.97,1.03);ph=r.random()*6.28;d=t*r.uniform(.7,1.2)
        for i in range(len(out)):out[i]+=g*math.sin(ph+2*math.pi*f*i/SR)*math.exp(-i/(d*SR))
    return norm(out)

def main():
    for name,args in GUNS.items():gun(name,*args)
    # Tails are shared so that a burst doesn't stack a separate reverb per gun.
    out=diffuse(1.9,11,2300,130,.42,.018)
    save("S_Tail_Out",biquad(mix(2.2,(1,0,out),(.36,.21,biquad(out,"lp",900)),(.2,.43,biquad(out,"lp",520))),"lp",3000),-7)
    ind=diffuse(.9,29,3800,190,.17,.001)
    save("S_Tail_In",biquad(mix(1.0,(1,0,ind),(.5,.017,ind),(.36,.031,biquad(ind,"lp",2400))),"lp",5200),-6)
    for v in range(3):
        r=random.Random(v+100)
        # Bolt carrier: a dry double click behind the shot.
        c1=decay(biquad(noise(int(.03*SR),v+1),"bp",4200*r.uniform(.9,1.1),1.6),.0045,.0002)
        c2=decay(biquad(noise(int(.03*SR),v+9),"bp",2900*r.uniform(.9,1.1),1.6),.006,.0002)
        save(f"S_Mech_{v+1}",mix(.14,(1,.012,norm(c1)),(.8,.052+r.uniform(-.004,.004),norm(c2)),(.12,.052,ring([(3150,1),(4870,.6)],.02,.08,v))),-8)
        # Supersonic crack, then a softer pass-by for slower or wider rounds.
        cr=decay(noise(int(.05*SR),v+20),.0032,.0001)
        save(f"S_Crack_{v+1}",mix(.24,(1,0,biquad(cr,"hp",1500)),(.3,.004,norm(decay(biquad(noise(int(.2*SR),v+25),"bp",2100,.7),.05)))),-3)
        n=int(.30*SR);w=noise(n,v+30);y=[0.0]*n;lo=bp=0.0
        for i,s in enumerate(w):
            t=i/n;hz=3600*(1-t)+900*t;f=2*math.sin(math.pi*hz/SR)
            lo+=f*bp;bp+=f*(s-lo-.35*bp);y[i]=bp*math.exp(-((t-.32)/.17)**2)
        save(f"S_Whizz_{v+1}",y,-8)
        # Impacts share a tick; material changes the debris and resonance.
        tick=norm(decay(biquad(noise(int(.03*SR),v+40),"hp",1800),.003,.0001))
        grit=norm(decay(biquad([s if random.Random(i//90+v).random()<.35 else 0 for i,s in enumerate(noise(int(.3*SR),v+45))],"bp",3100,.6),.075))
        dull=norm(decay(biquad(noise(int(.14*SR),v+50),"bp",520,.8),.024))
        save(f"S_Impact_Stone_{v+1}",mix(.36,(1,0,tick),(.45,.008,grit),(.75,0,dull)),-6)
        save(f"S_Impact_Metal_{v+1}",mix(.6,(1,0,tick),(.6,0,ring([(1240,1),(2310,.8),(3890,.6),(6120,.35)],.085,.55,v+3)),(.35,0,dull)),-7)
        save(f"S_Impact_Wood_{v+1}",mix(.3,(.6,0,tick),(1,0,thump(330*r.uniform(.9,1.1),190,.022,.16)),(.6,0,dull),(.2,.01,grit)),-6)
        save(f"S_Flesh_{v+1}",mix(.24,(1,0,thump(170*r.uniform(.9,1.1),70,.03,.2)),(.7,0,norm(decay(biquad(noise(int(.1*SR),v+60),"bp",900,.9),.018)))),-6)
        save(f"S_Shell_{v+1}",mix(.42,(1,0,ring([(4700,1),(7350,.6),(9800,.3)],.028,.2,v+6)),(.5,.105+r.uniform(-.02,.02),ring([(4900,1),(7600,.5)],.02,.15,v+7)),(.25,.18,ring([(5100,1)],.015,.1,v+8))),-12)
        c=biquad(biquad(noise(int(.2*SR),v+70),"bp",1500*r.uniform(.8,1.2),.6),"lp",3600)
        save(f"S_Cloth_{v+1}",[s*math.sin(math.pi*i/len(c))**2 for i,s in enumerate(c)],-14)
    save("S_Dry",mix(.09,(1,0,norm(decay(biquad(noise(int(.03*SR),90),"bp",3400,2),.004,.0002))),(.3,0,ring([(2100,1)],.008,.05,1))),-10)
    save("S_HitTick",mix(.08,(1,0,ring([(1850,1),(3700,.25)],.012,.07,2))),-9)
    save("S_HeadTick",mix(.22,(1,0,ring([(2650,1),(5300,.4),(7950,.2)],.045,.2,3)),(.5,0,ring([(1320,1)],.016,.1,4))),-7)
    save("S_KillTick",mix(.3,(1,0,ring([(990,1),(1980,.3)],.03,.2,5)),(.9,.065,ring([(1480,1),(2960,.3)],.06,.23,6))),-7)
    # Match cues. Each has its own pitch and rhythm, so they are never mistaken for each other.
    save("S_Ding",mix(1.3,(1,0,ring([(1568,1),(3136,.35),(4710,.15)],.32,1.1,21)),(.7,.16,ring([(2093,1),(4186,.3)],.36,1.1,22))),-5)
    save("S_Beep",mix(.12,(1,0,ring([(2200,1),(4400,.25)],.05,.1,23))),-6)
    n=int(1.9*SR);hiss=biquad(noise(n,24),"bp",3200,.5);save("S_Flare",[v*min(1,i/(.05*SR))*(.7+.3*math.sin(i/SR*41))*(1-i/n)**.6 for i,v in enumerate(hiss)],-9)
    save("S_Blast",drive(mix(3.4,(1,0,thump(92,31,.34,1.2)),(.9,0,norm(decay(biquad(noise(int(.7*SR),25),"lp",1700),.12))),(.75,.03,diffuse(3.2,26,1500,60,.85,.02)),(.3,.4,norm(decay(biquad(noise(int(1.6*SR),27),"lp",420),.5,.2)))),2.2),-1.5)
    for i in range(1,5):
        n=int(.26*SR);air=biquad(noise(n,60+i),"bp",900+i*130,1.1);save(f"S_Swing_Close_{i}",[v*math.sin(math.pi*min(1,k/n))**2 for k,v in enumerate(air)],-9)
    save("S_Swing_Far",[0.]*2000,-60)
    save("S_Flashbang",drive(mix(2.8,(1,0,thump(210,70,.05,.3)),(1,0,norm(decay(biquad(noise(int(.25*SR),41),"hp",1400),.03))),(.16,.03,ring([(3350,1),(3410,.7)],.9,2.7,42)),(.4,.02,diffuse(1.6,43,3200,150,.4,.02))),1.8),-2)
    save("S_Frag",drive(mix(2.4,(1,0,thump(120,36,.16,.8)),(1,0,norm(decay(biquad(noise(int(.4*SR),44),"lp",3600),.06))),(.6,.02,diffuse(2.2,45,2300,70,.5,.02))),2.4),-1.5)
    n=int(3.2*SR);hiss=biquad(noise(n,46),"bp",4200,.4);save("S_Smoke",[v*min(1,i/(.02*SR))*(1-i/n)**1.3 for i,v in enumerate(hiss)],-10)
    n=int(6*SR);r=random.Random(47);roar=biquad(noise(n,48),"lp",520);pops=[0.]*n
    for _ in range(70):
        at=r.randrange(int(.2*SR),n-2000);pop=decay(biquad(noise(1800,r.randrange(9999)),"bp",r.uniform(1500,3800),1.2),.006);g=r.uniform(.2,1)
        for i,v in enumerate(pop):pops[at+i]+=v*g
    save("S_Fire",mix(6,(1,0,[v*min(1,i/(.05*SR))*min(1,(n-i)/(.7*SR)) for i,v in enumerate(norm(roar))]),(.5,0,norm(pops)),(.8,0,norm(decay(biquad(noise(int(.5*SR),49),"bp",900,.6),.12)))),-6)
    save("S_Alert",mix(.75,(1,0,ring([(740,1),(1480,.3)],.13,.3,28)),(1,.17,ring([(988,1),(1976,.3)],.2,.5,29))),-7)
    save("S_Money",mix(.6,(.8,0,ring([(1319,1),(2638,.3)],.06,.2,30)),(1,.08,ring([(1760,1),(3520,.3)],.15,.4,31))),-7)
    print(len(list(OUT.glob("*.wav"))),"files in",OUT)
if __name__=="__main__":main()
