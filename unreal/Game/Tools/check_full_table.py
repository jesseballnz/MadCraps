from pathlib import Path
import re,math
rows=Path(__file__).resolve().parents[1]/'Source/MadCraps/PrintedSpots.inl'
spots=[]
for line in rows.read_text().splitlines():
 z,*r=line.split('TEXT(')[0].strip(' {,').split(',');spots.append((z,*[float(v.rstrip('f')) for v in r]))
assert len(spots)==131 and len(set(l[0] for l in spots))==84
checks=0
for cy,cz,pitch,fov in [(-268,151,math.atan2(135,268),84),(-57,286,math.radians(78.73),68)]:
 c,s=math.cos(pitch),math.sin(pitch);scale=math.tan(math.radians(fov/2))
 for i,(z,x,y,w,h) in enumerate(spots):
  for j in [-.48,0,.48]:
   for k in [-.48,0,.48]:
    X=x+j*w;Y=y+k*h;depth=(Y-cy)*c+cz*s;u=-X/depth;v=((Y-cy)*s-cz*c)/depth
    assert abs(u)<scale and abs(v)<scale*9/16,(z,X,Y,u,v)
    t=cz/(s-v*c);rx=-u*t;ry=cy+(c+v*s)*t
    assert [m for m,(_,a,b,width,height) in enumerate(spots) if abs(rx-a)<width/2 and abs(ry-b)<height/2]==[i]
    checks+=1
print(checks,'direct felt picks at rail and overhead passed')
