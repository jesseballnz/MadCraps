#pragma once
#include <cmath>
namespace Felt {
inline double Lens(double Aspect){
    // Preserve vertical clearance on wider-than-16:9 displays.
    const double Scale=Aspect>16./9.?Aspect*9./16.:1.;
    return 360./3.141592653589793*std::atan(Scale*std::tan(34.*3.141592653589793/180.));
}
template<class Vector,class Rect> bool Hits(const Vector& Origin,const Vector& Direction,const Rect& R){
    if(Direction.Z>=-1e-6 || Origin.Z<=0) return false;
    const double T=-Origin.Z/Direction.Z;
    return std::abs(Origin.X+T*Direction.X-R.X)<R.W*.5 && std::abs(Origin.Y+T*Direction.Y-R.Y)<R.H*.5;
}
}
