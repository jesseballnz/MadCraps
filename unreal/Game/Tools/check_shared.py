"""Extended manager scenarios using the same headless harness as check_session."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
helper=Path(__file__).with_name('check_session.py')
exec(helper.read_text().split('with tempfile.TemporaryDirectory()')[0])
code=code.split('int main(){')[0]+'''#include "Players.h"
int main(){
 using Z=ECrapsBetZone; using M=ACrapsTableManager;
 M a; assert(!a.PlaceBet(Z::Come,10,0));assert(!a.PlaceBet(Z::PassLineOdds,10,0));
 a.PlaceBet(Z::PassLine,10,0); a.SubmitRoll(2,2);assert(a.PlaceBet(Z::PassLineOdds,30,0));assert(!a.PlaceBet(Z::PassLineOdds,5,0));
 a.PlaceBet(Z::Come,10,0);a.SubmitRoll(3,3);assert(!a.RemoveBet(Z::ComeOn6));assert(a.PlaceBet(Z::ComeOdds6,50,0));
 a.PlaceBet(Z::Come,10,0);a.SubmitRoll(2,4);assert(a.GetTotalWagered()==50 && a.PlayerBalance==1020);a.SubmitRoll(2,2);assert(a.PlayerBalance==1130 && a.GetTotalWagered()==10);
 assert(a.PlaceBet(Z::ComeOdds6,10,0));a.SubmitRoll(1,5);assert(a.PlayerBalance==1150 && a.ActiveBets.empty());
 M b;b.PlaceBet(Z::Buy4,20,0);b.SubmitRoll(1,3);assert(b.PlayerBalance==1039);b.PlaceBet(Z::Lay10,40,0);b.SubmitRoll(3,4);assert(b.PlayerBalance==1058);
 M c; c.PlaceBet(Z::Small,5,0);c.PlaceBet(Z::Tall,5,0);c.PlaceBet(Z::AllNumbers,5,0);
 for(int n=2;n<=12;n++) if(n!=7) c.SubmitRoll(n/2,n-n/2);
 assert(c.PlayerBalance==2050 && c.ActiveBets.empty());
 M f;f.PlaceBet(Z::Fire,5,0);for(int n:{4,5,6,8,9,10})for(int i=0;i<2;i++) f.SubmitRoll(n/2,n-n/2); f.SubmitRoll(2,2);f.SubmitRoll(3,4);assert(f.PlayerBalance==5995);
 int tests=0;
 for(int d=1;d<=6;d++)for(int e=1;e<=6;e++){
  M h;int offset=0;for(int x=1;x<=6;x++)for(int y=x;y<=6;y++){
    auto zone=Z(int(Z::Hop11)+offset++);assert(h.PlaceBet(zone,5,0));
    h.LastDieA=d;h.LastDieB=e;assert(h.CalculatePayout(h.ActiveBets.back(),d+e,0)==((std::min(d,e)==x&&std::max(d,e)==y)?(d==e?155:80):-5));tests++;
  }
  h.SubmitRoll(d,e);assert(h.ActiveBets.empty());
  for(auto z:{Z::Horn,Z::Horn2,Z::Horn3,Z::Horn11,Z::Horn12,Z::World,Z::CE,Z::Any7,Z::AnyCraps,Z::Aces,Z::AceDeuce,Z::Yo,Z::Boxcars,Z::ThreeWaySeven,Z::Buffalo,Z::BuffaloYo}){
   M p;assert(p.PlaceBet(z,20,0));p.SubmitRoll(d,e);assert(p.ActiveBets.empty() && p.PlayerBalance>=980);tests++;
  }
 }
 M seats[4]; Players::Mind minds[4];int shooter=0;int round=0;
 for(int n:{7,11,2,4,4,6,8,7,5,7,9,7,10,7,6,7}){
  int prev=seats[0].CurrentPoint;
  for(int j=0;j<4;j++){
   auto& t=seats[j];minds[j].Decide(t,j,shooter==j+1);float before=t.PlayerBalance+t.GetTotalWagered();
   t.SubmitRoll(n/2,n-n/2);minds[j].Observe(t.PlayerBalance+t.GetTotalWagered()-before);
   assert(t.PlayerBalance>=0 && t.CurrentPoint==seats[0].CurrentPoint && t.RollCount==round+1);
  }
  shooter=Players::Next(shooter,n==7&&prev);round++;if(round<8)assert(shooter==0);if(round==8)assert(shooter==1);
 }
 assert(shooter==0 && seats[0].PlayerBalance!=seats[2].PlayerBalance);
 std::cout<<tests<<" hop/prop checks, travelling contracts, odds, buy/lay, bonuses and "<<round<<" shared throws passed"<<std::endl;
}'''
with TemporaryDirectory() as d:
 src=Path(d)/'shared.cpp';src.write_text(code);out=Path(d)/'shared';run(['clang++','-std=c++17','-I',repo/'unreal/Game/Source/MadCraps',src,'-o',out],check=True);run([out],check=True)
