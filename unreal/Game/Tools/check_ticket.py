"""Reconcile displayed net with manager equity changes, including simultaneous wagers."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
helper=Path(__file__).with_name('check_session.py')
exec(helper.read_text().split('with tempfile.TemporaryDirectory()')[0])
code=code.split('int main(){')[0]+'''#include "Ticket.h"
int main(){
 using Z=ECrapsBetZone;using S=Ticket::Status;
 assert(Ticket::Read(5,0,true,false).State==S::Travel);
 assert(Ticket::Read(5,0,false,true).State==S::Push);
 assert(Ticket::Read(5,5,false,false).State==S::Push);
 assert(Ticket::Read(5,0,false,false).State==S::Up);
 assert(Ticket::Read(5,10,false,false).Net==5);
 assert(Ticket::Read(5,-5,false,false).Net==-5);
 int trials=0;
 for(int point:{0,4,5,6,8,9,10})for(int a=1;a<=6;a++)for(int b=1;b<=6;b++){
  ACrapsTableManager m; m.PlayerBalance=10000;
  m.PlaceBet(Z::PassLine,10,0);m.PlaceBet(Z::DontPass,10,0);
  if(point){m.SubmitRoll(point/2,point-point/2);m.PlaceBet(Z::PassLineOdds,20,0);m.PlaceBet(Z::DontPassOdds,20,0);m.PlaceBet(Z::Come,10,0);m.PlaceBet(Z::DontCome,10,0);}
  for(Z z:{Z::Field,Z::Field,Z::Horn,Z::World,Z::HardWay4,Z::Place6,Z::Buy9,Z::Lay10,Z::Any7,Z::Hop34,Z::Big8})assert(m.PlaceBet(z,10,0));
  const auto prior=m.ActiveBets;
  const double before=m.PlayerBalance+m.GetTotalWagered();m.SubmitRoll(a,b);
  double net=0;for(const auto& bet:prior) net+=Ticket::Read(bet.Amount,m.CalculatePayout(bet,a+b,point),bet.Zone==Z::Come||bet.Zone==Z::DontCome,bet.Zone==Z::DontPass&&!point&&a+b==12).Net;
  const double after=m.PlayerBalance+m.GetTotalWagered();assert(std::abs(after-before-net)<.005);++trials;
 }
 std::cout<<trials<<" mixed-bet ledger reconciliations passed"<<std::endl;
}'''
with TemporaryDirectory() as d:
 src=Path(d)/'ticket.cpp';src.write_text(code);out=Path(d)/'test';run(['clang++','-std=c++17','-I',repo/'unreal/Game/Source/MadCraps',src,'-o',out],check=True);run([out],check=True)
