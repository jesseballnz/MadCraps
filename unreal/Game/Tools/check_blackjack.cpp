// Standalone rules test:
//   clang++ -std=c++17 -I ../Source/MadCraps check_blackjack.cpp -o /tmp/bj && /tmp/bj
#include "BlackjackRules.h"
#include <cmath>
#include <cstdio>
using namespace Blackjack21;
static int Bad=0, Checks=0;
#define CHECK(x) do{ ++Checks; if(!(x)){ ++Bad; std::printf("FAIL line %d: %s\n",__LINE__,#x); } }while(0)
enum { J=11, Q=12, K=13, A=14 };
static Cards::Card R(int Rank){ return {Rank,0}; }
// Player alone: the order is player, dealer up, player, dealer hole, then draws.
static Table Solo(std::initializer_list<int> Ranks){
    Table T; T.UseSideSeats=false;
    std::vector<Cards::Card> Next; for(int N:Ranks) Next.push_back(R(N));
    T.Stack(Next); return T;
}
static bool Near(float X,float Y){ return std::fabs(X-Y)<.001f; }

int main(){
    { Hand H; H.Held={{R(A),0},{R(6),1}}; CHECK(H.Count().Value==17 && H.Count().Soft);
      H.Held.push_back({R(K),2}); CHECK(H.Count().Value==17 && !H.Count().Soft);
      H.Held={{R(A),0},{R(A),1},{R(9),2}}; CHECK(H.Count().Value==21 && H.Count().Soft); }
    { Table T; CHECK(int(T.Shoe.size())==312);
      int Per[15]={}; for(auto C:T.Shoe) ++Per[C.Rank]; for(int N=2;N<=14;++N) CHECK(Per[N]==24); }
    { auto T=Solo({A,9,K,7}); float Rack=1000; CHECK(T.Deal(10,Rack));
      CHECK(T.State==Phase::Settled && T.Mine[0].Result==Outcome::Blackjack && Near(Rack,1015)); }
    { auto T=Solo({10,9,9,8}); float Rack=1000; T.Deal(10,Rack); CHECK(T.State==Phase::Player && Near(Rack,990));
      CHECK(T.Stand(Rack)); CHECK(T.Mine[0].Result==Outcome::Win && Near(Rack,1010)); }
    { // Dealer stands on soft 17.
      auto T=Solo({10,6,8,A,5}); float Rack=1000; T.Deal(10,Rack); T.Stand(Rack);
      CHECK(T.Dealer.Held.size()==2 && T.Dealer.Count().Value==17 && T.Mine[0].Result==Outcome::Win); }
    { // Dealer hits 16 and busts.
      auto T=Solo({10,10,7,6,K}); float Rack=1000; T.Deal(10,Rack); T.Stand(Rack);
      CHECK(T.Dealer.Bust() && T.Mine[0].Result==Outcome::Win && Near(Rack,1010)); }
    { // Bust loses at once and the dealer does not draw.
      auto T=Solo({10,6,6,10,K}); float Rack=1000; T.Deal(10,Rack); CHECK(T.Hit(Rack));
      CHECK(T.State==Phase::Settled && T.Mine[0].Result==Outcome::Bust && T.Dealer.Held.size()==2 && Near(Rack,990)); }
    { auto T=Solo({6,10,5,8,10}); float Rack=1000; T.Deal(10,Rack); CHECK(T.CanDouble(Rack)); CHECK(T.Double(Rack));
      CHECK(T.Mine[0].Held.size()==3 && Near(T.Mine[0].Bet,20) && T.Mine[0].Result==Outcome::Win && Near(Rack,1020)); }
    { // Split eights, double after split, then stand.
      auto T=Solo({8,6,8,10, 3,10, 10, 9}); float Rack=1000; T.Deal(10,Rack); CHECK(T.CanSplit(Rack)); CHECK(T.Split(Rack));
      CHECK(T.Mine.size()==2 && T.Mine[0].Count().Value==11 && T.CanDouble(Rack)); T.Double(Rack);
      CHECK(T.State==Phase::Player && T.Active==1 && T.Mine[1].Count().Value==18); T.Stand(Rack);
      // dealer 16 draws 9 and busts
      CHECK(T.State==Phase::Settled && T.Dealer.Count().Value==25 && Near(Rack,1030)); }
    { // Split aces: one card each, no further action, 21 is not a blackjack.
      auto T=Solo({A,9,A,8,K,9}); float Rack=1000; T.Deal(10,Rack); T.Split(Rack);
      CHECK(T.State==Phase::Settled && T.Mine.size()==2 && T.Mine[0].Held.size()==2 && T.Mine[1].Held.size()==2);
      CHECK(T.Mine[0].Result==Outcome::Win && !T.Mine[0].Natural() && Near(T.Mine[0].Paid,20)); }
    { // Ten-value cards of different rank split; four hands is the limit.
      auto T=Solo({K,7,Q,10, J,10,10,10,10}); float Rack=1000; T.Deal(10,Rack);
      CHECK(T.Split(Rack)); CHECK(T.Split(Rack)); CHECK(T.Split(Rack)); CHECK(T.Mine.size()==4); CHECK(!T.CanSplit(Rack)); }
    { // Insurance wins: pays 2:1 and the main bet loses.
      auto T=Solo({10,A,9,K}); float Rack=1000; T.Deal(20,Rack); CHECK(T.State==Phase::Insurance);
      CHECK(!T.Hit(Rack)); CHECK(T.Insure(true,Rack));
      CHECK(T.State==Phase::Settled && T.Mine[0].Result==Outcome::Lose && Near(T.InsurancePaid,30) && Near(Rack,1000)); }
    { // Insurance loses when there is no dealer blackjack; play carries on.
      auto T=Solo({10,A,9,7}); float Rack=1000; T.Deal(20,Rack); T.Insure(true,Rack);
      CHECK(T.State==Phase::Player && Near(Rack,970)); T.Stand(Rack);
      CHECK(T.Mine[0].Result==Outcome::Win && Near(Rack,1010)); }
    { // Dealer peeks under a ten: no chance to double into a natural.
      auto T=Solo({5,K,6,A}); float Rack=1000; T.Deal(10,Rack);
      CHECK(T.State==Phase::Settled && Near(Rack,990) && !T.CanDouble(Rack)); }
    { auto T=Solo({A,A,K,Q}); float Rack=1000; T.Deal(10,Rack); T.Insure(false,Rack);
      CHECK(T.Mine[0].Result==Outcome::Push && Near(Rack,1000)); }
    { auto T=Solo({10,10,8,8}); float Rack=1000; T.Deal(10,Rack); T.Stand(Rack);
      CHECK(T.Mine[0].Result==Outcome::Push && Near(Rack,1000)); }
    { // Limits and short racks.
      Table T; float Rack=12; CHECK(!T.Deal(4,Rack)); CHECK(!T.Deal(501,Rack)); CHECK(!T.Deal(25,Rack));
      auto U=Solo({8,6,8,10}); float Small=10; U.Deal(10,Small); CHECK(!U.CanSplit(Small) && !U.CanDouble(Small) && U.CanHit()); }
    { // Long random play: money is conserved, the shoe reshuffles, every round ends.
      Table T(99); float Rack=100000; double Ledger=100000; int Stuck=0, Naturals=0, Splits=0, Rounds=200000;
      for(int N=0;N<Rounds;++N){
          if(Rack<5000){ Ledger+=100000-Rack; Rack=100000; }
          const float Bet=float(5+5*(T.Random()%20)); const float Before=Rack;
          if(!T.Deal(Bet,Rack)){ ++Stuck; break; }
          if(T.State==Phase::Insurance) T.Insure(T.Random()&1,Rack);
          int Guard=0;
          while(T.State==Phase::Player && Guard++<80){
              const auto Pick=T.Random()%4;
              if(Pick==0 && T.CanSplit(Rack)){ T.Split(Rack); ++Splits; }
              else if(Pick==1 && T.CanDouble(Rack)) T.Double(Rack);
              else if(Pick==2 && T.CanHit()) T.Hit(Rack);
              else T.Stand(Rack);
          }
          if(T.State!=Phase::Settled){ ++Stuck; break; }
          float Staked=T.Insurance, Back=T.InsurancePaid;
          for(const auto& H:T.Mine){ Staked+=H.Bet; Back+=H.Paid; Naturals+=H.Result==Outcome::Blackjack; }
          if(!Near(Rack,Before-Staked+Back)){ ++Stuck; break; }
          Ledger+=Back-Staked;
          if(T.Dealer.Count().Value<17){ bool Live=false; for(auto&H:T.Mine) Live|=!H.Bust()&&!H.Natural();
              for(int S:{0,2}) Live|=!T.Side[S].Bust()&&!T.Side[S].Natural(); if(Live){++Stuck;break;} }
      }
      CHECK(Stuck==0); CHECK(std::fabs(Ledger-Rack)<1); CHECK(T.Shuffles>100); CHECK(Splits>100);
      std::printf("soak: %d rounds, %d shuffles, %d splits, naturals %.2f%%\n",Rounds,T.Shuffles,Splits,100.*Naturals/Rounds); }
    std::printf("blackjack rules: %d checks, %d failed\n",Checks,Bad);
    return Bad!=0;
}
