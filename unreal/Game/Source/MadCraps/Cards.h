#pragma once
#include <algorithm>
#include <cstdint>
// Standard deck and showdown. Higher score wins. A wheel is a five-high straight.
namespace Cards {
struct Card { int Rank=0, Suit=0; };
inline bool operator==(Card A, Card B){ return A.Rank==B.Rank && A.Suit==B.Suit; }
struct Deck {
    Card C[52];
    int N=0;
    void Reset(){
        N=0;
        for(int Rank=2; Rank<=14; ++Rank) for(int Suit=0; Suit<4; ++Suit) C[N++]={Rank,Suit};
    }
    template<class Rng> Card Draw(Rng& Next){
        const int Index=int(Next()%uint64_t(N));
        const Card Out=C[Index];
        C[Index]=C[--N];
        return Out;
    }
};
inline int Score5(const Card Hand[5]){
    int Count[15]{}, Suit[4]{}, Ranks[5];
    for(int i=0;i<5;i++){ Count[Hand[i].Rank]++; Suit[Hand[i].Suit]++; Ranks[i]=Hand[i].Rank; }
    std::sort(Ranks,Ranks+5,[](int A,int B){return A>B;});
    const bool Flush=Suit[0]==5||Suit[1]==5||Suit[2]==5||Suit[3]==5;
    int Unique[5], Used=0;
    for(int i=0;i<5;i++) if(!i || Ranks[i]!=Ranks[i-1]) Unique[Used++]=Ranks[i];
    bool Straight=false; int High=0;
    if(Used==5 && Unique[0]-Unique[4]==4){ Straight=true; High=Unique[0]; }
    if(Used==5 && Unique[0]==14 && Unique[1]==5 && Unique[4]==2){ Straight=true; High=5; }
    auto Pack=[](int Cat,int A,int B=0,int C=0,int D=0,int E=0){
        return (Cat<<20)|(A<<16)|(B<<12)|(C<<8)|(D<<4)|E;
    };
    int By[5][4]{}, Many[5]{};
    for(int Rank=14; Rank>=2; --Rank) if(Count[Rank]) By[Count[Rank]][Many[Count[Rank]]++]=Rank-2;
    if(Straight && Flush) return Pack(8, High==5?3:High-2);
    if(Many[4]) return Pack(7, By[4][0], By[1][0]);
    if(Many[3] && Many[2]) return Pack(6, By[3][0], By[2][0]);
    if(Flush) return Pack(5, Ranks[0]-2, Ranks[1]-2, Ranks[2]-2, Ranks[3]-2, Ranks[4]-2);
    if(Straight) return Pack(4, High==5?3:High-2);
    if(Many[3]) return Pack(3, By[3][0], By[1][0], By[1][1]);
    if(Many[2]>=2) return Pack(2, std::max(By[2][0],By[2][1]), std::min(By[2][0],By[2][1]), By[1][0]);
    if(Many[2]) return Pack(1, By[2][0], By[1][0], By[1][1], By[1][2]);
    return Pack(0, Ranks[0]-2, Ranks[1]-2, Ranks[2]-2, Ranks[3]-2, Ranks[4]-2);
}
inline int BestHoldem(const Card Hole[2], const Card Board[5]){
    Card All[7]={Hole[0],Hole[1],Board[0],Board[1],Board[2],Board[3],Board[4]};
    int Best=0;
    for(int SkipA=0; SkipA<7; ++SkipA) for(int SkipB=SkipA+1; SkipB<7; ++SkipB){
        Card Hand[5]; int N=0;
        for(int i=0;i<7;i++) if(i!=SkipA && i!=SkipB) Hand[N++]=All[i];
        Best=std::max(Best, Score5(Hand));
    }
    return Best;
}
inline int BestOmaha(const Card Hole[4], const Card Board[5]){
    int Best=0;
    for(int A=0;A<4;A++) for(int B=A+1;B<4;B++)
        for(int C=0;C<5;C++) for(int D=C+1;D<5;D++) for(int E=D+1;E<5;E++){
            const Card Hand[5]={Hole[A],Hole[B],Board[C],Board[D],Board[E]};
            Best=std::max(Best, Score5(Hand));
        }
    return Best;
}
inline const char* Category(int Score){
    static const char* Names[]={"high card","pair","two pair","three of a kind","straight","flush","full house","four of a kind","straight flush"};
    return Names[(Score>>20)&15];
}
}
