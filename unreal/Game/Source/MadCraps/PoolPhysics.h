#pragma once
// Pool table geometry and ball physics. Plain C++ so Tools/check_pool.cpp can test it without Unreal.
// Units: cm, seconds. Origin at the centre of the playing surface, X along the length. Head (break) end is -X.
#include <algorithm>
#include <cmath>
#include <vector>
namespace PoolSim {

// 7 ft bar table: 78 x 39 in between cushion noses. Balls 2 1/4 in.
constexpr double HalfL=99.06, HalfW=49.53, R=2.8575, G=981.0;
constexpr double CushionW=5.0, RailW=12.0;          // cushion rubber, then the wooden rail cap
constexpr double CornerCut=8.1;                     // nose ends this far from the corner: 4.5 in mouth
constexpr double SideHalf=6.35;                     // 5 in side pocket mouth
constexpr double CornerJaw=3.4, SideJaw=1.3;        // how far each facing runs on towards the pocket at the back
constexpr double SlideMu=.2, RollMu=.0125, SpinDecay=9.0;
constexpr double BallE=.95, RailE=.76;
constexpr double HeadString=-HalfL*.5, FootSpot=HalfL*.5;

struct Vec { double X=0,Y=0; };
inline Vec operator+(Vec a,Vec b){return {a.X+b.X,a.Y+b.Y};}
inline Vec operator-(Vec a,Vec b){return {a.X-b.X,a.Y-b.Y};}
inline Vec operator*(Vec a,double s){return {a.X*s,a.Y*s};}
inline double Dot(Vec a,Vec b){return a.X*b.X+a.Y*b.Y;}
inline double Len(Vec a){return std::sqrt(Dot(a,a));}
inline Vec Unit(Vec a){const double l=Len(a); return l>1e-9?a*(1/l):Vec{1,0};}

struct Ball { Vec P,V; double Wx=0,Wy=0,Wz=0; bool Down=false; int Pocket=-1; };
struct Segment { Vec A,B; };
struct Hole { Vec C; double Radius; Vec Aim; };   // Aim is where a shot should be pointed

// 0 bottom-left corner, 1 bottom side, 2 bottom-right, 3 top-left, 4 top side, 5 top-right
inline const Hole* Holes(){
    static const Hole H[6]={
        {{-HalfL-1.9,-HalfW-1.9},6.2,{-HalfL+1.2,-HalfW+1.2}},
        {{0,-HalfW-5.2},6.1,{0,-HalfW-1.0}},
        {{ HalfL+1.9,-HalfW-1.9},6.2,{ HalfL-1.2,-HalfW+1.2}},
        {{-HalfL-1.9, HalfW+1.9},6.2,{-HalfL+1.2, HalfW-1.2}},
        {{0, HalfW+5.2},6.1,{0, HalfW+1.0}},
        {{ HalfL+1.9, HalfW+1.9},6.2,{ HalfL-1.2, HalfW-1.2}}};
    return H;
}
// Six cushion noses plus the two angled facings of each.
inline const std::vector<Segment>& Cushions(){
    static const std::vector<Segment> S=[]{
        std::vector<Segment> Out;
        auto Add=[&](Vec A,Vec B,Vec OutA,Vec OutB){   // nose A-B, facing run-on at each end
            Out.push_back({A,B}); Out.push_back({A,A+OutA}); Out.push_back({B,B+OutB});
        };
        for(int s:{-1,1}){
            const double y=s*HalfW, back=s*CushionW;
            Add({-HalfL+CornerCut,y},{-SideHalf,y},{-CornerJaw,back},{SideJaw,back});
            Add({SideHalf,y},{HalfL-CornerCut,y},{-SideJaw,back},{CornerJaw,back});
            const double x=s*HalfL;
            Add({x,-HalfW+CornerCut},{x,HalfW-CornerCut},{back,-CornerJaw},{back,CornerJaw});
        }
        return Out;
    }();
    return S;
}

struct Events {
    int FirstHit=-1;              // first object ball the cue ball touched
    bool RailAfterContact=false;  // any ball reached a cushion after that contact
    std::vector<int> Potted;      // in order
    int RailBalls=0;              // distinct object balls that touched a cushion (break legality)
    unsigned RailMask=0;
    double Click=0,Thud=0,Drop=0; // loudest impacts since last read, for sound
};

struct World {
    Ball B[16];          // 0 is the cue ball
    Events E;

    bool Moving() const {
        for(const auto& b:B) if(!b.Down && (Len(b.V)>.05 || std::hypot(b.Wx,b.Wy)*R>.6)) return true;
        return false;
    }
    // Power is cue-ball speed in cm/s. Follow and side are tip offsets as a fraction of the radius.
    void Strike(double Angle,double Speed,double Follow=0,double Side=0){
        Ball& c=B[0]; E=Events{};
        const Vec d{std::cos(Angle),std::sin(Angle)};
        c.V=d*Speed;
        const double k=2.5*Speed/R;
        c.Wx=-k*Follow*d.Y; c.Wy=k*Follow*d.X; c.Wz=-k*Side;
    }
    void Step(double dt){
        for(auto& b:B){
            if(b.Down) continue;
            double ux=b.V.X-b.Wy*R, uy=b.V.Y+b.Wx*R;             // velocity of the contact patch
            const double slip=std::hypot(ux,uy);
            if(slip>3.5*SlideMu*G*dt){
                ux/=slip; uy/=slip;
                const double a=SlideMu*G*dt;
                b.V.X-=ux*a; b.V.Y-=uy*a;
                b.Wx-=2.5*uy*a/R; b.Wy+=2.5*ux*a/R;
            }else{
                b.V.X-=ux*2./7.; b.V.Y-=uy*2./7.;
                const double v=Len(b.V), dv=RollMu*G*dt;
                if(v<=dv) b.V={0,0}; else b.V=b.V*((v-dv)/v);
                b.Wx=-b.V.Y/R; b.Wy=b.V.X/R;
            }
            const double s=SpinDecay*dt; b.Wz=std::fabs(b.Wz)<=s?0:b.Wz-(b.Wz>0?s:-s);
            b.P=b.P+b.V*dt;
        }
        for(int i=0;i<16;i++){
            Ball& a=B[i]; if(a.Down) continue;
            for(int j=i+1;j<16;j++){
                Ball& b=B[j]; if(b.Down) continue;
                const Vec d=b.P-a.P; const double q=Dot(d,d);
                if(q>=4*R*R) continue;
                const double dist=std::sqrt(q); const Vec n=dist>1e-9?d*(1/dist):Vec{1,0};
                const double push=(2*R-dist)*.5;
                a.P=a.P-n*push; b.P=b.P+n*push;
                const double rel=Dot(a.V-b.V,n);
                if(rel<=0) continue;
                const double J=rel*(1+BallE)*.5;
                a.V=a.V-n*J; b.V=b.V+n*J;
                E.Click=std::max(E.Click,rel);
                if(i==0 && E.FirstHit<0) E.FirstHit=j;
            }
        }
        for(int i=0;i<16;i++){
            Ball& b=B[i]; if(b.Down) continue;
            if(std::fabs(b.P.X)<HalfL-R-.01 && std::fabs(b.P.Y)<HalfW-R-.01) continue;
            int hole=-1;
            for(int h=0;h<6;h++){ const Vec d=b.P-Holes()[h].C; if(Dot(d,d)<Holes()[h].Radius*Holes()[h].Radius){hole=h;break;} }
            // Anything that squeezes past the facings is in the pocket throat.
            if(hole<0 && (std::fabs(b.P.X)>HalfL+CushionW || std::fabs(b.P.Y)>HalfW+CushionW)) hole=Nearest(b.P);
            if(hole>=0){
                E.Drop=std::max(E.Drop,std::max(40.,Len(b.V)));
                b.Down=true; b.Pocket=hole; b.V={0,0}; b.Wx=b.Wy=b.Wz=0; E.Potted.push_back(i); continue;
            }
            for(const auto& s:Cushions()){
                const Vec ab=s.B-s.A; const double t=std::clamp(Dot(b.P-s.A,ab)/Dot(ab,ab),0.,1.);
                const Vec d=b.P-(s.A+ab*t); const double q=Dot(d,d);
                if(q>=R*R || q<1e-12) continue;
                const double dist=std::sqrt(q); const Vec n=d*(1/dist);   // from cushion to ball
                b.P=b.P+n*(R-dist);
                const double vn=Dot(b.V,n);
                if(vn>=0) continue;
                const Vec tan{-n.Y,n.X};
                double vt=Dot(b.V,tan);
                // Side spin grips the rubber: the contact point is at -n from the centre.
                const double surface=-b.Wz*R;                 // w x (-R n) along tan
                const double kick=std::clamp(-(vt+surface)*.22,-.35*-vn,.35*-vn);
                vt=vt*.96+kick;
                b.Wz=b.Wz*.62+kick*1.2/R;
                b.Wx*=.25; b.Wy*=.25;
                b.V=n*(-vn*RailE)+tan*vt;
                E.Thud=std::max(E.Thud,-vn);
                if(E.FirstHit>=0) E.RailAfterContact=true;
                if(i>0 && !(E.RailMask&(1u<<i))){E.RailMask|=1u<<i; ++E.RailBalls;}
            }
        }
    }
    static int Nearest(Vec p){
        int best=0; double bd=1e18;
        for(int h=0;h<6;h++){const Vec d=p-Holes()[h].C; if(Dot(d,d)<bd){bd=Dot(d,d);best=h;}}
        return best;
    }
    // Run to rest; returns simulated seconds.
    double Settle(double dt=1./500,double Limit=30){
        double t=0; do{ Step(dt); t+=dt; }while(t<Limit && Moving());
        Rest(); return t;
    }
    void Rest(){ for(auto& b:B){b.V={0,0}; b.Wx=b.Wy=b.Wz=0;} }
    bool Free(Vec p,int Skip=0) const {
        if(std::fabs(p.X)>HalfL-R || std::fabs(p.Y)>HalfW-R) return false;
        for(int i=0;i<16;i++) if(i!=Skip && !B[i].Down){ const Vec d=B[i].P-p; if(Dot(d,d)<4*R*R+1e-4) return false; }
        return true;
    }
    // Triangle apex on the foot spot, 8 in the middle, one solid and one stripe in the back corners.
    void Rack(unsigned Seed){
        unsigned s=Seed*2654435761u+17u;
        auto Rand=[&](int n){ s=s*1103515245u+12345u; return int((s>>16)%unsigned(n)); };
        for(auto& b:B) b=Ball{};
        B[0].P={HeadString,0};
        std::vector<int> solid{1,2,3,4,5,6,7}, stripe{9,10,11,12,13,14,15};
        auto Take=[&](std::vector<int>& v){const int i=Rand(int(v.size())); const int n=v[i]; v.erase(v.begin()+i); return n;};
        int slot[15]; for(int& n:slot) n=-1;
        slot[4]=8;                                    // third row, centre
        const bool flip=Rand(2);
        slot[10]=Take(flip?solid:stripe); slot[14]=Take(flip?stripe:solid);
        std::vector<int> rest=solid; rest.insert(rest.end(),stripe.begin(),stripe.end());
        for(int& n:slot) if(n<0) n=Take(rest);
        int k=0;
        for(int row=0;row<5;row++) for(int i=0;i<=row;i++,k++){
            const double gap=2*R+.004;
            B[slot[k]].P={FootSpot+row*gap*.8660254+(Rand(100)-50)*.00002,(i-row*.5)*gap+(Rand(100)-50)*.00002};
        }
        E=Events{};
    }
    // Put a ball on the foot spot, or as close behind it as there is room.
    void Spot(int n){
        Ball& b=B[n]; b=Ball{}; b.Down=true;
        for(int k=0;k<400;k++){
            const Vec p{FootSpot+(k<80?k*.5:-(k-79)*.5),0};
            if(Free(p,n)){b.P=p; b.Down=false; return;}
        }
    }
};
}
