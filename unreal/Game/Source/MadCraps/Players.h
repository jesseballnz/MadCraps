#pragma once
// A seat sees only its own rack, outstanding bets and previous settlements.
// Never pass the next dice values into a betting decision.
namespace Players {
struct Mind {
    int Streak=0;
    float Net=0;
    void Observe(float Result) {
        Net=Result;
        if(Result>.001f) Streak=Streak<0?1:Streak+1;
        if(Result<-.001f) Streak=Streak>0?-1:Streak-1;
    }
    template<class Table> void Decide(Table& S,int Style,bool Shooter) const {
        using Z=ECrapsBetZone;
        auto Has=[&](Z Zone){for(const auto& B:S.ActiveBets) if(B.Zone==Zone) return true;return false;};
        const float Unit=S.PlayerBalance<150 || Streak<=-2 ? 5.f : Style==3 && Streak>=2 ? 25.f : 10.f;
        auto Add=[&](Z Zone,float Amount){if(!Has(Zone) && Amount<=S.PlayerBalance) S.PlaceBet(Zone,Amount,0);};
        if(!S.CurrentPoint){
            if(Style==2) Add(Z::DontPass,Unit);
            else if(Shooter || Style!=1) Add(Z::PassLine,Unit);
            if(Style==3 && Streak>0) Add(Z::Horn11,5);
            return;
        }
        if(Style==0){ if(Has(Z::PassLine)) Add(Z::PassLineOdds,Unit); }
        if(Style==1){ Add(Z::Place6,Unit==5?6:12);Add(Z::Place8,Unit==5?6:12); }
        if(Style==2){ if(Has(Z::DontPass)) Add(Z::DontPassOdds,Unit*2); else Add(Z::Lay4,Unit*2); }
        if(Style==3){ Add(Z::Place9,Unit); if(Streak>=0) Add(Z::HardWay8,5); if(Streak>0) Add(Z::Field,Unit); }
    }
};
inline int Next(int Seat,bool SevenOut){return SevenOut?(Seat+1)%5:Seat;}
}
