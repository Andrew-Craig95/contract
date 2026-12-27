"""Generate the tactical plan from real collision footprints. No image dependencies."""
from pathlib import Path
from cala import cala, GATES, SITES


def plan():
    out=[]
    emit=out.append
    emit('<svg xmlns="http://www.w3.org/2000/svg" width="1110" height="1540" viewBox="0 0 1110 1540">')
    emit('<defs><pattern id="grid" width="125" height="125" patternUnits="userSpaceOnUse"><path d="M125 0H0V125" fill="none" stroke="#739595" stroke-opacity=".32" stroke-width="1.5"/></pattern></defs>')
    def rect(x,y,w,h,color,stroke='none',sw=0):
        emit(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" fill="{color}" stroke="{stroke}" stroke-width="{sw}"/>')
    def text(x,y,value,size,col,align="middle",spacing=1.3):
        emit(f'<text x="{x:.2f}" y="{y:.2f}" font-family="DejaVu Sans, sans-serif" font-size="{size}" font-weight="bold" text-anchor="{align}" fill="{col}" letter-spacing="{spacing}">{value}</text>')
    def pin(x,y):
        return 555+y/8,773-x/8
    ink,land,building,case,high,teal="#0a1a21","#e4e4d7","#223b45","#778d91","#c49c6b","#27a59e"
    white,muted,saffron="#f3f5e9","#92afb5","#ffb260"
    rect(0,0,1110,1540,ink)
    rect(67,38,13,79,saffron)
    text(102,69,"CONTRACT    /    5v5",20,muted,"start",3)
    text(100,123,"CALA",53,white,"start",4)
    text(1042,74,"BREACH    +    CONTROL",19,white,"end",2.4)
    text(1042,112,"PORT DISTRICT    /    98 × 78 M",16,muted,"end",2)
    rect(67.5,160.5,975,1225,land)
    rect(67.5,160.5,975,1225,"url(#grid)")
    blocks,spawns,*_=cala()
    for item in blocks:
        x,y,z=item['at']
        w,d,h=item['size']
        if z-h/2>0 or h<6 or z<0 or abs(x)>4900 or abs(y)>3900:continue
        px,py=pin(x,y)
        stairs="step" in item["name"].lower() or item["name"] in ("Lookout","Gallery","Choir walk","Quay balcony")
        color=high if stairs else building if h>310 else case
        rect(px-d/16,py-w/16,d/8,w/8,color,ink if not stairs else land,1.35)
    for x,y,axis,w,*_ in GATES:
        px,py=pin(x,y)
        dx,dy=(0,w/8) if axis else (w/8,0)
        emit(f'<path d="M{px-dx/2} {py-dy/2}l{dx} {dy}" stroke="{teal}" stroke-width="7" stroke-dasharray="8 4"/>')
    for start in spawns:
        px,py=pin(*start["at"][:2])
        d=1 if start["name"]=="Blue" else -1
        emit(f'<path d="M{px} {py-d*10}l9 {17*d} -9 {-4*d} -9 {4*d}Z" fill="{"#166d8b" if d==1 else "#c55023"}"/>')
    for i,(x,y,_),r in SITES:
        px,py=pin(x,y)
        emit(f'<circle cx="{px}" cy="{py}" r="{r/8}" fill="{"#cb482b" if i==0 else "#176887"}" stroke="{ink}" stroke-width="3"/>')
        text(px,py+13,"AB"[i],36,white)
    for x,y,name in [
        (4620,0,"DEFENCE"),(3680,-1070,"FORT"),(3130,-3210,"QUAY"),(3070,3310,"MARKET"),
        (635,-3520,"CRANE"),(-1090,-3360,"LONG"),(2050,-1200,"LOFT"),(1840,1215,"CAFE"),
        (540,-1290,"SHORT"),(1470,-413,"CLOCK"),(25,-166,"MID"),(218,595,"KIOSK"),
        (-900,-36,"WELL"),(-805,1705,"FISH STALL"),(-822,2830,"BAKERY"),
        (-2440,-1460,"CUSTOMS"),(-2750,1500,"POST OFFICE"),(-1890,1630,"CHOIR"),
        (-3735,-2980,"STEPS"),(-3750,0,"FERRY"),(-4630,0,"ATTACK")
    ]:
        px,py=pin(x,y)
        dark=name in ("QUAY","MARKET","CRANE","CLOCK","CUSTOMS","LOFT","CAFE","FISH STALL","POST OFFICE","FERRY","KIOSK")
        small=name in ("WELL","FERRY","CLOCK","KIOSK","SHORT","CHOIR","CRANE","BAKERY")
        text(px,py+6,name,15 if small else 18,white if dark else ink,spacing=.6 if small else 1.5)
    rect(67,1423,26,19,land)
    text(108,1439,"FLOOR",16,white,"start")
    rect(254,1423,26,19,case)
    text(295,1439,"COVER",16,white,"start")
    rect(443,1423,26,19,high)
    text(484,1439,"RAISED",16,white,"start")
    rect(651,1429,26,7,teal)
    text(692,1439,"ARCH",16,white,"start")
    rect(862,1423,26,19,building,muted,1)
    text(903,1439,"BUILDING",16,white,"start")
    text(67,1504,"ATTACKERS FACE UP   /   DEFENDERS FACE DOWN",16,muted,"start")
    rect(837,1491,125,4,white)
    rect(837,1487,2,12,white)
    rect(960,1487,2,12,white)
    text(1043,1501,"10 M",17,white,"end")
    return '\n'.join(out+['</svg>'])

if __name__=="__main__":
    (Path(__file__).resolve().parents[1]/"Cala.svg").write_text(plan(),encoding="utf8")
