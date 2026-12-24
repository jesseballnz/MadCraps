#include "PokerGame.h"
#include <cstdio>
#include <cmath>
int main(){int bad=0;
 for(int k=0;k<3;k++){float rack=1000;Poker::Game g(7+k);g.Kind=k;int hands=0;
  for(int h=0;h<400&&rack>=10;h++){ g.Act(0,rack,10);int guard=0;
   while(g.Stage!=7&&guard++<60){ if(g.Stage==5){g.Act(4+h%5,rack,10);g.Act(0,rack,10);} else if(g.Stage==0)break;
    else if(h%4==0&&g.RaiseBy&&guard<3)g.Act(3,rack,10); else if(h%7==0)g.Act(1,rack,10); else g.Act(2,rack,10);}
   if(g.Stage!=7){bad++;printf("stuck kind=%d hand=%d stage=%d\n",k,h,g.Stage);break;}
   float sum=rack+g.Stack[1]+g.Stack[2]+g.Stack[3]; if(std::fabs(sum-4000)>0.01||g.Pot!=0){bad++;printf("money kind=%d hand=%d sum=%.0f pot=%d\n",k,h,sum,g.Pot);break;}
   hands++;}
  printf("kind %d: %d hands, rack %.0f, money conserved\n",k,hands,rack);}
 return bad;}
