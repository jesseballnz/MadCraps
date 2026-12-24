"""Draw the poker felt in centimetres (195x109 oval), then fit it to a cylinder cap's circular UV."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np, math
root=Path(__file__).resolve().parents[1]
S=10;W,H=195,109
im=Image.new('RGB',(W*S,H*S),'#0a5a43');d=ImageDraw.Draw(im)
cream=(255,239,196);gold=(237,188,98);dark=(5,56,44)
def q(n):return round(S*n)
def font(n,size):return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+n+'.ttf',q(size))
def text(x,y,s,size,col=gold,f='Georgia Bold',spread=0):
 face=font(f,size);w=sum(face.getlength(c)+q(spread) for c in s)-q(spread);cx=q(x)-w/2
 for c in s:
  a,b,e,g=face.getbbox(c);d.text((cx,q(y)),c,font=face,fill=col,anchor='lm');cx+=face.getlength(c)+q(spread)
def ell(cx,cy,rx,ry,col,l=.35,fill=None):d.ellipse((q(cx-rx),q(cy-ry),q(cx+rx),q(cy+ry)),fill,col,q(l))
cx,cy=W/2,H/2
# soft centre light, as if lit from a pendant
yy,xx=np.mgrid[0:H*S,0:W*S];r=np.sqrt(((xx/S-cx)/cx)**2+((yy/S-cy)/cy)**2)
base=np.array(im,dtype=float);base*=(1.12-.3*r**2)[:,:,None];im=Image.fromarray(base.clip(0,255).astype('uint8'));d=ImageDraw.Draw(im)
ell(cx,cy,cx-3,cy-3,gold,.5);ell(cx,cy,cx-5,cy-5,(8,70,54),.25)
ell(cx,cy,cx-15,cy-11,cream,.4)  # outer betting line
ell(cx,cy,54,19,gold,.5);ell(cx,cy,52,17.5,(250,225,160),.2)  # pot/community lane
# five community card boxes
for i in range(5):
 x=cx+(i-2)*14.2;d.rounded_rectangle((q(x-5.8),q(cy-8),q(x+5.8),q(cy+8)),q(1.2),None,(255,239,196,),q(.22))
text(cx,cy-14.2,'THE   M A D   P O T',3.1,gold,spread=.8)
text(cx,cy+14.2,'POKER   PAYS   TRUE',2.5,cream,'Arial Bold',spread=1.1)
# arced lettering behind the dealer and in front of the player
def arc(s,rad_x,rad_y,a0,a1,size,col):
 n=len(s)
 for i,c in enumerate(s):
  a=math.radians(a0+(a1-a0)*i/max(n-1,1));x=cx+rad_x*math.cos(a);y=cy+rad_y*math.sin(a)
  t=Image.new('RGBA',(q(size*2),q(size*2)));ImageDraw.Draw(t).text((q(size),q(size)),c,font=font('Georgia Bold',size),fill=col,anchor='mm')
  rot=-(math.degrees(a)+90) if math.sin(a)<0 else -(math.degrees(a)-90)
  t=t.rotate(rot,resample=Image.Resampling.BICUBIC);im.paste(t,(q(x)-t.width//2,q(y)-t.height//2),t)
arc('HOLD\'EM  •  OMAHA  •  FIVE-CARD DRAW',cx-22,cy-27,215,325,3.0,gold)
arc('BET  •  RAISE  •  CALL  •  CHECK',cx-30,cy-31,142,38,2.2,cream)
# seat circles with chip spots
for sx,sy,nm in [(cx-52,cy+30,''),(cx-74,cy-4,''),(cx+74,cy-4,''),(cx+52,cy+30,'')]:
 ell(sx,sy,8.2,6,cream,.25);ell(sx,sy,6.2,4.4,gold,.15)
# fleur motifs and crown rule marks around the rim
for k in range(72):
 a=2*math.pi*k/72;x=cx+(cx-9)*math.cos(a);y=cy+(cy-7)*math.sin(a);ell(x,y,.7 if k%3 else 1.1,.7 if k%3 else 1.1,gold,.1,gold)
# nap texture
rng=np.random.default_rng(5);rgb=np.array(im.convert('RGB'),dtype=np.int16);rgb+=rng.normal(0,3,rgb.shape[:2]).astype(np.int16)[:,:,None]
im=Image.fromarray(rgb.clip(0,255).astype('uint8'))
out=root.parents[1]/'build';im.resize((1950,1090)).save(out/'poker-felt-proof.png')
big=im.resize((2048,2048),Image.Resampling.LANCZOS).convert('RGBA')
yy,xx=np.mgrid[0:2048,0:2048];inside=(((xx+.5)/2048-.5)/.5)**2+(((yy+.5)/2048-.5)/.5)**2<=1
a=np.array(big);a[:,:,3]=np.where(inside,255,0);Image.fromarray(a).save(out/'PokerCloth.png')
print('ok')
