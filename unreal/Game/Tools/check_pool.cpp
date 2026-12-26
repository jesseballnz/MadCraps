// Standalone physics, rules and AI checks:
//   clang++ -std=c++17 -O2 -I unreal/Game/Source/MadCraps unreal/Game/Tools/check_pool.cpp -o build/check_pool && build/check_pool
#include "PoolAI.h"
#include <cstdio>
#include <cstdlib>
using namespace PoolSim;
static int Checks=0;
#define CHECK(x) do{ ++Checks; if(!(x)){ std::printf("FAIL line %d: %s\n",__LINE__,#x); std::exit(1);} }while(0)

static World Empty(){ World w; for(int i=1;i<16;i++) w.B[i].Down=true; return w; }
static Match Table(){ Match m; m.W=Empty(); m.Break=false; m.InHand=false; return m; }
static void Put(World& w,int n,double x,double y){ w.B[n]=Ball{}; w.B[n].P={x,y}; }
static void Shoot(Match& m,double angle,double v){ m.W.Strike(angle,v); m.W.Settle(); m.Resolve(); }
static double Toward(Vec a,Vec b){ return std::atan2(b.Y-a.Y,b.X-a.X); }

int main(){
    // --- physics ---
    { World w=Empty(); Put(w,0,-60,0); w.Strike(0,100); w.Settle(); CHECK(!w.Moving()); CHECK(w.B[0].P.X>-60); CHECK(std::fabs(w.B[0].P.Y)<.01); }
    { World w=Empty(); Put(w,0,-60,0); Put(w,1,0,0); w.Strike(0,200); w.Settle(); CHECK(w.E.FirstHit==1); CHECK(w.B[1].P.X!=0); }
    {   // draw stops shorter than stun, follow runs further
        auto Rest=[](double follow){ World w=Empty(); Put(w,0,-30,0); Put(w,1,0,0); w.Strike(0,190,follow);
            for(int i=0;i<700;i++) w.Step(1./1000); return w.B[0].P.X; };
        const double draw=Rest(-.5), stun=Rest(0), follow=Rest(.4);
        CHECK(draw<stun); CHECK(stun<follow); CHECK(draw<-8); }
    {   // cushion bounce keeps the ball on the table and loses speed
        World w=Empty(); Put(w,0,40,0); w.Strike(1.5707963,300);
        for(int i=0;i<250;i++) w.Step(1./1000);
        CHECK(w.B[0].V.Y<0); CHECK(Len(w.B[0].V)<300); CHECK(std::fabs(w.B[0].P.Y)<=HalfW-R+.01); }
    {   // side spin changes the rebound, mirrored for the other side
        auto Along=[](double side){ World w=Empty(); Put(w,0,40,0); w.Strike(1.5707963,250,0,side);
            for(int i=0;i<300;i++) w.Step(1./1000); return w.B[0].P.X-40; };
        CHECK(std::fabs(Along(0))<.01); CHECK(std::fabs(Along(.4))>1); CHECK(std::fabs(Along(.4)+Along(-.4))<.05); }
    for(int h=0;h<6;h++){   // every pocket accepts a straight pot, gentle and firm
        for(double v:{130.,420.}){
            World w=Empty(); const Vec aim=Holes()[h].Aim;
            const Vec in=Unit(aim-Vec{h%3==0?-40.:h%3==2?40.:0.,0});
            Put(w,0,aim.X-in.X*35,aim.Y-in.Y*35); w.Strike(Toward(w.B[0].P,aim),v); w.Settle();
            CHECK(w.B[0].Down); CHECK(w.B[0].Pocket==h); }
    }
    // nothing escapes the table across many hard breaks, and balls never overlap at rest
    for(unsigned seed=1;seed<=120;seed++){
        World w; w.Rack(seed); w.Strike((int(seed%11)-5)*.004,900,0,(int(seed%3)-1)*.3); CHECK(w.Settle()<30);
        for(int i=0;i<16;i++){ if(w.B[i].Down) continue;
            CHECK(std::fabs(w.B[i].P.X)<HalfL+CushionW && std::fabs(w.B[i].P.Y)<HalfW+CushionW);
            for(int j=i+1;j<16;j++) if(!w.B[j].Down) CHECK(Len(w.B[i].P-w.B[j].P)>2*R-.15); } }
    { World w; w.Rack(3); CHECK(Len(w.B[8].P-Vec{FootSpot+2*(2*R)*.866,0})<.1); CHECK(!w.Moving()); }
    // --- rules ---
    { Match m=Table(); Put(m.W,0,-40,0); Put(m.W,1,20,30); Shoot(m,3.14159265,60); CHECK(m.Turn==1 && m.InHand); }  // missed everything
    { Match m=Table(); Put(m.W,0,0,0); Put(m.W,1,30,0); Put(m.W,9,-30,20); m.Of[0]=Group::Stripes; m.Of[1]=Group::Solids;
      Shoot(m,0,200); CHECK(m.Turn==1 && m.InHand); }                                                              // wrong ball
    { Match m=Table(); Put(m.W,0,-20,0); Put(m.W,1,0,0); Put(m.W,9,50,20); Shoot(m,0,30); CHECK(m.InHand); }        // no rail
    {   // open table: potting a stripe assigns groups and keeps the turn
        Match m=Table(); const Vec aim=Holes()[5].Aim, u=Unit(aim-Vec{60,20});
        Put(m.W,9,aim.X-u.X*15,aim.Y-u.Y*15); Put(m.W,1,-50,-20);
        const Vec ghost=m.W.B[9].P-u*(2*R), c=ghost-u*25; Put(m.W,0,c.X,c.Y);
        m.W.Strike(Toward(c,ghost),120,-.3); m.W.Settle(); m.Resolve();
        CHECK(m.W.B[9].Down); CHECK(m.Of[0]==Group::Stripes); CHECK(m.Of[1]==Group::Solids); CHECK(m.Turn==0 && !m.InHand); }
    // eight early loses, eight after clearing wins, scratch on the eight loses
    for(int Case=0;Case<3;Case++){
        Match m=Table(); m.Of[0]=Group::Solids; m.Of[1]=Group::Stripes; if(Case==1) Put(m.W,1,-50,-20); Put(m.W,9,-60,20);
        const Vec aim=Holes()[5].Aim, u=Unit(aim-Vec{70,28});
        Put(m.W,8,aim.X-u.X*14,aim.Y-u.Y*14);
        const Vec ghost=m.W.B[8].P-u*(2*R), c=ghost-u*25; Put(m.W,0,c.X,c.Y);
        m.W.Strike(Toward(c,ghost),Case==2?330:110,Case==2?.5:-.3); m.W.Settle();
        CHECK(m.W.B[8].Down); CHECK(m.W.B[0].Down==(Case==2)); m.Resolve(); CHECK(m.Winner==(Case==0?0:1)); }
    { Match m=Table(); m.Break=true; m.W.E={}; m.W.E.FirstHit=8; m.W.E.Potted={8}; m.W.B[8].Down=true; m.Resolve();
      CHECK(m.Winner<0); CHECK(!m.W.B[8].Down); }                                                                  // eight on the break is spotted
    // --- AI: two computer players must finish frames ---
    int finished=0, fouls=0, shots=0, pots=0;
    for(unsigned seed=1;seed<=4;seed++){
        Match m; m.New(seed,seed%2); Thinker t;
        for(int n=0;n<150 && m.Winner<0;n++){
            t.Plan(m); while(!t.Think(m,64)){}
            if(t.Best.Place){ m.W.B[0]=Ball{}; m.W.B[0].P=t.Best.Cue; }
            m.W.Strike(t.Best.Angle,t.Best.Speed); m.W.Settle(1./400,20);
            pots+=int(m.W.E.Potted.size()); m.Resolve(); fouls+=m.InHand; shots++;
        }
        finished+=m.Winner>=0;
    }
    std::printf("AI frames finished %d/4, shots %d, balls potted %d, fouls %d\n",finished,shots,pots,fouls);
    CHECK(finished==4); CHECK(fouls*4<shots);
    std::printf("POOL OK: %d checks\n",Checks);
}
