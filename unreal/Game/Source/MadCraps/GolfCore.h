#pragma once
// Golf simulator rules: baked real holes, club sets, balls, ball flight and roll. Plain C++ (see Tools/check_golf.cpp).
// Units: metres, seconds. f runs from tee toward the green, s is to the golfer's right, z is height above sea level.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace GolfCore {
constexpr double Pi=3.14159265358979, G=9.81, SeaZ=0.0, Yd=1.0936133, Mph=2.2369363;
struct V3 { double f=0,s=0,z=0; };
struct P2 { double f=0,s=0; };
// Surface classes written by Tools/golf_course.py.
enum class Lie { Rough, Fairway, Green, Fringe, Tee, Bunker, Water, Deep, Path, Out };
inline const char* LieName(Lie L){ const char* N[]={"ROUGH","FAIRWAY","GREEN","FRINGE","TEE","BUNKER","WATER","DEEP ROUGH","CART PATH","OUT OF BOUNDS"}; return N[int(L)]; }
struct Tree { float f,s,r,h; };

struct Course {
    int Number=0, Par=4, CardYards=0; std::string Name; P2 Pin; std::vector<P2> Line, Trees2;
    float F0=0,S0=0,Cell=1; int NF=0,NS=0; std::vector<uint8_t> Grid;
    float HCell=2; int HF=0,HS=0; std::vector<float> Heights;
    std::vector<Tree> Trees; std::vector<std::vector<P2>> Buildings;
    std::vector<float> Sand;                       // smoothed bunker field, for the hollows
    double WindF=0,WindS=0;                        // simulated conditions, not live weather
    bool Parse(const uint8_t* D,size_t Size){
        size_t At=0; bool Ok=true;
        auto Get=[&](void* P,size_t N){ if(At+N>Size){Ok=false;std::memset(P,0,N);return;} std::memcpy(P,D+At,N); At+=N; };
        auto I=[&]{int32_t v; Get(&v,4); return v;}; auto F=[&]{float v; Get(&v,4); return v;};
        char Magic[4]; Get(Magic,4); if(std::memcmp(Magic,"GLF1",4)) return false;
        Number=I(); Par=I(); CardYards=I(); char N[33]={0}; Get(N,32); Name=N;
        Pin.f=F(); Pin.s=F(); int n=I(); if(n<2||n>64) return false; Line.resize(n); for(auto& P:Line){P.f=F();P.s=F();}
        F0=F(); S0=F(); Cell=F(); NF=I(); NS=I(); if(NF<1||NS<1||NF>4000||NS>4000) return false; Grid.resize(size_t(NF)*NS); Get(Grid.data(),Grid.size());
        HCell=F(); HF=I(); HS=I(); if(HF<2||HS<2||HF>4000||HS>4000) return false; Heights.resize(size_t(HF)*HS); Get(Heights.data(),Heights.size()*4);
        n=I(); if(n<0||n>20000) return false; Trees.resize(n); for(auto& T:Trees){T.f=F();T.s=F();T.r=F();T.h=F();}
        n=I(); if(n<0||n>2000) return false; Buildings.resize(n);
        for(auto& B:Buildings){ int m=I(); if(m<0||m>64) return false; B.resize(m); for(auto& P:B){P.f=F();P.s=F();} }
        Sand.assign(Grid.size(),0);
        for(int j=2;j<NS-2;j++) for(int i=2;i<NF-2;i++){ int c=0; for(int y=-2;y<=2;y++) for(int x=-2;x<=2;x++) c+=Grid[size_t(j+y)*NF+i+x]==int(Lie::Bunker); Sand[size_t(j)*NF+i]=c/25.f; }
        WindF=Number==7?-3.0:Number==8?1.5:-1.0; WindS=Number==7?1.5:Number==8?-2.5:2.0;
        return Ok;
    }
    double SandAt(double f,double s) const {
        const double x=(f-F0)/Cell-.5,y=(s-S0)/Cell-.5; const int i=int(std::floor(x)),j=int(std::floor(y));
        if(i<0||j<0||i>=NF-1||j>=NS-1) return 0; const double u=x-i,v=y-j;
        const float* P=&Sand[size_t(j)*NF+i];
        return (P[0]*(1-u)+P[1]*u)*(1-v)+(P[NF]*(1-u)+P[NF+1]*u)*v;
    }
    double Height(double f,double s) const {
        const double x=std::clamp((f-F0)/HCell,0.,HF-1.001), y=std::clamp((s-S0)/HCell,0.,HS-1.001);
        const int i=int(x),j=int(y); const double u=x-i,v=y-j; const float* P=&Heights[size_t(j)*HF+i];
        double Z=(P[0]*(1-u)+P[1]*u)*(1-v)+(P[HF]*(1-u)+P[HF+1]*u)*v;
        const double Sa=SandAt(f,s); Z-=.55*std::clamp((Sa-.3)/.6,0.,1.);
        return Z;
    }
    Lie ClassAt(double f,double s) const {
        const int i=int((f-F0)/Cell), j=int((s-S0)/Cell);
        if(f<F0||s<S0||i>=NF||j>=NS) return Lie::Out; return Lie(Grid[size_t(j)*NF+i]);
    }
    Lie LieAt(double f,double s) const { if(std::hypot(f,s)<3.5) return Lie::Tee; return ClassAt(f,s); }
    void Gradient(double f,double s,double& df,double& ds) const { df=(Height(f+1,s)-Height(f-1,s))/2; ds=(Height(f,s+1)-Height(f,s-1))/2; }
    V3 Cup() const { return {Pin.f,Pin.s,Height(Pin.f,Pin.s)}; }
    V3 TeeSpot() const { return {0,0,Height(0,0)}; }
    double Length() const { double L=0; for(size_t i=0;i+1<Line.size();i++) L+=std::hypot(Line[i+1].f-Line[i].f,Line[i+1].s-Line[i].s); return L; }
    // Point a given distance further along the line of play than the closest point to P.
    P2 Ahead(const V3& P,double Distance) const {
        double Best=1e18,Run=0,At=0;
        for(size_t i=0;i+1<Line.size();i++){
            const P2 A=Line[i],B=Line[i+1]; const double df=B.f-A.f,ds=B.s-A.s,L2=df*df+ds*ds,L=std::sqrt(L2);
            const double T=std::clamp(((P.f-A.f)*df+(P.s-A.s)*ds)/L2,0.,1.);
            const double D=std::hypot(P.f-A.f-df*T,P.s-A.s-ds*T); if(D<Best){Best=D;At=Run+T*L;} Run+=L;
        }
        At+=Distance;
        for(size_t i=0;i+1<Line.size();i++){
            const P2 A=Line[i],B=Line[i+1]; const double L=std::hypot(B.f-A.f,B.s-A.s);
            if(At<=L) return {A.f+(B.f-A.f)*At/L,A.s+(B.s-A.s)*At/L}; At-=L;
        }
        return Pin;
    }
};

// ---------------- Equipment ----------------
enum class Head { Wood, Iron, Wedge, Putter };
constexpr int ClubCount=14, Putter=13;
struct Club { const char* Name; Head Kind; double Mph; };    // club-head speed by slot, calibrated to a good club golfer's carry
inline const Club* Bag(){
    static const Club B[ClubCount]={
        {"DRIVER",Head::Wood,101.3},{"3 WOOD",Head::Wood,94.4},{"5 WOOD",Head::Wood,90.7},{"4 HYBRID",Head::Wood,88.2},
        {"5 IRON",Head::Iron,85.3},{"6 IRON",Head::Iron,82.9},{"7 IRON",Head::Iron,80.3},{"8 IRON",Head::Iron,77.8},{"9 IRON",Head::Iron,74.8},
        {"PITCHING WEDGE",Head::Wedge,72.1},{"GAP WEDGE",Head::Wedge,68.1},{"SAND WEDGE",Head::Wedge,62.7},{"LOB WEDGE",Head::Wedge,56.2},{"PUTTER",Head::Putter,0}};
    return B;
}
struct ClubSet { const char* Brand; const char* Model; const char* Note; double Loft[ClubCount]; double Forgive; };
// Ping iron lofts: ping.com G440 and i240 specification tables. Callaway 7-iron lofts (Elyte 29, Elyte X 28):
// MyGolfSpy first look. Every other Callaway loft and all wood/hybrid lofts are estimates.
inline const std::vector<ClubSet>& Sets(){
    static const std::vector<ClubSet> S={
        {"CALLAWAY","ELYTE","Game improvement  /  7 iron 29 deg (irons other than 7 estimated)",{10.5,15,18,21,22,25.5,29,33,37.5,43,48,54,58,3},.62},
        {"CALLAWAY","ELYTE X","Stronger, more forgiving  /  7 iron 28 deg (irons other than 7 estimated)",{10.5,15,18,21,21.5,24.5,28,32,36.5,41,46,54,58,3},.5},
        {"PING","G440","Ping published iron lofts  /  7 iron 29 deg",{10.5,15,18,22,22,25.5,29,33,37,42,47,52,56,3},.58},
        {"PING","i240","Ping published iron lofts  /  7 iron 33 deg, more spin and control",{10.5,15,18,22,26,29.5,33,37,41,45,50,54,58,3},.85},
    };
    return S;
}
struct Ball2 { const char* Brand; const char* Model; const char* Note; double Speed, LongSpin, ShortSpin; int Dimples; };
// Relative speed and spin are estimates of each ball's published character, not test-rig data.
inline const std::vector<Ball2>& Balls(){
    static const std::vector<Ball2> B={
        {"TITLEIST","PRO V1","3 piece  /  388 dimples  /  lower flight, soft",1.0,1.0,1.0,388},
        {"CALLAWAY","CHROME TOUR","Tour urethane  /  fast, mid spin",1.006,.97,1.0,332},
        {"TAYLORMADE","TP5","5 piece  /  low driver spin, high wedge spin",1.0,.93,1.05,322},
        {"SRIXON","Z-STAR","Softer  /  most greenside spin",.992,1.02,1.08,338},
    };
    return B;
}

// ---------------- Launch and flight ----------------
// Drag and lift coefficients are fitted to published TrackMan PGA Tour averages (driver to PW, within 2% carry).
struct Launch { double ClubMph=0, BallMph=0, Angle=0, Spin=0, Side=0; };    // Spin rpm; Side: spin-axis tilt, degrees, + slices
inline double LieSpeed(Lie L,int C){
    const Head K=Bag()[C].Kind; if(K==Head::Putter) return 1;
    if(L==Lie::Rough) return .91;
    if(L==Lie::Deep) return K==Head::Wood?.66:.78;
    if(L==Lie::Bunker) return K==Head::Wedge?.93:K==Head::Iron?.82:.62;
    if(C==0 && L!=Lie::Tee) return .9;
    return 1;
}
inline double LieSpin(Lie L){ return L==Lie::Rough?.68:L==Lie::Deep?.55:L==Lie::Bunker?.82:1.; }
// Power 0..1 is the fraction of a full swing; Error -1..1 is the face angle at impact.
inline Launch Impact(const ClubSet& Set,const Ball2& Ball,int C,double Power,double Error,Lie From){
    const Club& K=Bag()[C]; const double Loft=Set.Loft[C]; Launch L;
    const double Swing=std::pow(std::clamp(Power,.03,1.),.62), Miss=Error*Set.Forgive;
    L.ClubMph=K.Mph*Swing;
    const double Smash=std::max(1.05,1.49-.0068*std::max(0.,Loft-10.5));
    L.BallMph=L.ClubMph*Smash*Ball.Speed*LieSpeed(From,C)*(1-.07*Miss*Miss);
    const bool Wood=K.Kind==Head::Wood;
    L.Angle=Wood?Loft*.62+5.2:Loft*.53+.8;
    if(C==0 && From!=Lie::Tee) L.Angle-=2.5;
    const double Base=Wood?2700+(Loft-10.5)*185:std::min(10600.,Loft*228);
    const double Short=std::clamp((Loft-20)/30,0.,1.);
    L.Spin=Base*(Ball.LongSpin+(Ball.ShortSpin-Ball.LongSpin)*Short)*LieSpin(From)*(.45+.55*Swing);
    L.Side=Miss*11;
    return L;
}
enum class Event { None, Bounce, Tree, Splash, Holed, Rest, Out };
struct Shot {
    V3 P,V,From,LastDry,Axis; bool Moving=false,Rolling=false,HitTree=false,Putt=false;
    double Spin=0,Time=0,Apex=0,CarryF=0,CarryS=0; int Bounces=0;
};
inline double GreenDecel(){ return .62; }     // about 10.5 on the stimpmeter
inline void Fire(const Course& C,Shot& B,const Launch& L,double Aim){
    B.Moving=true; B.Rolling=false; B.Putt=false; B.HitTree=false; B.Time=0; B.Bounces=0; B.From=B.LastDry=B.P; B.Apex=0; B.CarryF=B.CarryS=0;
    const double V=L.BallMph/Mph, A=L.Angle*Pi/180;
    B.V={V*std::cos(A)*std::cos(Aim),V*std::cos(A)*std::sin(Aim),V*std::sin(A)};
    B.Spin=L.Spin; const double T=L.Side*Pi/180;
    // Pure backspin turns about the golfer's left-right axis; tilting it curves the flight.
    B.Axis={std::sin(Aim)*std::cos(T),-std::cos(Aim)*std::cos(T),std::sin(T)};
    B.P.z+=.03; (void)C;
}
inline void Putt(Shot& B,double Power,double Aim,double Error,double Range){
    B.Moving=true; B.Rolling=true; B.Putt=true; B.HitTree=false; B.Time=0; B.Bounces=0; B.From=B.LastDry=B.P; B.Spin=0; B.Apex=0;
    const double V=std::sqrt(2*GreenDecel()*Range*std::max(.008,Power)), D=Aim+Error*.02;
    B.V={V*std::cos(D),V*std::sin(D),0};
}
inline Event Step(const Course& C,Shot& B,double dt){
    if(!B.Moving) return Event::None;
    B.Time+=dt;
    if(!B.Rolling){
        const double rf=B.V.f-C.WindF, rs=B.V.s-C.WindS, rz=B.V.z, S=std::max(.1,std::sqrt(rf*rf+rs*rs+rz*rz));
        const double Ratio=.02135*B.Spin*Pi/30/S;                  // surface speed over air speed
        const double Cd=.236+.172*Ratio, Cl=std::min(.24,.108+.933*Ratio)*std::min(1.,Ratio*12);
        const double K=.5*1.2*.00143/.04593;
        // lift direction = axis x velocity
        double lf=B.Axis.s*rz-B.Axis.z*rs, ls=B.Axis.z*rf-B.Axis.f*rz, lz=B.Axis.f*rs-B.Axis.s*rf;
        const double LL=std::max(1e-9,std::sqrt(lf*lf+ls*ls+lz*lz)); lf/=LL; ls/=LL; lz/=LL;
        B.V.f+=(-K*Cd*S*rf+K*Cl*S*S*lf)*dt; B.V.s+=(-K*Cd*S*rs+K*Cl*S*S*ls)*dt; B.V.z+=(-G-K*Cd*S*rz+K*Cl*S*S*lz)*dt;
        B.Spin*=1-dt/24;
    }
    B.P.f+=B.V.f*dt; B.P.s+=B.V.s*dt; if(!B.Rolling) B.P.z+=B.V.z*dt;
    B.Apex=std::max(B.Apex,B.P.z-B.From.z);
    for(const auto& T:C.Trees){
        const double df=B.P.f-T.f, ds=B.P.s-T.s, D=std::hypot(df,ds); if(D>T.r) continue;
        const double Above=B.P.z-C.Height(T.f,T.s);
        if(D<.35 && Above<T.h*.5){ const double nf=df/std::max(D,.01),ns=ds/std::max(D,.01),Dot=B.V.f*nf+B.V.s*ns; if(Dot<0){B.V.f=(B.V.f-2*Dot*nf)*.45;B.V.s=(B.V.s-2*Dot*ns)*.45;return Event::Tree;} }
        if(!B.Rolling && !B.HitTree && Above>T.h*.4 && Above<T.h && D<T.r*.85){ B.HitTree=true; B.V.f*=.22; B.V.s*=.22; B.V.z=std::min(B.V.z*.2,0.); B.Spin*=.2; return Event::Tree; }
    }
    const double Ground=C.Height(B.P.f,B.P.s); const Lie L=C.LieAt(B.P.f,B.P.s);
    if(L!=Lie::Water && L!=Lie::Out) B.LastDry={B.P.f,B.P.s,Ground};
    if(L==Lie::Water && (B.Rolling || B.P.z<=std::max(Ground,SeaZ))){
        if(!B.Bounces){B.CarryF=B.P.f;B.CarryS=B.P.s;} B.Moving=false; B.P.z=std::max(Ground,SeaZ); return Event::Splash; }
    if(!B.Rolling){
        if(B.P.z<=Ground && (B.V.z<0 || B.P.z<Ground-.05)){
            if(!B.Bounces){B.CarryF=B.P.f;B.CarryS=B.P.s;}
            double df,ds; C.Gradient(B.P.f,B.P.s,df,ds);
            double nf=-df,ns=-ds,nz=1; const double N=std::sqrt(nf*nf+ns*ns+nz*nz); nf/=N;ns/=N;nz/=N;
            const double Into=B.V.f*nf+B.V.s*ns+B.V.z*nz;
            double Bounce=.36, Keep=.58, Grip=0;
            if(L==Lie::Green){Bounce=.3;Keep=.55;Grip=4.2;} else if(L==Lie::Fringe){Bounce=.28;Keep=.5;Grip=3.;}
            else if(L==Lie::Fairway||L==Lie::Tee){Grip=2.4;} else if(L==Lie::Path){Bounce=.6;Keep=.85;}
            else if(L==Lie::Rough){Bounce=.2;Keep=.36;} else if(L==Lie::Bunker){Bounce=.04;Keep=.08;} else {Bounce=.14;Keep=.24;}
            double tf=(B.V.f-Into*nf)*Keep, ts=(B.V.s-Into*ns)*Keep; const double tz=(B.V.z-Into*nz)*Keep;
            // Backspin grips on the first bounces and checks the ball.
            const double H=std::max(.01,std::hypot(tf,ts)), Check=std::min(H+1.2,Grip*B.Spin/10000);
            if(!B.Putt){ tf-=tf/H*Check; ts-=ts/H*Check; }
            const double Out=-std::min(Into,0.)*Bounce;
            B.V={tf+Out*nf,ts+Out*ns,tz+Out*nz}; B.P.z=Ground; B.Bounces++; B.Spin*=.5;
            if(Out<1.1){B.Rolling=true;B.V.z=0;}
            return Event::Bounce;
        }
        if(B.Time>30){B.Moving=false;return Event::Out;}
        return Event::None;
    }
    B.P.z=Ground;
    double df,ds; C.Gradient(B.P.f,B.P.s,df,ds);
    const double Decel=L==Lie::Green?GreenDecel():L==Lie::Fringe?1.3:(L==Lie::Fairway||L==Lie::Tee)?2.2:L==Lie::Path?.9:L==Lie::Rough?5.5:L==Lie::Bunker?11:7.5;
    B.V.f-=G*df*dt; B.V.s-=G*ds*dt;
    double Speed=std::hypot(B.V.f,B.V.s); const double Drop=Decel*dt;
    if(Speed>Drop){B.V.f*=(Speed-Drop)/Speed;B.V.s*=(Speed-Drop)/Speed;Speed-=Drop;} else {B.V.f=B.V.s=0;Speed=0;}
    const V3 Cup=C.Cup(); const double ToCup=std::hypot(B.P.f-Cup.f,B.P.s-Cup.s);
    if(ToCup<.09 && Speed<(ToCup<.05?1.9:1.35)){B.Moving=false;B.P=Cup;return Event::Holed;}
    if((Speed<.06 && G*std::hypot(df,ds)<Decel*.95) || B.Time>45){ B.Moving=false; return L==Lie::Out?Event::Out:Event::Rest; }
    return Event::None;
}
inline bool Final(Event E){ return E==Event::Splash||E==Event::Holed||E==Event::Rest||E==Event::Out; }
inline Event Run(const Course& C,Shot& B){ for(int i=0;i<12000&&B.Moving;i++){ const Event E=Step(C,B,1./120); if(Final(E)) return E; } return Event::None; }
inline double Distance(const V3& A,const V3& B){ return std::hypot(A.f-B.f,A.s-B.s); }
// Carry of a full swing on level ground in still air, metres.
inline double FullCarry(const ClubSet& Set,const Ball2& Ball,int C){
    const Launch L=Impact(Set,Ball,C,1,0,C==0?Lie::Tee:Lie::Fairway);
    const double V=L.BallMph/Mph,A=L.Angle*Pi/180; double f=0,z=0,vf=V*std::cos(A),vz=V*std::sin(A),Spin=L.Spin; const double dt=1./120;
    for(int i=0;i<2400;i++){
        const double S=std::hypot(vf,vz), R=.02135*Spin*Pi/30/S, Cd=.236+.172*R, Cl=std::min(.24,.108+.933*R)*std::min(1.,R*12), K=.5*1.2*.00143/.04593;
        const double af=-K*Cd*S*vf-K*Cl*S*vz, az=-G-K*Cd*S*vz+K*Cl*S*vf;
        vf+=af*dt; vz+=az*dt; f+=vf*dt; z+=vz*dt; Spin*=1-dt/24; if(z<0&&vz<0) break;
    }
    return f;
}
inline double PuttRange(const Course& C,const V3& P){ return std::clamp(Distance(P,C.Cup())*1.6,3.,30.); }
inline P2 Target(const Course& C,const V3& P,double Reach){ return Distance(P,C.Cup())<Reach+8?C.Pin:C.Ahead(P,Reach); }
inline int Suggest(const Course& C,const ClubSet& Set,const Ball2& Ball,const V3& P){
    const Lie L=C.LieAt(P.f,P.s); const double D=Distance(P,C.Cup());
    if(L==Lie::Green || (L==Lie::Fringe&&D<14)) return Putter;
    // Uphill plays longer, and the wind along the line counts.
    const double f=(C.Pin.f-P.f)/std::max(1.,D), s=(C.Pin.s-P.s)/std::max(1.,D);
    const double Plays=D+(C.Cup().z-P.z)-(C.WindF*f+C.WindS*s)*D*.012;
    for(int i=Putter-1;i>=0;i--){
        if(i==0&&L!=Lie::Tee) continue;
        if(FullCarry(Set,Ball,i)*std::pow(LieSpeed(L,i),1.6)>=Plays-4) return i;
    }
    return L==Lie::Tee?0:L==Lie::Bunker?6:L==Lie::Deep?8:1;
}
struct Plan { int Club; double Aim,Power,Miss; };
inline Event Try(const Course& C,const ClubSet& Set,const Ball2& Ball,Shot& B,int Club,double Power,double Aim,double Error,double Range){
    if(Club==Putter) Putt(B,Power,Aim,Error,Range);
    else Fire(C,B,Impact(Set,Ball,Club,Power,Error,C.LieAt(B.P.f,B.P.s)),Aim);
    return Run(C,B);
}
// Searches club, aim and power. Used by the scripted review and the checks.
inline Plan Solve(const Course& C,const ClubSet& Set,const Ball2& Ball,const V3& P){
    const int Pick=Suggest(C,Set,Ball,P); Plan Best{Pick,0,.8,1e9};
    const double Range=PuttRange(C,P);
    const double Reach=Pick==Putter?30:FullCarry(Set,Ball,Pick)*std::pow(LieSpeed(C.LieAt(P.f,P.s),Pick),1.6);
    const P2 T=Target(C,P,Reach); const bool ToPin=T.f==C.Pin.f&&T.s==C.Pin.s;
    const double Base=std::atan2(T.s-P.s,T.f-P.f);
    for(int K=std::max(0,Pick-1);K<=std::min(Putter,Pick+2);K++){
        if((Pick==Putter)!=(K==Putter)) continue;
        if(K==0&&C.LieAt(P.f,P.s)!=Lie::Tee) continue;
        double Aim=Base,Span=Pick==Putter?.14:.22,Lo=.05,Hi=1; Plan Local{K,Base,.7,1e9};
        for(int Pass=0;Pass<3;Pass++){
            for(int a=-4;a<=4;a++) for(int p=0;p<=8;p++){
                Shot B; B.P=P; const double A=Aim+Span*a/4, Pow=Lo+(Hi-Lo)*p/8;
                const Event E=Try(C,Set,Ball,B,K,Pow,A,0,Range);
                double M;
                if(E==Event::Holed) M=-1+std::fabs(a)*.001;
                else if(E==Event::Splash||E==Event::Out||E==Event::None) M=1000+std::hypot(B.P.f-T.f,B.P.s-T.s);
                else{ M=std::hypot(B.P.f-T.f,B.P.s-T.s); const Lie L=C.LieAt(B.P.f,B.P.s);
                    if(L==Lie::Bunker) M+=14; else if(L==Lie::Deep) M+=16; else if(!ToPin&&L!=Lie::Fairway) M+=22; }
                if(M<Local.Miss) Local={K,A,Pow,M};
            }
            Aim=Local.Aim; const double W=(Hi-Lo)/7; Lo=std::max(.01,Local.Power-W); Hi=std::min(1.,Local.Power+W); Span/=4;
        }
        if(Local.Miss<Best.Miss) Best=Local;
    }
    return Best;
}
// Where the next shot is played from after water (drop back from the hazard) or out of bounds (replay).
inline V3 Drop(const Course& C,const Shot& B,Event E){
    if(E==Event::Out) return B.From;
    const double df=B.From.f-B.LastDry.f, ds=B.From.s-B.LastDry.s, L=std::max(.01,std::hypot(df,ds));
    for(double Back=3;Back<L;Back+=2){
        const double f=B.LastDry.f+df/L*Back, s=B.LastDry.s+ds/L*Back;
        bool Dry=true; for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++){ const Lie K=C.ClassAt(f+i*3,s+j*3); if(K==Lie::Water||K==Lie::Out) Dry=false; }
        if(Dry) return {f,s,C.Height(f,s)};
    }
    return B.From;
}
}
