// clang++ -std=c++17 -O2 -Wall -Wextra -Werror unreal/Game/Tools/check_golf.cpp -o build/check_golf && build/check_golf
#include "../Source/MadCraps/GolfCore.h"
#include <cstdio>
using namespace GolfCore;
static int Bad=0;
static void Check(bool Ok,const char* What){ if(!Ok){ printf("FAIL %s\n",What); Bad++; } }
int main(){
    printf("Full-swing carry, yards (level, still air)\n%-16s","club");
    for(auto& S:Sets()) printf("%12s",S.Model); printf("\n");
    for(int c=0;c<Putter;c++){ printf("%-16s",Bag()[c].Name); for(auto& S:Sets()) printf("%12.0f",FullCarry(S,Balls()[0],c)*Yd); printf("\n"); }
    for(auto& S:Sets()) for(int c=1;c<Putter;c++) Check(FullCarry(S,Balls()[0],c)<FullCarry(S,Balls()[0],c-1)+.5,"carry falls with loft");
    auto Yards=[](int c){ return FullCarry(Sets()[2],Balls()[0],c)*Yd; };
    Check(Yards(0)>225&&Yards(0)<265,"driver carry realistic");
    Check(Yards(6)>140&&Yards(6)<170,"7 iron carry realistic");
    Check(Yards(11)>65&&Yards(11)<105,"sand wedge carry realistic");
    Check(FullCarry(Sets()[1],Balls()[0],6)>FullCarry(Sets()[3],Balls()[0],6)+4,"stronger set carries further");
    Check(Impact(Sets()[0],Balls()[3],11,1,0,Lie::Fairway).Spin>Impact(Sets()[0],Balls()[0],11,1,0,Lie::Fairway).Spin,"ball changes spin");
    for(int h:{7,8,18}){
        char Path[96]; snprintf(Path,sizeof Path,"unreal/Game/Content/Golf/pebble%d.golf",h);
        FILE* F=fopen(Path,"rb"); if(!F){Check(false,Path);continue;}
        std::vector<uint8_t> D; for(int ch;(ch=fgetc(F))!=EOF;) D.push_back(uint8_t(ch)); fclose(F);
        Course C; Check(C.Parse(D.data(),D.size()),"parse");
        printf("-- hole %d par %d card %d yd, line %.0f yd\n",C.Number,C.Par,C.CardYards,C.Length()*Yd);
        Check(std::fabs(C.Length()*Yd-C.CardYards)<12,"length near card");
        Check(C.ClassAt(C.Pin.f,C.Pin.s)==Lie::Green,"pin on green");
        V3 P=C.TeeSpot(); int Strokes=0; bool Done=false;
        const auto& Set=Sets()[2]; const auto& Ball=Balls()[0];
        while(!Done&&Strokes<10){
            const Plan N=Solve(C,Set,Ball,P); Shot B; B.P=P; const Event E=Try(C,Set,Ball,B,N.Club,N.Power,N.Aim,0,PuttRange(C,P)); Strokes++;
            printf("  %d %-15s %3.0f%% from %3.0f yd -> %-10s %.1f yd left\n",Strokes,Bag()[N.Club].Name,N.Power*100,Distance(P,C.Cup())*Yd,
                E==Event::Holed?"HOLED":E==Event::Splash?"WATER":E==Event::Out?"OUT":LieName(C.LieAt(B.P.f,B.P.s)),Distance(B.P,C.Cup())*Yd);
            Check(E!=Event::None,"shot finishes");
            if(E==Event::Holed) Done=true; else if(E==Event::Splash||E==Event::Out){P=Drop(C,B,E);Strokes++;} else P=B.P;
        }
        Check(Done&&Strokes<=C.Par+1,"playable to about par");
        for(double Err:{-1.,1.}){ Shot B; B.P=C.TeeSpot(); Check(Try(C,Set,Ball,B,0,1,0,Err,10)!=Event::None,"mishit finishes"); }
    }
    printf(Bad?"%d failures\n":"golf checks passed\n",Bad); return Bad?1:0;
}
