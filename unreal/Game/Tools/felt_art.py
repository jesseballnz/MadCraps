"""Draw the table and emit its matching centimetre-space hit regions."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from functools import lru_cache
import numpy as np
root=Path(__file__).resolve().parents[1]
S=12.8; im=Image.new('RGB',(4096,2048),'#064937');d=ImageDraw.Draw(im)
cream='#ffefc4';gold='#edbc62';red='#a22434';dark='#06382e';ink='#0a2c27';pale='#c7ddbd';lines=[]
def q(n):return round(S*n)
def box(x,y,w,h,color=cream,fill=None,r=0,l=.25):d.rounded_rectangle((q(x),q(y),q(x+w),q(y+h)),q(r),fill,color,max(1,q(l)))
@lru_cache(None)
def font(f,size):return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+f+'.ttf',size)
def text(x,y,s,size,w,col=cream,f='Arial Bold',angle=0):
 face=font(f,q(size));a,b,c,e=face.getbbox(s);img=Image.new('RGBA',(c-a+6,e-b+6));ImageDraw.Draw(img).text((3-a,3-b),s,font=face,fill=col);img=img.resize((min(q(w),img.width),img.height),Image.Resampling.LANCZOS);img=img.rotate(angle,expand=True) if angle else img;im.paste(img,(q(x)-img.width//2,q(y)-img.height//2),img)
def spot(z,x,y,w,h,title,pay=''):
 assert 0<=x<x+w<=320 and 0<=y<y+h<=160
 lines.append((z,160-x-w/2,80-y-h/2,w,h,title,pay))
def die(x,y,n,w=4.7):
 box(x-w/2,y-w/2,w,w,cream,cream,.58)
 for i in range(9):
  if [16,257,273,325,341,365][n-1]&(1<<i):
   a=x+(i%3-1)*w*.293;b=y+(i//3-1)*w*.293;t=w*.091;d.ellipse((q(a-t),q(b-t),q(a+t),q(b+t)),fill=red)
box(1,1,318,158,gold,None,7,.38);box(2,2,316,156,gold,None,6,.12)
for side in range(2):
 def X(x,w=0):return 320-x-w if side else x
 def region(z,x,y,w,h,label,sz,fill=None,pay='',name=None,col=cream):
  u=X(x,w);box(u,y,w,h,cream,fill);spot(z,u,y,w,h,name or label,pay);text(u+w/2,y+h/2,label,sz,w-1.3,col)
 box(X(4,114),20,114,129,cream,None,10,.47);box(X(14,104),20,104,116,cream,None,7,.36);box(X(23,95),20,95,104,cream,None,4,.3)
 for x,y,w,h,z,label in [(4,31,10,102,'PassLine','P A S S    L I N E'),(14,31,9,91,'DontPass',"DON'T PASS  BAR  12")]:
  spot(z,X(x,w),y,w,h,label);text(X(x+w/2),y+h/2,label,6 if x==4 else 4.5,74,cream,'Arial Bold',-90 if side else 90)
 for z,y,h,label in [('PassLine',136,13,'P A S S    L I N E'),('DontPass',124,12,"D O N ’ T   P A S S    B A R    12"),('PassLineOdds',149,8,'P A S S    O D D S')]:
  spot(z,X(24,94),y,94,h,label);text(X(71),y+h/2,label,8.5 if y==136 else 4.4,83,cream if y!=149 else gold)
 region('DontPassOdds',14,122,9,13,'D P',3.6,ink,'True odds',"Don't Pass odds")
 for k,n in enumerate([4,5,6,8,9,10]):
  x=23+k*15.8
  for y,h,prefix in [(13,7,'Lay'),(20,7,'Buy')]:region(prefix+str(n),x,y,15.8,h,prefix.upper(),3.2,dark,'5% on wins',prefix+' '+str(n),gold)
  region('Place'+str(n),x,27,15.8,21,('SIX' if n==6 else 'NINE' if n==9 else str(n)),11 if n not in [6,9] else 6.6,None,['9:5','7:5','7:6','7:6','7:5','9:5'][k],'Place '+str(n))
  region('ComeOdds'+str(n),x,48,15.8,6,'ODDS',2.8,dark,'Come odds','Come odds '+str(n))
  region('DontComeOdds'+str(n),x,54,15.8,6,'DC ODDS',2.6,dark,'Lay odds',"Don't Come odds "+str(n))
 for k,(z,t) in enumerate([('Small','ALL SMALL'),('AllNumbers','MAKE IT ALL'),('Tall','ALL TALL'),('Fire','FIRE')]):region(z,23+k*23.7,4,23.7,9,t,3.7,ink,'Shooter bonus',col=gold)
 region('DontCome',23,60,24,26,'DON’T',5.5,dark,'Bar 12',"Don't Come");text(X(35),80,'COME  12',3.4,20,gold)
 region('Come',47,60,70.8,26,'C O M E',17,red,'Even money','Come')
 box(X(23,94.8),86,94.8,38);spot('Field',X(23,94.8),86,94.8,38,'Field','2 pays double / 12 triple')
 for j,n in enumerate([2,3,4,9,10,11,12]):
  x=X(32+j*12.75);y=98-3*np.sin(j*np.pi/6)
  if n in (2,12):box(x-6,y-6,12,12,gold,None,6,.48);text(x,y+9,'2 TO 1' if n==2 else '3 TO 1',2.6,11,gold)
  text(x,y,str(n),7.2,10,cream,'Georgia Bold')
 text(X(70),112,'F I E L D',10,49,gold,'Georgia Bold')
 for n,x in [(6,4),(8,13)]:region('Big'+str(n),x,6,9,18,str(n),7,red,'Even money','Big '+str(n))
# Central proposition strip. The open central oval is the landing area.
box(120,4,80,152,gold,ink,3,.53)
text(160,9,'H O P    T H E    D I C E',4.1,65,gold)
for k,(a,b) in enumerate((a,b) for a in range(1,7) for b in range(a,7)):
 x=121.5+11*(k%7);y=13+7*(k//7);box(x,y,11,7,pale,dark);die(x+3.1,y+3.5,a,4);die(x+7.9,y+3.5,b,4);spot(f'Hop{a}{b}',x,y,11,7,f'Hop {a} + {b}','30:1' if a==b else '15:1')
def mid(z,x,y,w,h,label,pay='',fill=dark,sz=4):
 box(x,y,w,h,cream,fill);spot(z,x,y,w,h,label,pay);text(x+w/2,y+h/2,label,sz,w-1.7)
mid('Any7',121.5,35,77,9,'A N Y   S E V E N     4 : 1','4:1',red,5)
for j,n in enumerate([4,6,8,10]):
 x=121.5+j*19.25;box(x,44,19.25,18);die(x+5.8,50,n//2,6.6);die(x+13.45,50,n//2,6.6);pay='7:1' if n in (4,10) else '9:1';text(x+9.625,58,pay,4.2,16,gold);spot('HardWay'+str(n),x,44,19.25,18,'Hard '+str(n),pay)
text(160,67,'M A D    C R A P S',5.7,68,gold,'Georgia Bold');box(125,72,70,17,gold,None,8,.22)
for j,(z,a,b) in enumerate([('Aces',1,1),('AceDeuce',1,2),('Yo',5,6),('Boxcars',6,6)]):
 x=121.5+19.25*j;box(x,93,19.25,17);die(x+5.8,99,a,6.5);die(x+13.45,99,b,6.5);pay='30:1' if a==b else '15:1';text(x+9.625,106,pay,4,15,gold);spot(z,x,93,19.25,17,'Straight '+str(a+b),pay)
 mid('Horn'+str(a+b),x,110,19.25,9,'HI '+str(a+b),'Horn high')
for j,(z,t) in enumerate([('CE','C & E'),('Horn','HORN'),('World','WORLD')]):mid(z,121.5+77*j/3,119,77/3,12,t,'Split bet',dark,5.2)
for j,(z,t) in enumerate([('Buffalo','BUFFALO 7'),('ThreeWaySeven','3 WAY 7'),('BuffaloYo','BUFFALO YO')]):mid(z,121.5+77*j/3,131,77/3,10,t,'Split bet',ink,3.5)
mid('AnyCraps',121.5,141,77,12,'A N Y   C R A P S     7 : 1','7:1',red,5.1)
for i,(_,x,y,w,h,*_) in enumerate(lines):
 for other,u,v,a,b,*_ in lines[:i]:assert abs(x-u)>=(w+a)/2-.001 or abs(y-v)>=(h+b)/2-.001,(i,other)
rng=np.random.default_rng(11);rgb=np.array(im,dtype=np.int16);noise=rng.normal(0,4,rgb.shape[:2]).astype(np.int16);rgb+=noise[:,:,None];im=Image.fromarray(rgb.clip(0,255).astype('uint8'));out=root.parents[1]/'build';im.save(out/'CasinoCloth.png');im.resize((1280,640)).save(out/'cloth-proof.png')
(root/'Source/MadCraps/PrintedSpots.inl').write_text(''.join('    {Z::%s,%.4ff,%.4ff,%.4ff,%.4ff,TEXT("%s"),TEXT("%s")},\n'%t for t in lines));print(len(lines),len(set(t[0] for t in lines)))
