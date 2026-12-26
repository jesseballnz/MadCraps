"""Project the generated spots through both play cameras; use production ray picks."""
import subprocess
import tempfile
from pathlib import Path
from check_full_table import check, src, spots

check()
rows = ',\n'.join('{' + ','.join(map(str, s[1:])) + '}' for s in spots)
code = r'''#include "Felt.h"
#include <cassert>
#include <iostream>
struct V {double X,Y,Z;};
struct R {double X,Y,W,H,R0=0,R1=0;};
int main(){
 const R rects[]={''' + rows + r'''};
 const double pi=std::acos(-1.);
 int count=0;
 for(bool wide:{true,false}) for(double aspect:{4./3,16./10,16./9,21./9,32./9}){
  const double cy=wide?-229:0,cz=wide?230:310;
  const double pitch=wide?std::atan2(214.,229.):pi/2;
  const double c=std::cos(pitch),s=std::sin(pitch);
  const double scale=std::tan((wide?78.:Felt::Lens(aspect))*pi/360.);
  auto pick=[&](double x,double y,int expected){
   const double depth=(y-cy)*c+cz*s,u=-x/depth,v=((y-cy)*s-cz*c)/depth;
   assert(std::abs(u)<scale && std::abs(v)<scale/aspect);
   V ray{-u,c+v*s,-s+v*c}; int hit=-1;
   for(int i=0;i<127;i++) if(Felt::Hits(V{0,cy,cz},ray,rects[i])){assert(hit==-1);hit=i;}
   assert(hit==expected);count++;
  };
  for(int i=0;i<127;i++){
   auto r=rects[i];
   for(double dx:{-.499,0.,.499}){
    if(r.R1){
     double radius=(r.R0+r.R1)/2+dx*(r.R1-r.R0);
     for(int a=-89;a<=89;a++){
      double angle=a*pi/180;
      pick(std::copysign(Felt::EndCentre+radius*std::cos(angle),r.X),radius*std::sin(angle),i);
     }
    }else for(double dy:{-.499,0.,.499}) pick(r.X+dx*r.W,r.Y+dy*r.H,i);
   }
  }
  for(double sign:{-1.,1.}) pick(sign*193,0,-1);
 }
 std::cout<<count<<" projected felt picks passed"<<std::endl;
}'''
with tempfile.TemporaryDirectory() as d:
    path = Path(d)/'test.cpp'
    path.write_text(code)
    out = Path(d)/'test'
    subprocess.run(['clang++','-std=c++17','-I',src,path,'-o',out],check=True)
    subprocess.run([out],check=True)
