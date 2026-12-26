# Draws art/panel.jpg:  python3 panel.py   (needs numpy, Pillow and google-chrome; the logo comes from the brand kit)
# A horn loudspeaker over the rooftops: the wave it sends out doubles on its way across the sky.
from engrave import *
import math,random,tempfile
K='/mnt/project-files/brand/umberfield-kit/png/umberfield-logo-on-light.png'
INK,CR,SAL,BRICK='#1f2024','#e9e2cb','#d49a80','#b5553c'
W,H=860,600; x0,y0,w0,h0=24,62,812,190
t=lambda v,a=0,s=0:f'rgb({v},{int(a/180*255)},{s})'
def grad(i,a,b,ang,s=0,d='x1="0" y1="0" x2="0" y2="1"'): return f'<linearGradient id="{i}" {d}><stop offset="0" stop-color="{t(a,ang,s)}"/><stop offset="1" stop-color="{t(b,ang,s)}"/></linearGradient>'
BK='stroke="rgb(0,0,0)" stroke-linejoin="round" stroke-linecap="round"'
def scene():
    random.seed(11); o=[]
    o.append(f'<rect width="{w0}" height="{h0}" fill="url(#sky)"/>')
    # the moon, behind where the wave doubles
    o.append(f'<circle cx="560" cy="84" r="58" fill="{t(255,0,128)}" {BK} stroke-width="2"/>')
    # sound: arcs leaving the horn
    for i in range(5):
        r=40+i*26; a=.62; ox,oy=196,84
        o.append(f'<path d="M{ox+r*math.cos(a):.1f},{oy-r*math.sin(a):.1f} A{r},{r} 0 0 1 {ox+r*math.cos(a):.1f},{oy+r*math.sin(a):.1f}" fill="none" stroke="{t(255,0,0)}" stroke-width="{5.5-i*.8:.1f}" stroke-linecap="round"/>')
    # the wave: one hump at a time, then two where there was one
    pts=[]
    for k in range(0,1001):
        u=k/1000; x=330+u*470; f=1/(1+math.exp(-(u-.47)*16)); amp=30-6*f
        a=2*math.pi*u*4.0; y=84-amp*((1-f)*math.sin(a)+f*(2*abs(math.sin(a))-1)); pts.append(f'{x:.1f},{y:.1f}')
    w='M'+' L'.join(pts)
    o.append(f'<path d="{w}" fill="none" {BK} stroke-width="13"/><path d="{w}" fill="none" stroke="{t(255,0,0)}" stroke-width="7.5" stroke-linejoin="round" stroke-linecap="round"/>')
    # rooftops
    x=-10; far=[]
    while x<830:
        b=random.randint(34,66); h=random.randint(26,48); far.append(f'<rect x="{x}" y="{190-h}" width="{b}" height="{h+4}" fill="{t(120,90)}" {BK} stroke-width="1.8"/>'); x+=b
    o+=far
    x=250
    while x<830:
        b=random.randint(46,84); h=random.randint(14,30); y=190-h
        o.append(f'<rect x="{x}" y="{y}" width="{b}" height="{h+4}" fill="{t(20)}"/>')
        k=random.choice('tcpn')
        if k=='t': cx=x+b/2; o.append(f'<path d="M{cx-9},{y} V{y-11} H{cx+9} V{y} M{cx-11},{y-11} L{cx},{y-20} L{cx+11},{y-11}Z" fill="{t(20)}" {BK} stroke-width="2"/>')
        if k=='c': o.append(f'<rect x="{x+9}" y="{y-10}" width="8" height="12" fill="{t(20)}"/>')
        if k=='p': o.append(f'<path d="M{x+b-14},{y} v-20 m-6,4 h12" fill="none" {BK} stroke-width="1.8"/>')
        for wx in range(x+8,x+b-8,11):
            if random.random()<.6: o.append(f'<rect x="{wx}" y="{y+7}" width="5" height="7" fill="{t(255,0,128)}"/>')
        x+=b+3
    # our roof, the stand and the horn
    o.append(f'<path d="M-5,166 H252 V200 H-5Z" fill="{t(215,0,255)}" {BK} stroke-width="3"/><path d="M-5,176 H252" {BK} stroke-width="1.4"/>')
    for i in range(0,260,22): o.append(f'<path d="M{i},176 v14" {BK} stroke-width="1.3"/>')
    o.append(f'<path d="M74,164 L92,104 H112 L130,164Z" fill="{t(150,0)}" {BK} stroke-width="3.4"/><path d="M80,146 H124 M86,126 H118" {BK} stroke-width="2.6"/>')
    o.append(f'<rect x="28" y="62" width="30" height="44" rx="4" fill="{t(40)}" {BK} stroke-width="3"/><path d="M34,72 h18 M34,80 h18 M34,88 h18 M34,96 h18" stroke="{t(255,0,128)}" stroke-width="2.4"/>')
    o.append(f'<path d="M58,70 L98,66 C130,58 158,38 186,14 C200,50 200,118 186,154 C158,130 130,110 98,102 L58,98Z" fill="url(#horn)" {BK} stroke-width="4"/>')
    o.append(f'<ellipse cx="186" cy="84" rx="17" ry="70" fill="{t(235,90,255)}" {BK} stroke-width="5"/><ellipse cx="184" cy="84" rx="6" ry="26" fill="{t(30)}"/>')
    # stars
    for sx,sy,sc in [(262,26,.9),(300,58,.5),(352,22,.7),(440,24,.6),(486,40,.5),(648,22,.8),(700,34,.5),(752,18,.9),(786,46,.5),(24,30,.7),(110,28,.8)]:
        o.append(f'<path transform="translate({sx},{sy}) scale({sc})" d="M0,-7 L1.5,-1.5 L7,0 L1.5,1.5 L0,7 L-1.5,1.5 L-7,0 L-1.5,-1.5Z" fill="{t(255)}"/>')
    n=20; fr=f'M{n},2 H{w0-n} L{w0-2},{n} V{h0-n} L{w0-n},{h0-2} H{n} L2,{h0-n} V{n}Z'
    return f'''<svg width="{w0}" height="{h0}" xmlns="http://www.w3.org/2000/svg"><defs>{grad('sky',38,170,0)}{grad('horn',252,120,8)}<clipPath id="c"><path d="{fr}"/></clipPath></defs><rect width="{w0}" height="{h0}" fill="rgb(255,255,0)"/><g clip-path="url(#c)">{''.join(o)}</g><path d="{fr}" fill="none" {BK} stroke-width="3.4"/></svg>'''
def panel():
    stripes=''.join(f'<path d="M{x},0 V{H}" stroke="#a96a52" stroke-width="{.5+.35*((x*7)%5)/4:.2f}" opacity=".32"/>' for x in range(3,W,5))
    svg=f'''<svg width="{W}" height="{H}" xmlns="http://www.w3.org/2000/svg"><defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#dca58b"/><stop offset="1" stop-color="#c98d73"/></linearGradient></defs>
    <rect width="{W}" height="{H}" fill="url(#g)"/>{stripes}
    <rect x="7" y="7" width="{W-14}" height="{H-14}" fill="none" stroke="{INK}" stroke-width="2.2"/><rect x="12" y="12" width="{W-24}" height="{H-24}" fill="none" stroke="{INK}" stroke-width=".9"/>
    <rect x="24" y="264" width="812" height="56" fill="{CR}" stroke="{INK}" stroke-width="2.4"/><rect x="28.5" y="268.5" width="803" height="47" fill="none" stroke="{INK}" stroke-width=".8"/>
    <path d="M24,506 H836" stroke="{INK}" stroke-width="1.6"/><path d="M24,510 H836" stroke="{INK}" stroke-width=".7"/>
    <image x="688" y="534" width="146" height="{146*400/1720:.1f}" href="{uri(K)}"/></svg>'''
    d=tempfile.mkdtemp()+'/'
    base=np.asarray(shoot(svg,W,H,2,d+'b.png').convert('RGB')).astype('f4').copy()
    paste(base,x0,y0,2,engrave(scene(),w0,h0,d+'s',pitch=2.7),CR,SAL,BRICK,INK)
    base+=(noise(H*2,W*2,3,1.6)+noise(H*2,W*2,90,1.8))[...,None]
    Image.fromarray(base.clip(0,255).astype('u1')).save(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','panel.jpg'),quality=90,subsampling=0)
panel()
