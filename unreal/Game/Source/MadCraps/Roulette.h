#pragma once
#include <cstdint>
#include <vector>
// American double-zero wheel, in physical pocket order. 37 means 00.
// Even-money bets lose on 0 and 00. A $1 red bet returns $36 across 38 pockets: 94.7368%.
namespace Wheel {
static constexpr int Pockets=38;
static constexpr int Order[Pockets]={
    0,28,9,26,30,11,7,20,32,17,5,22,34,15,3,24,36,13,1,37,
    27,10,25,29,12,8,19,31,18,6,21,33,16,4,23,35,14,2
};
enum Kind { Straight, Red, Black, Odd, Even, Low, High, Dozen, Column };
inline bool Green(int N){ return N==0 || N==37; }
inline bool IsRed(int N){
    switch(N){
    case 1: case 3: case 5: case 7: case 9: case 12: case 14: case 16: case 18:
    case 19: case 21: case 23: case 25: case 27: case 30: case 32: case 34: case 36: return true;
    default: return false;
    }
}
inline int Profit(Kind Bet, int Pick, int Result){
    if(Bet==Straight) return Pick==Result?35:-1;
    if(Green(Result)) return -1;
    switch(Bet){
    case Red: return IsRed(Result)?1:-1;
    case Black: return !IsRed(Result)?1:-1;
    case Odd: return Result%2?1:-1;
    case Even: return Result%2==0?1:-1;
    case Low: return Result<=18?1:-1;
    case High: return Result>=19?1:-1;
    case Dozen: return (Result-1)/12==Pick?2:-1;
    case Column: return (Result-1)%3==Pick?2:-1;
    default: return -1;
    }
}
struct Ticket {
    struct Chip { Kind Type; int Pick, Value; };
    std::vector<Chip> Chips;
    bool Locked=false;
    int Total=0;
    bool Add(Kind type,int pick,int value,float& rack){
        if(Locked || value<=0 || rack<value)return false;
        Chips.push_back({type,pick,value});Total+=value;rack-=value;return true;
    }
    bool Take(Kind type,int pick,float& rack){
        if(Locked)return false;
        for(int i=int(Chips.size())-1;i>=0;--i){
            const auto c=Chips[i];if(c.Type!=type||c.Pick!=pick)continue;
            rack+=c.Value;Total-=c.Value;Chips.erase(Chips.begin()+i);return true;
        }
        return false;
    }
    void Clear(float& rack){if(!Locked){rack+=Total;Total=0;Chips.clear();}}
    bool Start(){if(Locked||Chips.empty())return false;Locked=true;return true;}
    int Settle(int result,float& rack){
        if(!Locked)return 0;
        int paid=0;
        for(const auto& c:Chips)paid+=c.Value*(1+Profit(c.Type,c.Pick,result));
        rack+=paid;Locked=false;Total=0;Chips.clear();return paid;
    }
};
inline uint64_t Mix(uint64_t& S){
    S+=0x9E3779B97F4A7C15ull;
    uint64_t Z=S;
    Z=(Z^(Z>>30))*0xBF58476D1CE4E5B9ull;
    Z=(Z^(Z>>27))*0x94D049BB133111EBull;
    return Z^(Z>>31);
}
}
