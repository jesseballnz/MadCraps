from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
helper=Path(__file__).with_name('check_session.py');exec(helper.read_text().split('with tempfile.TemporaryDirectory()')[0])
code=code.split('int main(){')[0]+'''#include "Players.h"
#include <random>
#include <set>
int main(){
 using Z=ECrapsBetZone; using Table=ACrapsTableManager;
 int count[4]={},multi[4]={},high[4]={};std::mt19937 rng(915);
 for(int round=0;round<100;round++){
 Table seats[4]{}; Players::Mind minds[4];int shooter=0;
 for(int j=0;j<100;j++){
 for(int i=0;i<4;i++){
  auto& s=seats[i];const float equity=s.PlayerBalance+s.GetTotalWagered();
  minds[i].Decide(s,i,shooter==i+1);auto up=s.GetTotalWagered();minds[i].Decide(s,i,shooter==i+1);
  assert(s.PlayerBalance>=0 && std::abs(s.PlayerBalance+up-equity)<.005 && up==s.GetTotalWagered());
  std::set<Z> plans;for(auto b:s.ActiveBets)plans.insert(b.Zone);
  if(j==0)assert(plans.size()>=2);
  if(s.CurrentPoint && equity>400){count[i]++;multi[i]+=plans.size()>=2;high[i]=std::max(high[i],int(plans.size()));}
 }
 int a=1+rng()%6,b=1+rng()%6;if(!round && j<4){a=2;b=j==0?2:j==1?4:j==2?6:3;}
 for(int i=0;i<4;i++){
  auto& s=seats[i];float before=s.PlayerBalance+s.GetTotalWagered();s.SubmitRoll(a,b);minds[i].Observe(s.PlayerBalance+s.GetTotalWagered()-before);
  assert(s.CurrentPoint==seats[0].CurrentPoint && s.PlayerBalance>=0);
 }
 if(round==0 && j==2){assert(minds[1].InsideHits==1);assert(minds[3].PressStep==1);}
 shooter=Players::Next(shooter,seats[0].LastResolution.Outcome==ECrapsOutcome::SevenOut);
 }}
 for(int i=0;i<4;i++){std::cout<<i<<": multiple active spots "<<multi[i]<<"/"<<count[i]<<" funded point rounds; peak "<<high[i]<<std::endl;assert(high[i]>=4 && multi[i]>.95*count[i]);}
}'''
with TemporaryDirectory() as d:
 src=Path(d)/'players.cpp';src.write_text(code);out=Path(d)/'test';run(['clang++','-std=c++17','-I',repo/'unreal/Game/Source/MadCraps',src,'-o',out],check=True);run([out],check=True)
