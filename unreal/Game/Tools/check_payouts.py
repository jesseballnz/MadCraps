"""Compile the manager payout method without UE and cross-check the native engine."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import re
repo=Path(__file__).resolve().parents[3]
plugin=repo/'unreal/MadCrapsRules/Source/MadCrapsRules'
s=(plugin/'Private/CrapsTableManager.cpp').read_text()
method=s[s.index('float ACrapsTableManager::CalculatePayout'):s.index('bool ACrapsTableManager::IsBetRemovable')]
types=(plugin/'Public/CrapsTableTypes.h').read_text().split('enum class ECrapsBetZone')[1].split('};')[0]
zones=re.findall(r'^\s*(\w+)\s+UMETA',types,re.M)
code='''#include "RulesEngine.h"
#include <cmath>
#include <iostream>
using int32=int;
enum class ECrapsBetZone {'''+','.join(zones)+'''};
struct FCrapsBet {ECrapsBetZone Zone;float Amount;int TargetNumber;};
struct ACrapsTableManager {int LastDieA, LastDieB;float CalculatePayout(const FCrapsBet&,int,int) const;};
'''+method+'''
int main(){
 using namespace madcraps; using T=BetType;using Z=ECrapsBetZone;
 RulesEngine engine; int total=0;
 struct Pair{Z zone;T bet;int target;};
 const Pair pairs[]={{Z::PassLine,T::PassLine,0},{Z::DontPass,T::DontPass,0},{Z::Field,T::Field,0},
 {Z::Place4,T::Place,4},{Z::Place5,T::Place,5},{Z::Place6,T::Place,6},{Z::Place8,T::Place,8},{Z::Place9,T::Place,9},{Z::Place10,T::Place,10},
 {Z::HardWay4,T::Hardway,4},{Z::HardWay6,T::Hardway,6},{Z::HardWay8,T::Hardway,8},{Z::HardWay10,T::Hardway,10}};
 for(int p:{0,4,5,6,8,9,10}) for(int a=1;a<=6;a++)for(int b=1;b<=6;b++)for(auto x:pairs)for(int chip:{5,10,25,100}){
  ACrapsTableManager m{a,b};
  double got=m.CalculatePayout({x.zone,float(chip),0},a+b,p);
  double net=engine.resolveBetsOnRoll({Bet{x.bet,double(chip),x.target}},{a,b},p).at(0).net;
  double expected=net>0?net+chip:net;
  if(std::abs(got-expected)>.0001){std::cerr<<"mismatch zone "<<int(x.zone)<<" point "<<p<<" roll "<<a<<b<<" : "<<got<<" vs "<<expected<<std::endl;return 1;}
  ++total;
 }
 std::cout<<total<<" payout comparisons passed"<<std::endl;
}'''
with TemporaryDirectory() as d:
 src=Path(d)/'check.cpp';src.write_text(code);binary=Path(d)/'test';rules=repo/'rules/src'
 run(['clang++','-std=c++17','-I',rules,rules/'RulesEngine.cpp',src,'-o',binary],check=True)
 run([binary],check=True)
