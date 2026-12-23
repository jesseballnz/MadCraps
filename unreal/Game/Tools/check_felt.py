"""Project native layout points to screen, then pick them with the game's ray test."""
from pathlib import Path
import re,tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'Source'/'MadCraps'
spots=re.findall(r'\{Z::\w+,(-?\d+,-?\d+,\d+,\d+),TEXT', (src/'Pit.cpp').read_text())
assert len(spots)==13
code='''#include "Felt.h"
#include <algorithm>
#include <iostream>
#include <cassert>
struct V{double X,Y,Z;};struct R{double X,Y,W,H;};
int main(){const R rects[]={'''+','.join('{'+r+'}' for r in spots)+'''};
const double angle=64.36*std::acos(-1.)/180.,c=std::cos(angle),s=std::sin(angle);
int count=0;
for(double aspect:{4./3,16./10,16./9,21./9,32./9}){
 const double H=1080,W=H*aspect,k=std::min(W/1440,H/810),f=W*.5/std::tan(Felt::Lens(aspect)*std::acos(-1.)/360.);
 auto pick=[&](double x,double y,int expected){
  const double depth=(y+108)*c+225*s;
  const double px=W*.5-x*f/depth,py=H*.5-((y+108)*s-225*c)*f/depth;
  if(px<0 || px>=W || py<114*k || py>=H-91*k){std::cerr<<"covered: "<<expected<<" ratio "<<aspect<<" at "<<px<<","<<py<<std::endl;std::exit(1);}
  const double u=(px-W*.5)/f,v=(H*.5-py)/f;
  V ray{-u,c+v*s,-s+v*c};int hit=-1;
  for(int i=0;i<13;i++)if(Felt::Hits(V{0,-108,225},ray,rects[i])){assert(hit==-1);hit=i;}
  assert(hit==expected);count++;
 };
 for(int i=0;i<13;i++)for(double dx:{-.49,0.,.49})for(double dy:{-.49,0.,.49}){
  auto r=rects[i];pick(r.X+dx*r.W,r.Y+dy*r.H,i);
 }
 pick(0,12,-1);pick(0,-42,-1);pick(0,42,-1);
}
std::cout<<count<<" felt projections and picks passed"<<std::endl;
}'''
with tempfile.TemporaryDirectory() as d:
 path=Path(d)/'test.cpp';path.write_text(code);out=Path(d)/'test';subprocess.run(['clang++','-std=c++17','-I',src,path,'-o',out],check=True);subprocess.run([out],check=True)
