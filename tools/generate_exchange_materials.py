"""Original seamless architectural PBR maps for Contract's Exchange.
No downloaded inputs; fixed seeds and periodic filters. Requires numpy/scipy/Pillow.
"""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image

OUT=Path(__file__).resolve().parents[1]/"assets/textures/exchange"
OUT.mkdir(exist_ok=True)
N=512

def normalized(x):
    return (x-x.mean())/(x.std()+1e-6)

def texture(name, seed, base, rough, coarse, fine, fleck, brush=False):
    rng=np.random.default_rng(seed)
    noise=rng.normal(size=(N,N))
    broad=normalized(gaussian_filter(noise,36,mode="wrap"))
    aggregate=normalized(gaussian_filter(rng.normal(size=(N,N)),3.6,mode="wrap"))
    grain=normalized(gaussian_filter(rng.normal(size=(N,N)),.65,mode="wrap"))
    pits=np.maximum(0,-grain-1.45)**1.4
    if brush:
        grain=normalized(gaussian_filter(noise,(1.1,22),mode="wrap"))
        pits=np.maximum(0,-grain-1.85)*.5
    variation=coarse*broad+fine*aggregate+fleck*grain-pits*1.2
    rgb=np.clip(np.array(base)[None,None,:]+variation[:,:,None],0,255)
    Image.fromarray(rgb.astype(np.uint8),"RGB").save(OUT/(name+"_diff.jpg"),quality=87,optimize=True)
    # Height derivatives in x/y create an original tangent-space normal map.
    h=.07*aggregate+.03*grain-.06*pits
    dx=(np.roll(h,-1,axis=1)-np.roll(h,1,axis=1))*.5
    dy=(np.roll(h,-1,axis=0)-np.roll(h,1,axis=0))*.5
    normal=np.stack([-dx,dy,np.ones_like(dx)],axis=-1)
    normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
    Image.fromarray(((normal*.5+.5)*255).astype(np.uint8),"RGB").save(OUT/(name+"_nor.jpg"),quality=90,optimize=True)
    rm=np.clip(rough+2.8*aggregate+1.8*grain,0,255).astype(np.uint8)
    Image.fromarray(rm,"L").save(OUT/(name+"_rough.jpg"),quality=83,optimize=True)

texture("honed_stone",19,(199,195,181),184,3.1,2.5,1.7)
texture("cast_concrete",27,(184,187,185),211,4.0,2.8,2.3)
texture("satin_steel",42,(153,160,164),125,2.2,1.8,2.0,True)
texture("terrazzo",68,(173,177,174),177,2.6,3.1,3.1)
