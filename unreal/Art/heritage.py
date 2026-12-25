# Run with Pillow and numpy from project root, then run heritage_import.py in UE.
from PIL import Image,ImageDraw,ImageFont
import numpy as np,math,os
out='unreal/Game/Saved/'
black='#171b24';white='#f6f3df';green='#074a37';gold='#ffca30'
a=Image.new('RGBA',(2048,2048));rng=np.random.default_rng(634)
for k in range(4):
 base=[black,black,'#6eb9d5',gold][k]; trim=[white,white,'#112641',green][k]
 im=Image.new('RGB',(1024,1024),base);d=ImageDraw.Draw(im)
 def text(x,y,s,n,c,font='Impact',stroke=0):
  f=ImageFont.truetype('/System/Library/Fonts/Supplemental/'+font+'.ttf',n);d.text((x,y),s,font=f,anchor='mm',fill=c,stroke_width=stroke,stroke_fill=black)
 def fern(x,y,w,c):
  def pt(t):return x+w*t,y-w*(.85*t-.35*t*t)
  d.line([pt(t/50) for t in range(51)],c,max(2,int(w/50)))
  for i in range(1,23):
   t=i/24;p,q=pt(t);l=w*.22*math.sin(t*math.pi)**.63
   for r in [-1,1]:d.polygon([(p,q),(p+l*(.7+r*.36),q+l*(r*.84-.35)),pt(t+.036)],c)
 if k==0:
  d.polygon([(0,0),(545,0),(790,1024),(0,1024)],white)
  fern(207,841,593,'#90969c');fern(130,258,234,black);fern(654,258,234,white)
  text(512,247,'PONGIA',113,white,stroke=8);text(512,572,'8',544,white,stroke=13)
 elif k==1:
  fern(426,258,172,white);text(512,553,'11',470,white);text(512,851,'NEW ZEALAND',45,white,'Arial Bold')
 else:
  for i,c in enumerate([trim,'#e43937','#49a964','#ffda44',white,trim]):
   y=235+24*i;d.polygon([(0,y),(512,y+92),(1024,y),(1024,y+25),(512,y+117),(0,y+25)],c)
  if k==2:fern(645,212,120,trim)
  else:
   for x,y in [(711,121),(668,170),(748,158),(710,215),(726,179)]:d.regular_polygon((x,y,11),5,fill=trim)
  text(512,534,['','','NEW ZEALAND','AUSTRALIA'][k],72 if k==2 else 93,trim)
  text(512,625,'C R I C K E T',32,trim,'Arial Bold')
 for side in [1,-1]:
  def flip(p):return [(512+side*(x-512),y) for x,y in p]
  for y,w,c in [(0,32,trim),(-39,6,trim)]:d.line(flip([(32,y+306),(191,y+413)]),c,w)
  d.line(flip([(772,95),(733,219),(751,390),(770,446)]),'#85847d',3)
  d.polygon(flip([(512,104),(614,24),(665,84),(571,165)]),trim,outline='#929487',width=4)
 d.line([(260,952),(512,960),(764,952)],'#787b79',3)
 d.arc((405,-66,619,122),0,180,trim,22)
 mask=Image.new('L',im.size);m=ImageDraw.Draw(mask);m.polygon([(410,24),(301,54),(153,113),(24,325),(178,427),(264,344),(281,644),(250,968),(512,982),(774,968),(743,644),(760,344),(846,427),(1000,325),(871,113),(723,54),(614,24),(570,69),(512,80),(454,69)],255)
 y,x=np.indices((1024,1024));u=x+.034*y*np.sin(x/71)+9*np.sin(y/94+x/90);shade=1+.07*np.cos(u/17)+.055*np.sin(u/9)+.035*np.cos((x+y)*2.1)+rng.normal(0,.034,x.shape)
 im=Image.fromarray(np.clip(np.array(im)*shade[:,:,None],0,255).astype('uint8'));im.putalpha(mask);a.paste(im,(1024*(k%2),1024*(k//2)))
a.save(out+'HeritageKit.png');a.resize((500,500)).save('build/kit.png')
