#include "../Source/MadCraps/Cards.h"
#include "../Source/MadCraps/Roulette.h"
#include <cstdio>
static Cards::Card C(int Rank, int Suit){ return {Rank,Suit}; }
int main(){
    Cards::Card Royal[5]={C(14,0),C(13,0),C(12,0),C(11,0),C(10,0)};
    Cards::Card Quads[5]={C(14,0),C(14,1),C(14,2),C(14,3),C(13,1)};
    Cards::Card Wheel[5]={C(14,1),C(2,0),C(3,2),C(4,3),C(5,0)};
    Cards::Card Six[5]={C(6,1),C(2,0),C(3,2),C(4,3),C(5,0)};
    if(Cards::Score5(Royal)<=Cards::Score5(Quads)) return 2;
    if(Cards::Score5(Wheel)>=Cards::Score5(Six)) return 3;
    if((Cards::Score5(Wheel)>>20)!=4) return 4;
    Cards::Card Hole[4]={C(14,2),C(13,2),C(12,2),C(11,2)};
    Cards::Card Board[5]={C(2,2),C(3,2),C(9,0),C(8,1),C(4,3)};
    const int Omaha=Cards::BestOmaha(Hole,Board);
    if((Omaha>>20)==5) return 5;
    Cards::Card Pair[2]={C(14,0),C(14,1)};
    Cards::Card Dry[5]={C(9,2),C(8,3),C(2,0),C(4,1),C(6,2)};
    if((Cards::BestHoldem(Pair,Dry)>>20)!=1) return 6;
    long long back=0;
    for(int i=0;i<Wheel::Pockets;i++){
        const int Result=Wheel::Order[i];
        back += 1+Wheel::Profit(Wheel::Red,0,Result);
    }
    for(int k=0;k<3;k++) for(int n=0;n<38;n++){
        const bool dozen=n>12*k && n<=12*(k+1);
        const bool column=n>=1 && n<=36 && n%3==(k+1)%3;
        if(Wheel::Profit(Wheel::Dozen,k,n)!=(dozen?2:-1)) return 10;
        if(Wheel::Profit(Wheel::Column,k,n)!=(column?2:-1)) return 11;
    }
    if(back!=36) return 7;
    if(Wheel::Profit(Wheel::Straight,17,17)!=35) return 8;
    if(Wheel::Profit(Wheel::Straight,37,0)!=-1) return 9;
    std::printf("poker and wheel checks passed, red return %lld/38\n", back);
    return 0;
}
