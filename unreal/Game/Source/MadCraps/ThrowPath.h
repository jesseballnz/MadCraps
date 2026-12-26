#pragma once
#include <cmath>
#include <algorithm>

namespace Toss {
struct Pos {double X,Y,Z;};
struct Path {
    Pos Start{},End{};
    double WallX=0, WallY=0, Lift=0, Contact=.59, Duration=1;
    static double Blend(double a,double b,double u){return a+(b-a)*u;}
    Pos At(double time)const{
        const double t=std::clamp(time/Duration,0.,1.);
        if(t>=1) return End;
        if(t<=0) return Start;
        const bool out=t<Contact;
        const double q=out?t/Contact:(t-Contact)/(1-Contact);
        const double u=out?q:1-(1-q)*(1-q);
        const double x=out?Blend(Start.X,WallX,u):Blend(WallX,End.X,u);
        const double y=out?Blend(Start.Y,WallY,u):Blend(WallY,End.Y,u);
        const double bounce=out?Lift*4*q*(1-q):std::abs(std::sin(q*3.141592653589793*3))*11*(1-q)*(1-q);
        return {x,y,3.05+bounce+1.6*std::min(1.,(1-t)*7)*std::min(1.,t*12)};
    }
};
struct Pair {
    Path Dice[2];
    Pair(){for(int i=0;i<2;i++) Dice[i].Start=Dice[i].End={i?8.:-8.,0,3.05};}
    template<class Range,class Clear> void Plan(double direction,Range random,Clear clear){
        const double side=direction<0?-1.:1.;
        Pos targets[2]{};bool found=false;
        for(int j=0;j<96&&!found;j++){
            const double midX=random(62.,150.)*side,midY=random(-22.,22.);
            const double dx=random(-14.,14.),dy=random(6.,11.);
            targets[0]={midX-dx,midY-dy,3.05};targets[1]={midX+dx,midY+dy,3.05};
            found=clear(targets[0])&&clear(targets[1]);
        }
        // A busy layout can reject all random pairs. Search the same end for
        // clear lanes before resorting to the central logo between propositions.
        for(double x=60;!found && x<=156;x+=4){
            for(double y=-30;!found && y<=14;y+=4){
                targets[0]={side*x,y,3.05}; targets[1]={side*x,y+16,3.05};
                found=clear(targets[0]) && clear(targets[1]);
            }
        }
        if(!found){targets[0]={-8,-1,3.05};targets[1]={8,1,3.05};}
        const double band=random(-22.,22.);
        for(int i=0;i<2;i++){
            auto& d=Dice[i];d.Start=d.End;d.End=targets[i];
            d.WallY=band+(i?1:-1)*random(6.,12.);
            // Allow 1.5 cm rubber, faceting and the spinning die half-diagonal.
            d.WallX=(137.5+std::sqrt(50.*50.-d.WallY*d.WallY))*side;
            d.Lift=random(15.,29.);d.Contact=random(.52,.61);d.Duration=i?1.:random(.88,.98);
        }
    }
};
}
