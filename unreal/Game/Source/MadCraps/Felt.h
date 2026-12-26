#pragma once
#include <cmath>
namespace Felt {
inline double Lens(double Aspect){
    // Preserve vertical clearance on wider-than-16:9 displays.
    const double Scale=Aspect>16./9.?Aspect*9./16.:1.;
    return 360./3.141592653589793*std::atan(Scale*std::tan(36.*3.141592653589793/180.));
}
// Playing surface: semicircular ends of radius HalfWidth centred at |x| = EndCentre.
constexpr double HalfLength=194.5, HalfWidth=57., EndCentre=HalfLength-HalfWidth;
template<class Vector,class Rect> bool Hits(const Vector& Origin,const Vector& Direction,const Rect& R){
    if(Direction.Z>=-1e-6 || Origin.Z<=0) return false;
    const double T=-Origin.Z/Direction.Z;
    const double X=Origin.X+T*Direction.X, Y=Origin.Y+T*Direction.Y;
    if(R.R1>0){
        // Curved line bet: a half ring round the end that X/Y anchors in.
        const double Along=(R.X>0?X:-X)-EndCentre, Radius=std::hypot(Along,Y);
        return Along>=0 && Radius>=R.R0 && Radius<R.R1;
    }
    return std::abs(X-R.X)<R.W*.5 && std::abs(Y-R.Y)<R.H*.5;
}
}
