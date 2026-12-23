#pragma once
// Decisions happen between throws. Each mind sees its own settled ticket only.
namespace Players {
struct Mind {
    int Streak=0, LastDecision=-1, PressStep=0, InsideHits=0;
    float Net=0;
    void Observe(float Result){
        Net=Result;
        if(Result>.001f) Streak=Streak<0?1:Streak+1;
        if(Result<-.001f) Streak=Streak>0?-1:Streak-1;
    }
    template<class Table> void Decide(Table& S,int Style,bool Shooter){
        using Z=ECrapsBetZone;
        if(LastDecision==S.RollCount) return;
        LastDecision=S.RollCount;
        const bool SevenOut=S.RollCount>0 && S.LastResolution.Outcome==ECrapsOutcome::SevenOut;
        if(SevenOut){PressStep=0;InsideHits=0;}
        const float Equity=S.PlayerBalance+S.GetTotalWagered();
        const float Unit=Equity<400 || Streak<=-3 ? 5.f:10.f;
        const float Cap=Equity*(Style==3?.27f:Style==2?.19f:.22f);
        auto Up=[&](Z Zone){float A=0;for(const auto& B:S.ActiveBets) if(B.Zone==Zone) A+=B.Amount;return A;};
        auto Won=[&](Z Zone){if(!S.RollCount)return false;for(const auto& B:S.LastResolution.WinningBets) if(B.Zone==Zone)return true;return false;};
        auto Set=[&](Z Zone,float Target,bool Required=false){
            const float Add=Target-Up(Zone);
            if(Add>=5 && Add<=S.PlayerBalance && (Required || S.GetTotalWagered()+Add<=Cap)) S.PlaceBet(Zone,Add,0);
        };
        const bool Dark=Style==2;
        const Z Line=Dark?Z::DontPass:Z::PassLine;
        const int Numbers[]={4,5,6,8,9,10};
        const Z Inside[]={Z::Place5,Z::Place6,Z::Place8,Z::Place9};
        if(!S.CurrentPoint){
            // Pull place bets down between points rather than working into a come-out seven.
            for(auto Spot:Inside) while(Up(Spot)>0 && S.RemoveBet(Spot)){}
            if(!Up(Line)) Set(Line,Shooter && S.PlayerBalance<Unit?5:Unit,Shooter);
            if(Style==0) Set(Z::Fire,5);
            if(Style==1){Set(Z::Small,5);Set(Z::Tall,5);}
            if(Style==2 && !Up(Z::DontComeOn4)) Set(Z::Lay4,20);
            if(Style==3){Set(Z::Horn11,5);Set(Z::AllNumbers,5);}
            return;
        }
        if(Style==0 || Dark){
            // Cal builds three positive contracts. Ray lays odds and adds one dark contract.
            if(Dark) while(Up(Z::Lay4)>0 && S.RemoveBet(Z::Lay4)){}
            if(Up(Line)) Set(Dark?Z::DontPassOdds:Z::PassLineOdds,Up(Line)*(Dark?3:2));
            int Working=0;
            for(int i=0;i<6;i++){
                const Z Flat=Z(int(Dark?Z::DontComeOn4:Z::ComeOn4)+i);
                const Z Odds=Z(int(Dark?Z::DontComeOdds4:Z::ComeOdds4)+i);
                if(Up(Flat)<=0) continue;
                ++Working;
                const float Multiple=Dark?(Numbers[i]==5||Numbers[i]==9?3:2):2;
                Set(Odds,Up(Flat)*Multiple);
            }
            if(Working<(Dark?1:2)) Set(Dark?Z::DontCome:Z::Come,Unit);
        }else if(Style==1){
            // Jo collects the inside, regresses after two hits and keeps the remainder working.
            for(auto Spot:Inside) if(Won(Spot)) ++InsideHits;
            const int Scale=InsideHits>=2||Equity<400?1:2;
            const int N[]={5,6,8,9};
            for(int i=0;i<4;i++){
                const Z Zone=Inside[i];
                const float Target=(N[i]==S.CurrentPoint)?0.f:float((i==1||i==2?6:5)*Scale);
                if(Up(Zone)>Target) while(Up(Zone)>0 && S.RemoveBet(Zone)){}
                Set(Zone,Target);
            }
            Set(Z::PassLineOdds,Up(Line));
        }else{
            // Liv presses a winning inside spread on alternate hits, then collects.
            for(auto Zone:Inside) if(Won(Zone) && PressStep<6) ++PressStep;
            const int Level=Equity<400?1:2+(PressStep+1)/2;
            Set(Z::Field,5.f*Level);Set(Z::Place5,5.f*Level);
            Set(Z::Place6,6.f*Level);Set(Z::Place8,6.f*Level);
            if(Streak>=0) {Set(Z::HardWay6,5);Set(Z::HardWay8,5);}
        }
    }
};
inline int Next(int Seat,bool SevenOut){return SevenOut?(Seat+1)%5:Seat;}
}
