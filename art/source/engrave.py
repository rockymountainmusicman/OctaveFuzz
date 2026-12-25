# Tone drawing (SVG) -> engraving. Red: tone (0 ink .. 255 paper). Green: hatch angle (0..255 = 0..180 deg). Blue: spot colour (0 none, 128 A, 255 B).
import numpy as np, subprocess, os
from PIL import Image, ImageFilter
rng=np.random.default_rng(7)
def shoot(svg,w,h,scale,out,bg='ffffffff'):
    html=out+'.html'; open(html,'w').write(f'<html><body style="margin:0">{svg}</body></html>')
    subprocess.run(['google-chrome','--headless=new','--no-sandbox','--disable-gpu','--hide-scrollbars',f'--force-device-scale-factor={scale}',f'--window-size={w},{h}',f'--default-background-color={bg}',f'--screenshot={out}','file://'+os.path.abspath(html)],check=True,capture_output=True)
    return Image.open(out)
def noise(h,w,cell,amp):
    a=rng.normal(size=(h//cell+3,w//cell+3)).astype('f4')
    im=Image.fromarray(a).resize((w+2*cell,h+2*cell),Image.BICUBIC); return np.asarray(im)[cell:cell+h,cell:cell+w]*amp
def engrave(svg,w,h,out,pitch=3.4,scale=2,ss=2):
    im=shoot(svg,w,h,scale*ss,out+'.tone.png').convert('RGB'); a=np.asarray(im).astype('f4'); H,W=a.shape[:2]
    tone=a[...,0]/255; ang=a[...,1]/255*np.pi; p=pitch*scale*ss
    solid=1-((a[...,1]>245)&(a[...,0]>245)).astype('f4'); ang=np.where(solid>0,ang,0)
    y,x=np.mgrid[0:H,0:W].astype('f4'); wob=noise(H,W,int(p*5),p*.10)
    ph=((x*np.sin(ang)+y*np.cos(ang)+wob)/p)%1; tri=np.abs(ph-.5)*2          # 0 centre of the line
    thick=np.clip((1-tone)*1.05-.04,0,1)+noise(H,W,int(p*.6),.03)*(tone<.97)*(tone>.03)
    ink=((thick-tri)*p/2+.5).clip(0,1); ink=np.where(tone<.12,1,ink); ink=np.where(tone>.965,0,ink)
    spotA=((a[...,2]>64)&(a[...,2]<192)).astype('f4'); spotB=(a[...,2]>=192).astype('f4')
    dn=lambda m:np.asarray(Image.fromarray((m*255).astype('u1')).resize((w*scale,h*scale),Image.LANCZOS)).astype('f4')/255
    return dn(ink),dn(np.roll(spotA,(ss,2*ss),(0,1))),dn(np.roll(spotB,(ss,2*ss),(0,1))),dn(solid)
def comp(base,ink,col):
    c=np.array(col,'f4'); return base*(1-ink[...,None])+c*ink[...,None]
hexc=lambda s:tuple(int(s[i:i+2],16) for i in (1,3,5))

import base64
def uri(f): return 'data:image/png;base64,'+base64.b64encode(open(f,'rb').read()).decode()
def paste(base,x,y,scale,layers,paper,colA,colB,colInk,aA=.95,aB=.85):
    ink,A,B,sol=layers; h,w=ink.shape; X,Y=int(x*scale),int(y*scale); r=base[Y:Y+h,X:X+w]
    r=comp(r,sol,hexc(paper)); r=comp(r,A*aA,hexc(colA)); r=comp(r,B*aB,hexc(colB)); base[Y:Y+h,X:X+w]=comp(r,ink,hexc(colInk))
