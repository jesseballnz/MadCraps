#pragma once
// Eight-ball. Pub rules: no called pockets; every foul gives ball in hand.
#include "PoolPhysics.h"
namespace PoolSim {
enum class Group { Open, Solids, Stripes };
inline Group GroupOf(int n){ return n>=1&&n<=7?Group::Solids:n>=9&&n<=15?Group::Stripes:Group::Open; }

struct Match {
    World W;
    int Turn=0, Winner=-1;
    Group Of[2]={Group::Open,Group::Open};
    bool Break=true, InHand=true;
    const char* Note="Break";

    void New(unsigned Seed,int Breaker=0){ *this=Match{}; Turn=Breaker; W.Rack(Seed); }
    int Left(Group g) const { int n=0; for(int i=1;i<16;i++) if(i!=8 && !W.B[i].Down && GroupOf(i)==g) n++; return n; }
    bool OnEight(int p) const { return Of[p]!=Group::Open && Left(Of[p])==0; }
    bool Legal(int ball) const {          // may the shooter strike this ball first?
        if(ball<=0||ball>15||W.B[ball].Down) return false;
        if(Break) return true;
        if(Of[Turn]==Group::Open) return ball!=8;
        return OnEight(Turn)?ball==8:GroupOf(ball)==Of[Turn];
    }
    // Judge the shot whose events are in W.E. Call once, after everything has stopped.
    void Resolve(){
        const Events& E=W.E;
        const bool wasBreak=Break, onEight=OnEight(Turn);
        const Group mine=Of[Turn];
        bool scratch=false, eight=false, solids=false, stripes=false;
        int firstObject=0;
        for(int n:E.Potted){
            if(n==0) scratch=true; else if(n==8) eight=true;
            else { if(!firstObject) firstObject=n; (GroupOf(n)==Group::Solids?solids:stripes)=true; }
        }
        const char* foul=nullptr;
        if(scratch) foul="Scratch";
        else if(E.FirstHit<0) foul="Missed every ball";
        else if(!wasBreak){
            const bool wrong=mine==Group::Open?E.FirstHit==8:onEight?E.FirstHit!=8:GroupOf(E.FirstHit)!=mine;
            if(wrong) foul="Wrong ball first";
            else if(E.Potted.empty() && !E.RailAfterContact) foul="No cushion after contact";
        }else if(E.Potted.empty() && E.RailBalls<4) foul="Soft break";
        Break=false; InHand=false;
        if(eight){
            if(wasBreak) W.Spot(8);
            else{
                const bool good=onEight && !foul;
                Winner=good?Turn:1-Turn;
                Note=good?"Eight ball down. Game!":!onEight?"Eight potted early. Loss of frame":"Foul on the eight. Loss of frame";
                return;
            }
        }
        if(scratch){ W.B[0]=Ball{}; W.B[0].P={HeadString,0};
            for(int k=0;k<400 && !W.Free(W.B[0].P);k++) W.B[0].P={HeadString-(k%20)*2.,((k/20+1)/2)*(k/20%2?1.:-1.)*6.}; }
        if(foul){ Turn=1-Turn; InHand=true; Note=foul; return; }
        bool keep=false;
        if(wasBreak) keep=!E.Potted.empty();                 // table stays open after the break
        else if(mine==Group::Open){
            if(firstObject){
                Of[Turn]=GroupOf(firstObject); Of[1-Turn]=Of[Turn]==Group::Solids?Group::Stripes:Group::Solids;
                Note=Of[Turn]==Group::Solids?"Solids it is":"Stripes it is"; return;
            }
        }else keep=mine==Group::Solids?solids:stripes;
        if(!keep){ Turn=1-Turn; Note=wasBreak?"Dry break":"No pot"; }
        else Note=wasBreak?"Good break. Table is open":"Nice pot. Shoot again";
    }
};
}
