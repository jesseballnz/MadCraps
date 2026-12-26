"""Draw the table and emit its matching centimetre-space hit regions."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from functools import lru_cache
import numpy as np
import math
root=Path(__file__).resolve().parents[1]
# Table-local centimetres. Playing surface: a 389 x 114 stadium with semicircular ends
# (427 x 152 over the rail, a 14 ft casino table). Drawn left end + mirrored right end.
HX,HY=194.5,57.;CX=HX-HY;W,H=2*HX,2*HY;S=12
im=Image.new('RGB',(round(S*W),round(S*H)),'#064937');d=ImageDraw.Draw(im)
cream='#ffefc4';gold='#edbc62';red='#a22434';dark='#06382e';ink='#0a2c27';pale='#c7ddbd';lines=[]
def q(n):return round(S*n)
def box(x,y,w,h,color=cream,fill=None,r=0,l=.25):d.rounded_rectangle((q(x),q(y),q(x+w),q(y+h)),q(r),fill,color,max(1,q(l)))
@lru_cache(None)
def font(f,size):return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+f+'.ttf',size)
def text(x,y,s,size,w,col=cream,f='Arial Bold',angle=0):
 face=font(f,q(size));a,b,c,e=face.getbbox(s);img=Image.new('RGBA',(c-a+6,e-b+6));ImageDraw.Draw(img).text((3-a,3-b),s,font=face,fill=col);img=img.resize((min(q(w),img.width),img.height),Image.Resampling.LANCZOS);img=img.rotate(angle,expand=True,resample=Image.Resampling.BICUBIC) if angle else img;im.paste(img,(q(x)-img.width//2,q(y)-img.height//2),img)
def spot(z,x,y,w,h,title,pay='',ring=None):
 assert 0<=x<x+w<=W and 0<=y<y+h<=H,(z,x,y,w,h)
 lines.append((z,HX-x-w/2,HY-y-h/2,w,h,title,pay,ring))
def die(x,y,n,w=4.7):
 box(x-w/2,y-w/2,w,w,cream,cream,w*.12,.1)
 for i in range(9):
  if [16,257,273,325,341,365][n-1]&(1<<i):
   a=x+(i%3-1)*w*.293;b=y+(i//3-1)*w*.293;t=w*.091;d.ellipse((q(a-t),q(b-t),q(a+t),q(b+t)),fill=red)
def stadium(inset,col,l):
 box(inset,inset,W-2*inset,H-2*inset,col,None,HY-inset,l)
stadium(1.75,gold,.38);stadium(2.2,gold,.12)
def arctext(side,r,s,size,col=cream):
 # Right end is mirrored in x, so the letters run the other way and still read from outside.
 if side:s=s[::-1]
 step=math.degrees(size*.9/r);start=180-step*(len(s)-1)/2
 for i,ch in enumerate(s):
  if ch==' ':continue
  a=math.radians(start+i*step);x=CX_i+r*math.cos(a);y=HY-r*math.sin(a)
  rot=-90+(start+i*step-180)
  if side:x=W-x;rot=-rot
  text(x,y,ch,size,size*1.2,col,'Arial Bold',rot)
CX_i=HY # image x of the left end's arc centre
def arc(side,r,l=.34):
 cx=W-CX_i if side else CX_i
 start,end=(-90,90) if side else (90,270)
 d.arc((q(cx-r),q(HY-r),q(cx+r),q(HY+r)),start,end,cream,max(1,q(l)))
MID=151. # image x where each end meets the centre proposition box
NUMBERS=[4,5,6,8,9,10]
for side in range(2):
 def X(x,w=0):return W-x-w if side else x
 def region(z,x,y,w,h,label,sz,fill=None,pay='',name=None,col=cream):
  u=X(x,w);box(u,y,w,h,cream,fill,0,.22);spot(z,u,y,w,h,name or label,pay);text(u+w/2,y+h/2,label,sz,w-.9,col)
 # Pass line and don't pass: straight along the players' side, then round the end.
 OUTER=54.0 # inside the 1.5 cm diamond lip
 for r in (31,39.5,OUTER):
  arc(side,r)
  d.line((q(X(CX_i)),q(HY+r),q(X(MID)),q(HY+r)),cream,max(1,q(.34)))
  d.line((q(X(CX_i)),q(HY-r),q(X(CX_i+.6)),q(HY-r)),cream,max(1,q(.34)))
 d.line((q(X(CX_i)),q(HY-OUTER),q(X(CX_i)),q(HY-31)),cream,max(1,q(.34)))
 d.line((q(X(MID)),q(HY+31),q(X(MID)),q(HY+OUTER)),cream,max(1,q(.34)))
 bands=[('PassLine',39.5,OUTER,'Even money'),('DontPass',31,39.5,'Bar 12')]
 for z,r0,r1,pay in bands:
  arctext(side,(r0+r1)/2,'PASS LINE' if z=='PassLine' else "DON'T PASS BAR 12",6 if z=='PassLine' else 3.7)
 x0=CX_i;w=MID-x0
 spot('PassLine',X(x0,w),96.5,w,8.4,'Pass line','Even money');text(X(x0+w/2),100.7,'P A S S    L I N E',6.4,w-8)
 region('PassLineOdds',x0,104.9,w,6.3,'P A S S    O D D S',2.8,None,'True odds','Pass odds',gold)
 region('DontPass',x0,88,w-14,8.5,"DON’T PASS  BAR  12",4.4,None,'Bar 12',"Don't Pass")
 region('DontPassOdds',MID-14,88,14,8.5,'DP ODDS',2.7,ink,'True odds',"Don't Pass odds")
 # Back row: don't come bar, then the place numbers with buy, lay and odds.
 u=X(CX_i,12);box(u,3,12,36,cream,dark,0,.25);spot('DontCome',u,3,12,36,"Don't Come",'Bar 12')
 text(u+6,11,"DON’T",3.4,11);text(u+6,17,'COME',3.4,11);text(u+6,25,'BAR',3.4,11,gold);die(u+3.5,32,6,4.4);die(u+8.5,32,6,4.4)
 for k,n in enumerate(NUMBERS):
  x=CX_i+12+k*(MID-CX_i-12)/6;w=(MID-CX_i-12)/6
  for y,h,prefix in [(2.4,6.4,'Lay'),(8.8,6.4,'Buy')]:region(prefix+str(n),x,y,w,h,prefix.upper(),2.6,dark,'5% on wins',prefix+' '+str(n),gold)
  region('Place'+str(n),x,15.2,w,10.6,('SIX' if n==6 else 'NINE' if n==9 else str(n)),6.2 if n not in [6,9] else 4.4,None,['9:5','7:5','7:6','7:6','7:5','9:5'][k],'Place '+str(n))
  region('ComeOdds'+str(n),x,25.8,w,6.4,'ODDS',2.3,dark,'Come odds','Come odds '+str(n))
  region('DontComeOdds'+str(n),x,32.2,w,6.4,'DC ODDS',2.1,dark,'Lay odds',"Don't Come odds "+str(n))
 region('Come',33,39,MID-33,21,'C O M E',15,None,'Even money','Come',red)
 for z,r0,r1,pay in bands:
  m=(r0+r1)/2;bw=r1-r0;spot(z,X(CX_i-m-bw/2,bw),HY-5.5,bw,11,'PASS LINE' if z=='PassLine' else "DON'T PASS BAR 12",pay,(r0,r1))
 # Field.
 x0=53;w=MID-x0;u=X(x0,w);box(u,62,w,24,cream,None,0,.34);spot('Field',u,62,w,24,'Field','2 pays double / 12 triple')
 for j,n in enumerate([2,3,4,9,10,11,12]):
  x=X(x0+8+j*(w-16)/6);y=71.5-2.6*math.sin(j*math.pi/6)
  if n in (2,12):
   d.ellipse((q(x-5.6),q(y-5.6),q(x+5.6),q(y+5.6)),outline=gold,width=q(.45));text(x,y+7.6,'PAYS DOUBLE' if n==2 else 'PAYS TRIPLE',2,13,gold)
  text(x,y,str(n),7,10,cream,'Georgia Bold')
 text(X(x0+w/2),81.5,'F I E L D',8.5,w-20,gold,'Georgia Bold')
 region('Big6',31.5,60,10.5,12,'6',8.5,red,'Even money','Big 6');region('Big8',42,72,10,11,'8',8.5,red,'Even money','Big 8')
 text(X(36.75),57.5,'BIG',2.6,9,gold)
# Centre proposition box between the two ends.
L,R=152.5,W-152.5;PW=R-L
box(L-.7,2.3,PW+1.4,109.4,gold,ink,1.5,.45)
for k,(z,t) in enumerate([('Small','ALL SMALL'),('AllNumbers','MAKE IT ALL'),('Tall','ALL TALL'),('Fire','FIRE')]):
 x=L+k*PW/4;box(x,3,PW/4,7,cream,dark);spot(z,x,3,PW/4,7,t,'Shooter bonus');text(x+PW/8,6.5,t,2.9,PW/4-1,gold)
text(HX,12.5,'H O P    T H E    D I C E',3,60,gold)
for k,(a,b) in enumerate((a,b) for a in range(1,7) for b in range(a,7)):
 x=L+PW/7*(k%7);y=15+6*(k//7);box(x,y,PW/7,6,pale,dark,0,.18);die(x+PW/14-2.4,y+3,a,3.7);die(x+PW/14+2.4,y+3,b,3.7);spot(f'Hop{a}{b}',x,y,PW/7,6,f'Hop {a} + {b}','30:1' if a==b else '15:1')
def mid(z,x,y,w,h,label,pay='',fill=dark,sz=4):
 box(x,y,w,h,cream,fill);spot(z,x,y,w,h,label,pay);text(x+w/2,y+h/2,label,sz,w-1.7)
mid('Any7',L,33,PW,7,'A N Y   S E V E N     4 : 1','4:1',red,4.2)
for j,n in enumerate([4,6,8,10]):
 x=L+j*PW/4;box(x,40,PW/4,14);die(x+PW/8-4,45.5,n//2,6);die(x+PW/8+4,45.5,n//2,6);pay='7:1' if n in (4,10) else '9:1';text(x+PW/8,51.5,pay,3.2,16,gold);spot('HardWay'+str(n),x,40,PW/4,14,'Hard '+str(n),pay)
text(HX,59.5,'M A D    C R A P S',5.4,70,gold,'Georgia Bold')
for j,(z,a,b) in enumerate([('Aces',1,1),('AceDeuce',1,2),('Yo',5,6),('Boxcars',6,6)]):
 x=L+PW/4*j;box(x,65,PW/4,13);die(x+PW/8-4,70,a,5.8);die(x+PW/8+4,70,b,5.8);pay='30:1' if a==b else '15:1';text(x+PW/8,75.5,pay,3,15,gold);spot(z,x,65,PW/4,13,'Straight '+str(a+b),pay)
 mid('Horn'+str(a+b),x,78,PW/4,7,'HI '+str(a+b),'Horn high',dark,3.6)
for j,(z,t) in enumerate([('CE','C & E'),('Horn','HORN'),('World','WORLD')]):mid(z,L+PW*j/3,85,PW/3,10,t,'Split bet',dark,5)
for j,(z,t) in enumerate([('Buffalo','BUFFALO 7'),('ThreeWaySeven','3 WAY 7'),('BuffaloYo','BUFFALO YO')]):mid(z,L+PW*j/3,95,PW/3,7,t,'Split bet',ink,3)
mid('AnyCraps',L,102,PW,9,'A N Y   C R A P S     7 : 1','7:1',red,4.6)
rect=[l for l in lines if not l[7]]
for i,(_,x,y,w,h,*_) in enumerate(rect):
 for other,u,v,a,b,*_ in rect[:i]:assert abs(x-u)>=(w+a)/2-.001 or abs(y-v)>=(h+b)/2-.001,(rect[i][0],other)
rng=np.random.default_rng(11);rgb=np.array(im.resize((4096,2048),Image.Resampling.LANCZOS),dtype=np.int16);noise=rng.normal(0,4,rgb.shape[:2]).astype(np.int16);rgb+=noise[:,:,None];tex=Image.fromarray(rgb.clip(0,255).astype('uint8'));out=root.parents[1]/'build';out.mkdir(parents=True,exist_ok=True);tex.save(out/'CasinoCloth.png');tex.resize((1556,456),Image.Resampling.LANCZOS).save(out/'cloth-proof.png')
(root/'Source/MadCraps/PrintedSpots.inl').write_text(''.join('    {Z::%s,%.4ff,%.4ff,%.4ff,%.4ff,TEXT("%s"),TEXT("%s")%s},\n'%(t[:7]+(',%.2ff,%.2ff'%t[7] if t[7] else '',)) for t in lines));print(len(lines),len(set(t[0] for t in lines)))
