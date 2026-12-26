#pragma once
// Rico's pool brain: ghost-ball candidates, each tried on a copy of the table with the real physics.
// Think() does a few trials per call so the game never stalls.
#include "PoolRules.h"
namespace PoolSim {
struct Shot { double Angle=0, Speed=250; Vec Cue; bool Place=false; double Score=-1e9; };

struct Thinker {
    std::vector<Shot> Trials; size_t Next=0, Potting=0; Shot Best;
    static bool Clear(const World& W,Vec a,Vec b,int skip1,int skip2){
        const Vec ab=b-a; const double l=Dot(ab,ab); if(l<1e-6) return true;
        for(int i=0;i<16;i++){
            if(i==skip1||i==skip2||W.B[i].Down) continue;
            const double t=std::clamp(Dot(W.B[i].P-a,ab)/l,0.,1.);
            if(Len(W.B[i].P-(a+ab*t))<2*R-.1) return false;
        }
        return true;
    }
    void Plan(const Match& M){
        Trials.clear(); Next=0; Potting=0; Best=Shot{};
        const World& W=M.W;
        if(M.Break){
            for(double off:{0.,7.,-7.,14.}) for(double v:{780.,860.}){
                Shot s; s.Place=true; s.Cue={HeadString-2,off};
                const Vec to=Vec{FootSpot,off*.04}-s.Cue;
                s.Angle=std::atan2(to.Y,to.X); s.Speed=v; Trials.push_back(s);
            }
            Potting=Trials.size(); return;
        }
        struct Line { Vec Cue,Ghost; double Ease; };
        std::vector<Line> Lines;
        for(int n=1;n<16;n++){
            if(!M.Legal(n)) continue;
            for(int h=0;h<6;h++){
                const Vec p=W.B[n].P, to=Holes()[h].Aim-p; const double d2=Len(to);
                const Vec u=Unit(to), ghost=p-u*(2*R);
                if(!Clear(W,p,Holes()[h].Aim,0,n)) continue;
                if(M.InHand){
                    for(double back:{18.,32.,55.}){
                        const Vec cue=ghost-u*back;
                        if(W.Free(cue) && Clear(W,cue,ghost,0,n)) { Lines.push_back({cue,ghost,500-d2-back}); break; }
                    }
                }else{
                    const Vec c=W.B[0].P; const double d1=Len(ghost-c);
                    const double cut=Dot(Unit(ghost-c),u);
                    if(cut<.2 || !Clear(W,c,ghost,0,n)) continue;
                    Lines.push_back({c,ghost,cut*cut*400-d1*.5-d2*.8});
                }
            }
        }
        std::sort(Lines.begin(),Lines.end(),[](const Line& a,const Line& b){return a.Ease>b.Ease;});
        if(Lines.size()>12) Lines.resize(12);
        for(const auto& l:Lines) for(double v:{170.,270.,430.}) for(double nudge:{0.,.006,-.006}){
            Shot s; s.Cue=l.Cue; s.Place=M.InHand;
            s.Angle=std::atan2(l.Ghost.Y-l.Cue.Y,l.Ghost.X-l.Cue.X)+nudge; s.Speed=v;
            Trials.push_back(s);
        }
        Potting=Trials.size();
        // Escapes and safeties: fan round the table so a legal hit is found even when snookered.
        for(int k=0;k<144;k++){
            Shot s; s.Cue=W.B[0].P; s.Angle=k*6.283185307/144; s.Speed=k%2?230:380;
            Trials.push_back(s);
        }
    }
    double Judge(const Match& M,const Shot& s) const {
        Match T=M;
        if(s.Place){ T.W.B[0]=Ball{}; T.W.B[0].P=s.Cue; }
        const int me=T.Turn;
        T.W.Strike(s.Angle,s.Speed);
        T.W.Settle(1./400,20);
        const int potted=int(T.W.E.Potted.size());
        T.Resolve();
        if(T.Winner>=0) return T.Winner==me?10000:-10000;
        double score=0;
        if(T.InHand) score-=600;
        else if(T.Turn==me) score+=300+potted*25;
        if(T.Of[me]!=Group::Open && M.Of[me]!=Group::Open) score+=(M.Left(M.Of[me])-T.Left(T.Of[me]))*40;
        return score-s.Speed*.02;
    }
    // Returns true when a shot has been chosen.
    bool Think(const Match& M,int Budget){
        while(Budget-->0 && Next<Trials.size()){
            if(Next==Potting && Best.Score>250){ Next=Trials.size(); break; }   // a pot works; skip the safeties
            Shot s=Trials[Next++]; s.Score=Judge(M,s);
            if(s.Score>Best.Score) Best=s;
        }
        return Next>=Trials.size();
    }
};
}
