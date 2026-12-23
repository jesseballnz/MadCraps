"""Run real manager method bodies with the Unreal actor/collection boundary stubbed."""
import re,tempfile,subprocess
from pathlib import Path
repo=Path(__file__).resolve().parents[3]
plugin=repo/'unreal/MadCrapsRules/Source/MadCrapsRules'
s=(plugin/'Private/CrapsTableManager.cpp').read_text()
types=(plugin/'Public/CrapsTableTypes.h').read_text()
code='''#include <algorithm>
#include <vector>
#include <cassert>
#include <cmath>
#include <iostream>
using int32=int;
#define UE_LOG(...)
struct FMath{static bool IsFinite(float x){return std::isfinite(x);}static int Clamp(int n,int a,int b){return std::clamp(n,a,b);}};
template<class T>struct List:std::vector<T>{void Add(T x){this->push_back(x);}int Num(){return this->size();}void RemoveAt(int i){this->erase(this->begin()+i);}template<class F>void RemoveAll(F f){this->erase(std::remove_if(this->begin(),this->end(),f),this->end());}template<class F>bool ContainsByPredicate(F f){return std::any_of(this->begin(),this->end(),f);}};
'''
for name in ['ECrapsBetZone','ECrapsOutcome']:
 body=types.split('enum class '+name)[1].split('};')[0];code+='enum class '+name+'{'+','.join(re.findall(r'^\s*(\w+)\s+UMETA',body,re.M))+'};\n'
code+='''struct FCrapsBet{ECrapsBetZone Zone;float Amount;int TargetNumber;bool bActive;};
struct FCrapsRollResolution{int DieA,DieB,Total,PointAfterRoll;ECrapsOutcome Outcome;float TotalPayout;List<FCrapsBet> WinningBets,LosingBets;};
struct Stub{template<class...T>void Broadcast(T...){}void SnapToFaces(int,int){}Stub *DiceA=nullptr,*DiceB=nullptr;void PlaceBet(ECrapsBetZone,float){}void RemoveBet(ECrapsBetZone){}void OnRollResult(FCrapsRollResolution){} };
struct ACrapsTableManager{
Stub *TableActor=nullptr,OnBetPlaced,OnBetRemoved,OnRollResolved,OnPointChanged;
float PlayerBalance=1000, MinBet=5,MaxBet=5000;int CurrentPoint=0,LastDieA=0,LastDieB=0,RollCount=0;
List<FCrapsBet> ActiveBets;FCrapsRollResolution LastResolution;
'''
for name in ['PlaceBet','RemoveBet','GetTotalWagered','SubmitRoll','ResolveRollInternal','CalculatePayout','IsBetRemovable']:
 m=re.search(r'^\w+ ACrapsTableManager::'+name+r'\(.*?^}',s,re.M|re.S);code+=m.group().replace('ACrapsTableManager::','')+'\n'
code+='''};
int main(){
 using Z=ECrapsBetZone;ACrapsTableManager s;
 assert(s.PlaceBet(Z::PassLine,10,0));s.SubmitRoll(3,4);assert(s.PlayerBalance==1010 && s.ActiveBets.empty());
 s.SubmitRoll(3,4);assert(s.PlayerBalance==1010);
 s.PlaceBet(Z::PassLine,10,0);s.SubmitRoll(2,4);assert(s.CurrentPoint==6 && !s.RemoveBet(Z::PassLine) && !s.PlaceBet(Z::PassLine,10,0));
 s.SubmitRoll(4,4);assert(s.CurrentPoint==6 && s.GetTotalWagered()==10);s.SubmitRoll(3,3);assert(s.PlayerBalance==1020 && s.CurrentPoint==0);
 s.PlaceBet(Z::DontPass,10,0);s.SubmitRoll(6,6);assert(s.PlayerBalance+s.GetTotalWagered()==1020 && s.ActiveBets.size()==1);
 s.SubmitRoll(3,5);s.PlaceBet(Z::HardWay6,10,0);s.SubmitRoll(1,6);assert(s.PlayerBalance==1020 && s.ActiveBets.empty() && s.CurrentPoint==0);
 s.PlaceBet(Z::Field,5,0);s.PlaceBet(Z::Field,25,0);assert(s.RemoveBet(Z::Field) && s.GetTotalWagered()==5);s.SubmitRoll(6,6);assert(s.PlayerBalance==1035 && s.ActiveBets.empty());
 s.PlaceBet(Z::HardWay6,10,0);s.SubmitRoll(2,4);assert(s.PlayerBalance==1025 && s.ActiveBets.empty());s.PlaceBet(Z::HardWay6,10,0);s.SubmitRoll(3,3);assert(s.PlayerBalance==1115 && s.ActiveBets.empty());
 assert(!s.PlaceBet(Z::Field,1200,0) && !s.PlaceBet(Z::Field,NAN,0));
 std::cout<<"Session checks passed: "<<s.RollCount<<" throws, final balance "<<s.PlayerBalance<<std::endl;
}'''
with tempfile.TemporaryDirectory() as d:
 src=Path(d)/'session.cpp';src.write_text(code);out=Path(d)/'test';subprocess.run(['clang++','-std=c++17',src,'-o',out],check=True);subprocess.run([out],check=True)
