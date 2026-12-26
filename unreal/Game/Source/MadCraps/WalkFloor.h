#pragma once
#include "CoreMinimal.h"
// Footprint of the architectural solids (including shoulder clearance).
// Most decor is instanced with NoCollision, so keep navigation independent of visual LOD.
namespace WalkFloor {
inline bool Clear(double x,double y){
    if(y < -1060){
        if(y < -1928 || FMath::Abs(x)>664)return false;
        if(y>-1100 && (x<261||x>399))return false;
        if(x < -501 && y>-1620)return false;
        if(x>490 && y>-1730)return false;
        if(FMath::Abs(x+110)<138 && FMath::Abs(y+1390)<89)return false;   // pool table
        for(double cy:{-1480.,-1300.}){
            if(FMath::Square(x-440)+FMath::Square(y-cy)<65*65)return false;
            for(int s:{-1,1})if(FMath::Square(x-440)+FMath::Square(y-cy-s*63)<49*49)return false;
        }
        return true;
    }
    if(y<-421) return x>=261 && x<=399;
    const double a=FMath::Abs(x);
    if(a>669 || y>352)return false;
    if(a>380 && y>-390)return false; // use E at the salon stairs
    if(a<188 && y>-161 && y<154)return false;
    // Rounded armrests reach |x|=213.5; include 24 cm of shoulder clearance.
    if(FMath::Square(FMath::Max(0.,a-137.5))+y*y<100.*100.)return false;
    if(a>174 && a<434 && y>173 && y<270)return false;
    return true;
}
inline void Move(FVector& P,FVector Delta){
    int n=FMath::Max(1,FMath::CeilToInt(Delta.Size()/4.)); Delta/=double(n);
    while(n--){
        if(Clear(P.X+Delta.X,P.Y)) P.X+=Delta.X;
        if(Clear(P.X,P.Y+Delta.Y)) P.Y+=Delta.Y;
        else if(P.Y>-1140 && P.Y<-380){   // clipped a door jamb: slide into the opening
            const double x=FMath::Clamp(P.X,262.,398.), s=FMath::Min(FMath::Abs(Delta.Y),FMath::Abs(x-P.X));
            if(s>0 && FMath::Abs(x-P.X)<80 && Clear(x,P.Y+Delta.Y)){ const double nx=P.X+(x>P.X?s:-s); if(Clear(nx,P.Y)) P.X=nx; }
        }
    }
}
}
