"""Render the Drench rotary controls with an orthographic analytic ray tracer.

Requires Pillow. Run python3 render_knob_assets.py OUTPUT_DIRECTORY.
The geometry is a lathed, beveled metal control with a knurled skirt.
"""
import math
import random
import sys
from pathlib import Path
from PIL import Image, ImageFilter

SIZE = 448
OUT = 256
TILT = math.radians(29)
sn, cs = math.sin(TILT), math.cos(TILT)
view = (0, -sn, cs)
up = (0, cs, sn)
# radius, height, material of the segment leading to the next point
profile = [
    (.86, .025, 'base'), (.89, .045, 'base'), (.89, .070, 'base'),
    (.85, .085, 'side'), (.82, .11, 'knurl'), (.82, .39, 'knurl'),
    (.80, .425, 'edge'), (.76, .45, 'rim'), (.69, .45, 'rim'),
    (.675, .465, 'capedge'), (.66, .52, 'capedge'),
    (.63, .545, 'face')
]
palettes = {
    'graphite': (0.105, 0.12, 0.135),
    'silver': (.53, .56, .59),
    'brass': (.58, .34, .105),
    'blue': (.055, .22, .48),
    'teal': (.025, .32, .30),
    'red': (.40, .055, .035),
    'ivory': (.63, .58, .43),
}
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def unit(a):
    l=math.sqrt(dot(a,a)) or 1
    return tuple(x/l for x in a)
lights = [(unit((-.55,.60,1.0)), (1.0,.93,.83), 2.1),
          (unit((.75,.25,.75)), (.72,.84,1.0), 1.25),
          (unit((-.25,-.8,.50)), (.78,.85,1.0), .55)]
half_lights=[(unit(tuple(d[i]+view[i] for i in range(3))),c,p) for d,c,p in lights]
def hit(x, y):
    # Rays start on an orthographic image plane, above the cap center.
    y += .545 * sn
    o=(x, y*cs-3*sn, y*sn+3*cs)
    d=(0,sn,-cs)
    best=100
    data=None
    for (r0,z0,mat),(r1,z1,_) in zip(profile,profile[1:]):
        if abs(z1-z0)<1e-9:
            t=(z0-o[2])/d[2]
            px,py=o[0],o[1]+t*d[1]
            if 0<t<best and min(r0,r1)<=math.hypot(px,py)<=max(r0,r1):
                best=t; data=(mat,(0,0,1),px,py,z0)
            continue
        a=(r1-r0)/(z1-z0); b=r0-a*z0
        # (ox+t dx)^2 + (oy+t dy)^2 = (a(oz+t dz)+b)^2
        q=a*o[2]+b; v=a*d[2]
        A=d[1]*d[1]-v*v
        B=2*(o[1]*d[1]-q*v)
        C=o[0]*o[0]+o[1]*o[1]-q*q
        disc=B*B-4*A*C
        if disc<0 or abs(A)<1e-9: continue
        root=math.sqrt(disc)
        for t in ((-B-root)/(2*A),(-B+root)/(2*A)):
            if not 0<t<best: continue
            z=o[2]+t*d[2]
            if z0-1e-6 <= z <= z1+1e-6:
                px,py=o[0],o[1]+t*d[1]
                r=math.hypot(px,py) or 1
                nx,ny=px/r,py/r
                if mat=='knurl':
                    ang=math.atan2(py,px)
                    # Fine milled flutes perturb the side normal.
                    groove=math.sin(64*ang)
                    nx,ny=unit((nx-.42*groove*ny,ny+.42*groove*nx))
                n=unit((nx,ny,-a))
                best=t; data=(mat,n,px,py,z)
    t=(.545-o[2])/d[2]
    px,py=o[0],o[1]+t*d[1]
    if 0<t<best and px*px+py*py <= .63**2:
        data=('face',(0,0,1),px,py,.545)
    return data

def shade(data, palette, noise):
    mat,n,x,y,z=data
    r=math.hypot(x,y)
    if mat=='face' or mat=='capedge':
        base=palette
        rough= .31 if mat=='face' else .23
        # Concentric lathe marks and very fine directional brushing.
        grain=1 + .022*math.sin(r*290) + .013*math.sin((x*.93+y*.17)*410) + noise*.035
    elif mat in ('edge','rim'):
        base=(.21,.23,.25); rough=.24; grain=1+noise*.045
    elif mat=='base':
        base=(.045,.05,.06); rough=.34; grain=1+noise*.06
    else:
        base=(.065,.075,.088); rough=.38; grain=1+noise*.08
    ambient=.24
    rgb=[base[i]*ambient for i in range(3)]
    metal= .62 if mat in ('face','capedge','rim','edge') else .25
    for (direction,col,power),(half,_,_) in zip(lights,half_lights):
        diffuse=max(0,dot(n,direction))
        nh=max(0,dot(n,half))
        # Broad studio reflection with a tighter polished highlight.
        spec=(nh**(2/(rough*rough)-2)) * (0.22+metal*.7)
        broad=nh**12*.035
        for i in range(3):
            rgb[i] += power*col[i]*(base[i]*diffuse*(1-metal*.45)*.52 + spec*(base[i]*metal+.045) + broad)
    if mat=='face':
        # A large studio strip reflected across the machined face.
        u=x*.76+y*.55
        reflection= .58 + .62*math.exp(-((u+.24)/.34)**2) + .12*(y+.63)
        rgb=[v*reflection for v in rgb]
        grain*=1 + .055*math.exp(-((u+.22)/.07)**2)
    if mat=='knurl':
        ao=.72+.28*min(1,max(0,(z-.11)/.08))
    else: ao=1
    # Filmic compression and sRGB encoding.
    return tuple(int(255*min(1,max(0,(1-math.exp(-v*grain*ao*1.35)))**(1/2.2))) for v in rgb)

def main():
    dest=Path(sys.argv[1]); dest.mkdir(parents=True,exist_ok=True)
    # Soft contact shadow on a transparent studio floor.
    shadow=Image.new('L',(SIZE,SIZE),0)
    from PIL import ImageDraw
    draw=ImageDraw.Draw(shadow)
    def xy(x,y): return ((x/2.5+.5)*SIZE, (.5-y/2.5)*SIZE)
    l,t=xy(-.94,.21);r,b=xy(1.01,-.88)
    draw.ellipse((l,t,r,b),fill=160)
    shadow=shadow.filter(ImageFilter.GaussianBlur(SIZE*.025))
    images={k:Image.new('RGBA',(SIZE,SIZE),(0,0,0,0)) for k in palettes}
    for im in images.values(): im.putalpha(shadow)
    pixels={k:im.load() for k,im in images.items()}
    rng=random.Random(71)
    for j in range(SIZE):
        y=(.5-(j+.5)/SIZE)*2.5
        for i in range(SIZE):
            x=((i+.5)/SIZE-.5)*2.5
            data=hit(x,y)
            if data:
                noise=rng.random()*2-1
                for name,pal in palettes.items():
                    pixels[name][i,j]=(*shade(data,pal,noise),255)
    for name,im in images.items():
        im.resize((OUT,OUT),Image.Resampling.LANCZOS).save(dest/(name+'.png'),optimize=True)
if __name__=='__main__': main()
