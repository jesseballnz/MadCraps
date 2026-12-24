#pragma once
// Original Class III-style slots. A stop is chosen uniformly on each virtual
// reel; the odds live in the strip, not in a second weighted draw. Line wins
// pay left to right. Wild substitutes for every paying symbol except scatter.
// Scatter pays on the whole window and does not substitute.
// Full enumeration (check_slots): Nugget Lights 93.0007% over 33,554,432 stops.
// Rail Bells 95.2104% over 10,648 stops. House edge is in the paytable, not a hidden second roll.
#include <cstdint>
#include <algorithm>
namespace Slots {
enum Sym : int { Wild, Seven, Bar, Bell, Plum, Orange, Lemon, Cherry, Scatter, NSym };
inline uint64_t Mix(uint64_t& s){
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z=s;
    z=(z^(z>>30))*0xBF58476D1CE4E5B9ull;
    z=(z^(z>>27))*0x94D049BB133111EBull;
    return z^(z>>31);
}
struct Lights {
    static constexpr int Reels=5, Rows=3, Stops=32, Lines=9;
    static constexpr int Line[Lines][Reels]={
        {1,1,1,1,1},{0,0,0,0,0},{2,2,2,2,2},{0,1,2,1,0},{2,1,0,1,2},
        {0,0,1,0,0},{2,2,1,2,2},{1,0,0,0,1},{1,2,2,2,1}
    };
    // Multiples of one line bet for 2, 3, 4 and 5 from the left. Zero means that length does not pay.
    static constexpr int Pay[NSym][4]={
        {7,60,240,1200},{4,36,132,432},{2,24,72,204},{1,17,48,120},
        {1,13,30,72},{1,11,23,54},{1,8,18,38},{1,7,15,31},{0,0,0,0}
    };
    // Multiples of the total stake for 0..5 scatters.
    static constexpr int ScatterPay[6]={0,0,1,6,30,120};
    static constexpr int Strip[Reels][Stops]={
        {Cherry,Lemon,Orange,Plum,Cherry,Bell,Lemon,Orange,Bar,Cherry,Lemon,Plum,Orange,Cherry,Seven,Lemon,Bell,Orange,Cherry,Plum,Lemon,Scatter,Orange,Cherry,Bar,Lemon,Plum,Orange,Cherry,Wild,Lemon,Bell},
        {Lemon,Orange,Cherry,Plum,Lemon,Bell,Orange,Cherry,Bar,Lemon,Plum,Orange,Cherry,Bell,Lemon,Seven,Orange,Cherry,Plum,Lemon,Scatter,Orange,Cherry,Bar,Lemon,Plum,Wild,Orange,Cherry,Bell,Lemon,Plum},
        {Orange,Cherry,Lemon,Plum,Orange,Bell,Cherry,Lemon,Bar,Orange,Plum,Cherry,Lemon,Orange,Bell,Cherry,Seven,Lemon,Plum,Orange,Scatter,Cherry,Lemon,Bar,Orange,Plum,Cherry,Wild,Lemon,Bell,Orange,Cherry},
        {Cherry,Orange,Lemon,Plum,Cherry,Bell,Orange,Lemon,Bar,Cherry,Plum,Orange,Lemon,Cherry,Bell,Orange,Seven,Lemon,Plum,Cherry,Scatter,Orange,Lemon,Bar,Cherry,Plum,Wild,Orange,Lemon,Bell,Cherry,Plum},
        {Lemon,Cherry,Orange,Plum,Lemon,Bell,Cherry,Orange,Bar,Lemon,Plum,Cherry,Orange,Lemon,Seven,Cherry,Bell,Orange,Lemon,Plum,Scatter,Cherry,Orange,Bar,Lemon,Plum,Cherry,Wild,Orange,Lemon,Bell,Cherry}
    };
    struct Result {
        int Window[Reels][Rows]{};
        int Stop[Reels]{};
        int LineWin[Lines]{};
        int Scatters=0;
        int Units=0; // won units of one line bet; stake is Lines units
    };
    static int At(int reel,int stop){ return Strip[reel][(stop%Stops+Stops)%Stops]; }
    static int BestLine(const int face[Reels]){
        int best=0;
        for(int target=Wild; target<Scatter; ++target){
            int run=0;
            for(int i=0;i<Reels;i++){
                const int s=face[i];
                if(s==target || (s==Wild && target!=Wild) || (s==Wild && target==Wild)) { run++; continue; }
                if(s==Wild){ run++; continue; }
                break;
            }
            if(run>=2 && Pay[target][run-2]) best=std::max(best, Pay[target][run-2]);
        }
        return best;
    }
    static Result Evaluate(const int stop[Reels]){
        Result R;
        for(int i=0;i<Reels;i++){
            R.Stop[i]=stop[i];
            for(int row=0;row<Rows;row++){
                R.Window[i][row]=At(i, stop[i]+row-1);
                if(R.Window[i][row]==Scatter) R.Scatters++;
            }
        }
        for(int n=0;n<Lines;n++){
            int face[Reels];
            for(int i=0;i<Reels;i++) face[i]=R.Window[i][Line[n][i]];
            R.LineWin[n]=BestLine(face);
            R.Units+=R.LineWin[n];
        }
        R.Units += ScatterPay[R.Scatters]*Lines;
        return R;
    }
    static Result Spin(uint64_t& rng){
        int stop[Reels];
        for(int i=0;i<Reels;i++) stop[i]=int(Mix(rng)%Stops);
        return Evaluate(stop);
    }
};
// Single-line 3-reel. Uniform stops, one payline through the middle row.
struct Bells {
    static constexpr int Reels=3, Rows=3, Stops=22;
    static constexpr int Pay[NSym][1]={
        {180},{96},{60},{38},{24},{17},{12},{7},{0}
    };
    static constexpr int Strip[Reels][Stops]={
        {Cherry,Lemon,Orange,Plum,Cherry,Bell,Lemon,Bar,Orange,Cherry,Seven,Lemon,Plum,Orange,Cherry,Bell,Lemon,Wild,Orange,Cherry,Plum,Lemon},
        {Lemon,Cherry,Orange,Plum,Lemon,Bell,Cherry,Bar,Orange,Lemon,Plum,Cherry,Seven,Orange,Lemon,Bell,Cherry,Wild,Plum,Lemon,Orange,Cherry},
        {Orange,Lemon,Cherry,Plum,Orange,Bell,Lemon,Bar,Cherry,Orange,Lemon,Plum,Cherry,Seven,Orange,Bell,Lemon,Wild,Cherry,Orange,Plum,Lemon}
    };
    struct Result { int Window[Reels][Rows]{}; int Stop[Reels]{}; int Units=0; };
    static int At(int reel,int stop){ return Strip[reel][(stop%Stops+Stops)%Stops]; }
    static Result Evaluate(const int stop[Reels]){
        Result R;
        int face[Reels];
        for(int i=0;i<Reels;i++){
            R.Stop[i]=stop[i];
            for(int row=0;row<Rows;row++) R.Window[i][row]=At(i, stop[i]+row-1);
            face[i]=R.Window[i][1];
        }
        for(int target=Wild; target<Scatter; ++target){
            int run=0;
            for(int i=0;i<Reels;i++){
                if(face[i]==target || face[i]==Wild) run++;
                else break;
            }
            if(run==3) R.Units=std::max(R.Units, Pay[target][0]);
        }
        return R;
    }
    static Result Spin(uint64_t& rng){
        int stop[Reels];
        for(int i=0;i<Reels;i++) stop[i]=int(Mix(rng)%Stops);
        return Evaluate(stop);
    }
};
}
