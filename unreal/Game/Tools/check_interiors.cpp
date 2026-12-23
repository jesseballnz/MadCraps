// Headless geometry and lens checks; not a replacement for a rendered frame.
#include "../Source/MadCraps/Interiors.h"
#include <cassert>
#include <iostream>
#include <set>
#include <vector>
using namespace Interiors;
int main(){
    const double rad=std::acos(-1.)/180;
    const double landmarks[][2]={{542,49},{321,161},{453,195},{455,165}};
    for(int r=0;r<4;r++){
        std::set<int> groups;
        int pieces=0;
        Furnish(r,[&](const Piece& p){
            assert(std::isfinite(p.X+p.Y+p.Z+p.Pitch+p.Yaw+p.Roll));
            assert(p.W>0&&p.D>0&&p.H>0&&p.Surface<FinishCount);
            assert(std::abs(p.X)<720&&p.Y<632&&p.Z<326);
            assert(std::abs(p.X)>118 || std::abs(p.Y)>72 || p.Z>25 || p.Z< -25);
            groups.insert(int(p.Shape)*int(FinishCount)+int(p.Surface));++pieces;
        });
        assert(pieces>300 && groups.size()<36);
        std::cout<<r<<": "<<pieces<<" details, "<<groups.size()<<" batches"<<std::endl;
        for(int j=-1;j<=1;j++){
            auto cam=Camera(j); double cp=std::cos(cam.Pitch*rad),sp=std::sin(cam.Pitch*rad);
            auto check=[&](double x,double y,double z,bool focus){
                double dx=x-cam.X,dy=y-cam.Y,dz=z-cam.Z;
                double forward=dx*std::cos(cam.Yaw*rad)+dy*std::sin(cam.Yaw*rad);
                double depth=cp*forward+sp*dz;
                double w=depth*std::tan(cam.Fov*rad/2);
                double u=(-dx*std::sin(cam.Yaw*rad)+dy*std::cos(cam.Yaw*rad))/w;
                double v=(dz*cp-forward*sp)/(w*9/16);
                assert(depth>0 && std::abs(u)<.96 && std::abs(v)<(focus?.835:.95));
            };
            check(0,landmarks[r][0],landmarks[r][1],true);check(0,0,0,false);check(-110,60,10,false);check(110,60,10,false);
        }
    }
    std::cout<<"12 camera/room combinations passed at 16:9"<<std::endl;
}
