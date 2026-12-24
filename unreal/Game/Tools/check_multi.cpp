#include "../Source/MadCraps/Roulette.h"
#include <cassert>
#include <cstdio>
int main(){
 using namespace Wheel;
 for(int n=0;n<38;n++){
  Ticket t;float rack=1000;
  assert(!t.Start());
  assert(t.Add(Straight,25,10,rack)&&t.Add(Straight,25,25,rack));
  assert(t.Add(Red,0,10,rack)&&t.Add(Dozen,2,10,rack)&&t.Add(Straight,37,10,rack));
  assert(t.Add(Column,0,10,rack)&&rack==925);
  assert(!t.Add(Red,0,1000,rack));
  assert(t.Take(Straight,25,rack)&&rack==950&&t.Start());
  assert(!t.Take(Red,0,rack)&&!t.Add(Red,0,10,rack));t.Clear(rack);assert(rack==950);
  int expected=360*(n==25)+360*(n==37)+20*IsRed(n)+30*(n>=25&&n<=36)+30*(n<=36&&n%3==1);
  assert(t.Settle(n,rack)==expected&&rack==950+expected);
  assert(!t.Total&&!t.Settle(n,rack)&&rack==950+expected);
  assert(t.Add(Red,0,500,rack));t.Clear(rack);t.Clear(rack);assert(rack==950+expected);
 }
 puts("38 multi-bet results, refunds, spin lock and duplicate settlement passed");
}
