#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include "Cards.h"
// Six-deck shoe blackjack, engine-free so it can be tested on its own.
// Dealer stands on all 17s, naturals pay 3:2, insurance pays 2:1, the dealer
// peeks under an ace or ten, double on any two cards (also after a split),
// split equal values up to four hands, split aces take one card each.
namespace Blackjack21 {

constexpr int Decks=6, ShoeSize=52*Decks, CutCard=78, MaxHands=4;
constexpr int MinBet=5, MaxBet=500;

inline int Pips(Cards::Card C){ return C.Rank==14?11:C.Rank>10?10:C.Rank; }

struct Total { int Value=0; bool Soft=false; };
struct Dealt { Cards::Card C; int Serial=0; };

enum class Phase { Betting, Insurance, Player, Settled };
enum class Outcome { Pending, Blackjack, Win, Push, Lose, Bust };

struct Hand {
    std::vector<Dealt> Held;
    float Bet=0, Paid=0;          // Paid is stake plus winnings returned to the rack.
    bool Done=false, Doubled=false, FromSplit=false, SplitAces=false;
    Outcome Result=Outcome::Pending;
    Total Count() const {
        Total T; int Aces=0;
        for(const auto& D:Held){ T.Value+=Pips(D.C); Aces+=D.C.Rank==14; }
        while(T.Value>21 && Aces){ T.Value-=10; --Aces; }
        T.Soft=Aces>0;
        return T;
    }
    bool Natural() const { return !FromSplit && Held.size()==2 && Count().Value==21; }
    bool Bust() const { return Count().Value>21; }
};

struct Table {
    // Seats in dealing order: 0 is the dealer's left, 1 is the player.
    static constexpr int Seats=3, Me=1;
    std::vector<Cards::Card> Shoe;    // back() is the next card
    std::vector<Hand> Mine;
    Hand Side[Seats];                 // the two house players; Side[Me] unused
    Hand Dealer;
    Phase State=Phase::Betting;
    int Active=0, Serial=0, Shuffles=0;
    int HoleSerial=-1;                // serial at which the hole card turns over
    float Insurance=0, InsurancePaid=0;
    float SideBet[Seats]={25,0,10};
    bool UseSideSeats=true;
    uint64_t Seed;

    explicit Table(uint64_t InSeed=0x21C0FFEEull):Seed(InSeed){ Shuffle(); Shuffles=0; }

    uint64_t Random(){
        uint64_t Z=(Seed+=0x9E3779B97F4A7C15ull);
        Z=(Z^(Z>>30))*0xBF58476D1CE4E5B9ull; Z=(Z^(Z>>27))*0x94D049BB133111EBull;
        return Z^(Z>>31);
    }
    void Shuffle(){
        Shoe.clear();
        for(int D=0;D<Decks;++D) for(int R=2;R<=14;++R) for(int S=0;S<4;++S) Shoe.push_back({R,S});
        for(int I=int(Shoe.size())-1;I>0;--I) std::swap(Shoe[I],Shoe[Random()%uint64_t(I+1)]);
        ++Shuffles;
    }
    // Test and review aid: the listed cards come out first, in order.
    void Stack(const std::vector<Cards::Card>& Next){
        for(auto It=Next.rbegin();It!=Next.rend();++It) Shoe.push_back(*It);
    }
    void Give(Hand& H){
        if(Shoe.empty()) Shuffle();
        H.Held.push_back({Shoe.back(),Serial++});
        Shoe.pop_back();
    }
    bool InRound() const { return State==Phase::Insurance || State==Phase::Player; }
    Hand* Current(){ return State==Phase::Player && Active<int(Mine.size())?&Mine[Active]:nullptr; }

    bool Deal(float Bet,float& Rack){
        if(InRound() || Bet<MinBet || Bet>MaxBet || Bet>Rack) return false;
        if(int(Shoe.size())<CutCard) Shuffle();
        Rack-=Bet;
        Mine.assign(1,Hand()); Mine[0].Bet=Bet;
        for(int S=0;S<Seats;++S){ Side[S]=Hand(); Side[S].Bet=S==Me?0:SideBet[S]; }
        Dealer=Hand(); Active=0; Serial=0; HoleSerial=-1; Insurance=InsurancePaid=0;
        for(int Round=0;Round<2;++Round){
            for(int S=0;S<Seats;++S){
                if(S==Me) Give(Mine[0]);
                else if(UseSideSeats) Give(Side[S]);
            }
            Give(Dealer);
        }
        if(Dealer.Held[0].C.Rank==14){ State=Phase::Insurance; return true; }
        Peek(Rack);
        return true;
    }
    float InsuranceCost() const { return Mine.empty()?0:Mine[0].Bet*.5f; }
    bool Insure(bool Take,float& Rack){
        if(State!=Phase::Insurance) return false;
        if(Take){
            if(InsuranceCost()>Rack) return false;
            Insurance=InsuranceCost(); Rack-=Insurance;
        }
        Peek(Rack);
        return true;
    }
    bool CanHit(){ Hand* H=Current(); return H && !H->Done && !H->SplitAces && H->Count().Value<21; }
    bool CanStand(){ Hand* H=Current(); return H && !H->Done; }
    bool CanDouble(float Rack){ Hand* H=Current(); return H && !H->Done && !H->SplitAces && H->Held.size()==2 && H->Count().Value<21 && Rack>=H->Bet; }
    bool CanSplit(float Rack){
        Hand* H=Current();
        return H && !H->Done && !H->SplitAces && H->Held.size()==2 && int(Mine.size())<MaxHands
            && Pips(H->Held[0].C)==Pips(H->Held[1].C) && Rack>=H->Bet;
    }
    bool Hit(float& Rack){
        if(!CanHit()) return false;
        Hand& H=Mine[Active]; Give(H);
        if(H.Count().Value>=21){ H.Done=true; Advance(Rack); }
        return true;
    }
    bool Stand(float& Rack){
        if(!CanStand()) return false;
        Mine[Active].Done=true; Advance(Rack);
        return true;
    }
    bool Double(float& Rack){
        if(!CanDouble(Rack)) return false;
        Hand& H=Mine[Active];
        Rack-=H.Bet; H.Bet*=2; H.Doubled=true; Give(H); H.Done=true; Advance(Rack);
        return true;
    }
    bool Split(float& Rack){
        if(!CanSplit(Rack)) return false;
        Hand Second; Second.Bet=Mine[Active].Bet; Second.FromSplit=true;
        Rack-=Second.Bet;
        Second.Held.push_back(Mine[Active].Held.back());
        Mine[Active].Held.pop_back();
        Mine[Active].FromSplit=true;
        const bool Aces=Second.Held[0].C.Rank==14;
        Second.SplitAces=Mine[Active].SplitAces=Aces;
        Mine.insert(Mine.begin()+Active+1,Second);
        Give(Mine[Active]);
        if(Aces){
            Give(Mine[Active+1]);
            Mine[Active].Done=Mine[Active+1].Done=true;
            Advance(Rack);
        }else if(Mine[Active].Count().Value==21){ Mine[Active].Done=true; Advance(Rack); }
        return true;
    }

private:
    void Reveal(){ if(HoleSerial<0) HoleSerial=Serial++; }
    void Peek(float& Rack){
        const bool Possible=Pips(Dealer.Held[0].C)>=10;
        if(Possible && Dealer.Natural()){ Reveal(); Settle(Rack); return; }
        State=Phase::Player;
        for(int S=0;S<Me;++S) PlaySide(S);
        if(Mine[0].Natural()){ Mine[0].Done=true; Advance(Rack); }
    }
    // The house players use a plain basic strategy with their own money.
    void PlaySide(int S){
        Hand& H=Side[S];
        if(!UseSideSeats || H.Held.empty() || H.Natural()) return;
        const int Up=Pips(Dealer.Held[0].C);
        for(;;){
            const Total T=H.Count();
            if(H.Held.size()==2 && !T.Soft && (T.Value==11 || (T.Value==10 && Up<10))){
                H.Bet*=2; H.Doubled=true; Give(H); break;
            }
            const bool Draw=T.Soft?T.Value<18:(T.Value<12 || (T.Value<17 && Up>=7) || (T.Value==12 && Up<4));
            if(!Draw) break;
            Give(H);
        }
    }
    void Advance(float& Rack){
        while(Active<int(Mine.size())){
            Hand& H=Mine[Active];
            if(!H.Done){
                if(H.Held.size()==1) Give(H);
                if(H.Count().Value<21) return;
                H.Done=true;
            }
            ++Active;
        }
        for(int S=Me+1;S<Seats;++S) PlaySide(S);
        Reveal();
        bool Live=false;
        for(const auto& H:Mine) Live|=!H.Bust() && !H.Natural();
        for(int S=0;S<Seats;++S) if(S!=Me && !Side[S].Held.empty()) Live|=!Side[S].Bust() && !Side[S].Natural();
        if(Live) while(Dealer.Count().Value<17) Give(Dealer);
        Settle(Rack);
    }
    void Judge(Hand& H) const {
        const int Mineval=H.Count().Value, House=Dealer.Count().Value;
        if(H.Bust()) H.Result=Outcome::Bust;
        else if(Dealer.Natural()) H.Result=H.Natural()?Outcome::Push:Outcome::Lose;
        else if(H.Natural()) H.Result=Outcome::Blackjack;
        else if(House>21 || Mineval>House) H.Result=Outcome::Win;
        else H.Result=Mineval==House?Outcome::Push:Outcome::Lose;
        H.Paid=H.Result==Outcome::Blackjack?H.Bet*2.5f:H.Result==Outcome::Win?H.Bet*2:H.Result==Outcome::Push?H.Bet:0;
        H.Done=true;
    }
    void Settle(float& Rack){
        for(auto& H:Mine){ Judge(H); Rack+=H.Paid; }
        for(int S=0;S<Seats;++S) if(S!=Me && !Side[S].Held.empty()) Judge(Side[S]);
        InsurancePaid=Dealer.Natural()?Insurance*3:0;
        Rack+=InsurancePaid;
        State=Phase::Settled;
    }
};
}
