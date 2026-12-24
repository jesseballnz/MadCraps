#pragma once
#include "Cards.h"
#include <random>
#include <string>
#include <vector>

namespace Poker {
struct Game {
    int Kind=0, Stage=0, Visible=0;
    Cards::Card Hand[4][5]{}, Board[5]{};
    bool Folded[4]{}, Discard[5]{};
    int Pot=0, Due=0, RaiseBy=0;
    float Stack[4]={0,1000,1000,1000};
    std::string Message="Deal to ante", Action[4]{};
    bool Reveal=false;
    std::vector<std::pair<int,int>> Log; // (seat, 0 fold 1 check 2 call 3 bet 4 raise)

    Game() = default;
    explicit Game(unsigned Seed) : Random(Seed) {}

    void Act(int Input,float& Rack,int Unit){
        Stack[0]=Rack;
        if(Stage==0 || Stage==7){
            if(Input==9 || Input==10){
                Kind=(Kind+(Input==9?2:1))%3;
                ClearTable();
                Message="Deal to ante";
            } else if(Input==0){
                if(Unit<=0 || Unit>100000000 || Rack<Unit){ Message="Not enough for ante"; return; }
                if(Stack[1]<Unit && Stack[2]<Unit && Stack[3]<Unit){ Message="No opponents at this stake"; return; }
                ClearTable();
                Chip=Unit;
                Pack.Reset();
                for(int P=0;P<4;++P){
                    Folded[P]=Stack[P]<Chip;
                    if(!Folded[P]) Pay(P,Chip);
                    Action[P]=Folded[P]?"Out":"Ante";
                }
                for(int I=0;I<(Kind==0?2:Kind==1?4:5);++I)
                    for(int P=0;P<4;++P) if(!Folded[P]) Hand[P][I]=Pack.Draw(Random);
                Begin(1);
                Run();
            }
        } else if(Input==1){
            Fold(0);
            Run();
        } else if(Stage==5){
            if(Input>=4 && Input<=8) Discard[Input-4]=!Discard[Input-4];
            else if(Input==0){ DrawCards(); Run(); }
        } else if(Input==0 || Input==2 || Input==3){
            if(Stack[0]<Due){ Message="Restore rack to call or fold"; return; }
            RaiseBy=Limit();
            if(Input==3 && !RaiseBy) return;
            Bet(0,Input==3?RaiseBy:0);
            Run();
        }
        Rack=Stack[0];
    }

private:
    std::mt19937 Random{std::random_device{}()};
    Cards::Deck Pack;
    int Chip=1, Paid[4]{}, Target=0, Raises=0, Pending=0, NextSeat=1;

    void ClearTable(){
        Stage=Visible=Pot=Due=RaiseBy=0;
        Reveal=false;
        for(auto& Row:Hand) for(auto& C:Row) C={};
        for(auto& C:Board) C={};
        for(auto& D:Discard) D=false;
        for(int P=0;P<4;++P){ Folded[P]=false; Action[P].clear(); Paid[P]=0; }
    }
    int Live() const {
        int Mask=0;
        for(int P=0;P<4;++P) if(!Folded[P]) Mask|=1<<P;
        return Mask;
    }
    void Begin(int Street){
        Stage=Street;
        Target=Raises=Due=RaiseBy=0;
        for(int& Amount:Paid) Amount=0;
        Pending=Live();
        NextSeat=1;
    }
    void Pay(int P,int Amount){ Stack[P]-=Amount; Pot+=Amount; Paid[P]+=Amount; }
    // Limit each street to two increases and each increase to the shortest live stack.
    int Limit() const {
        if(Raises>=2) return 0;
        int Amount=Chip;
        for(int P=0;P<4;++P) if(!Folded[P]){
            const float Free=Stack[P]-(Target-Paid[P]);
            if(Free<Amount) Amount=Free>0?int(Free):0;
        }
        return Amount;
    }
    void Fold(int P){ Log.push_back({P,0}); Folded[P]=true; Pending&=~(1<<P); Action[P]="Fold"; }
    void Bet(int P,int Extra){
        const int Call=Target-Paid[P];
        Log.push_back({P,Extra?(Raises?4:3):(Call?2:1)});
        if(Extra){ Target+=Extra; ++Raises; Pending=Live(); }
        Pay(P,Call+Extra);
        Pending&=~(1<<P);
        Action[P]=Extra?(Raises==1?"Bet":"Raise"):(Call?"Call":"Check");
    }
    int Score(int P) const {
        if(Kind==2) return Cards::Score5(Hand[P]);
        if(Visible==5) return Kind?Cards::BestOmaha(Hand[P],Board):Cards::BestHoldem(Hand[P],Board);
        // Flop and turn: enumerate only exposed cards, enforcing Omaha's two-hole rule.
        Cards::Card All[8];
        const int Holes=Kind?4:2, N=Holes+Visible;
        for(int I=0;I<N;++I) All[I]=I<Holes?Hand[P][I]:Board[I-Holes];
        int Best=0;
        for(int A=0;A<N-4;++A) for(int B=A+1;B<N-3;++B)
        for(int C=B+1;C<N-2;++C) for(int D=C+1;D<N-1;++D) for(int E=D+1;E<N;++E){
            if(Kind && (B>=Holes || C<Holes)) continue;
            Cards::Card Five[]={All[A],All[B],All[C],All[D],All[E]};
            Best=std::max(Best,Cards::Score5(Five));
        }
        return Best;
    }
    int Strength(int P) const {
        if(Kind!=2 && !Visible){
            int Best=0;
            for(int I=0;I<(Kind?4:2);++I) for(int J=0;J<I;++J){
                const auto A=Hand[P][I], B=Hand[P][J];
                Best=std::max(Best,2*(A.Rank+B.Rank)+(A.Rank==B.Rank?38:0)
                    +(A.Suit==B.Suit?9:0)+(std::abs(A.Rank-B.Rank)==1?6:0));
            }
            return Best;
        }
        const int Value=Score(P);
        return 5+((Value>>16)&15)*2+25*(Value>>20);
    }
    void Decide(int P){
        // Tight, loose and aggressive seats have different calling and bluff thresholds.
        const int Power=Strength(P), Roll=int(Random()%100), Call=Target-Paid[P];
        const int Pressure=Call?int(60.0*Call/(Pot+Call)):0;
        if(Call && Power+Roll/2 < (P==1?54:P==2?30:41)+Pressure){ Fold(P); return; }
        const int Extra=Limit();
        const bool Push=Power+Roll/2>(P==3?65:P==2?88:94) || Roll<(P==3?9:2);
        Bet(P,Push?Extra:0);
    }
    void DrawCards(){
        for(int P=0;P<4;++P) if(!Folded[P]){
            int Counts[15]{}, High=0;
            for(auto C:Hand[P]){ ++Counts[C.Rank]; High=std::max(High,C.Rank); }
            const int Category=Score(P)>>20;
            int Drawn=0;
            for(int I=0;I<5;++I){
                const int Rank=Hand[P][I].Rank;
                if(P==0?Discard[I]:(Category<4 && Counts[Rank]==1 && (Category || Rank!=High))){
                    Hand[P][I]=Pack.Draw(Random); ++Drawn;
                }
            }
            Action[P]="Draw "+std::to_string(Drawn);
        }
        for(auto& D:Discard) D=false;
        Begin(6);
    }
    void Finish(bool Show){
        int Best=-1, Count=0, Winners=0;
        for(int P=0;P<4;++P) if(!Folded[P]){
            const int Value=Show?Score(P):0;
            if(Value>Best){ Best=Value; Count=Winners=0; }
            if(Value==Best){ ++Count; Winners|=1<<P; }
        }
        // Split whole chips; assign odd chips in seat order starting left of the button.
        int Odd=Pot%Count;
        for(int I=1;I<=4;++I){
            const int P=I%4;
            if(!(Winners&(1<<P))) continue;
            const int Award=Pot/Count+(Odd>0?1:0);
            if(Odd>0) --Odd;
            Stack[P]+=Award;
            Action[P]="Won "+std::to_string(Award);
            Message=Count>1?((Winners&1)?"You split":"Split pot"):(P==0?"You win":"Seat "+std::to_string(P+1)+" wins");
        }
        Message+=" "+std::to_string(Pot);
        if(Show) Message+=std::string(" - ")+Cards::Category(Best);
        Stage=7; Reveal=Show; Pot=Due=RaiseBy=0;
    }
    // Run clockwise until the human owes a decision or the hand ends.
    void Run(){
        while(true){
            const int Active=Live();
            if(!(Active&(Active-1))){ Finish(false); return; }
            if(Stage==5){ DrawCards(); continue; } // human folded during selection
            if(!Pending){
                if(Stage==4 || Stage==6){ Finish(true); return; }
                if(Kind==2){
                    if(Folded[0]){ DrawCards(); continue; }
                    Stage=5; Due=RaiseBy=0; Message="Select discards, then draw"; return;
                }
                const int To=Visible?Visible+1:3;
                while(Visible<To) Board[Visible++]=Pack.Draw(Random);
                Begin(Stage+1);
                continue;
            }
            const int P=NextSeat;
            NextSeat=(NextSeat+1)%4;
            if(!(Pending&(1<<P))) continue;
            if(P){ Decide(P); continue; }
            Due=Target-Paid[0]; RaiseBy=Limit();
            Message=Due?"Call "+std::to_string(Due)+" or fold":"Check";
            if(RaiseBy) Message+=" / raise "+std::to_string(RaiseBy);
            return;
        }
    }
};
}
