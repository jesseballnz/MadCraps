#include "../Source/MadCraps/Slots.h"
#include <cstdio>
#include <cstdint>
int main(){
    using L=Slots::Lights;
    using B=Slots::Bells;
    long long out=0;
    const long long n=1;
    long long spins=1;
    for(int i=0;i<L::Reels;i++) spins*=L::Stops;
    int stop[L::Reels]{};
    auto next=[&](){
        for(int i=0;i<L::Reels;i++){
            if(++stop[i]<L::Stops) return true;
            stop[i]=0;
        }
        return false;
    };
    do { out += L::Evaluate(stop).Units; } while(next());
    const double stake=double(spins)*L::Lines;
    const double rtp=out/stake;
    std::printf("lights spins=%lld return=%lld stake=%.0f rtp=%.6f\n", spins, out, stake, rtp);
    int bstop[B::Reels]{};
    long long bout=0, bspins=1;
    for(int i=0;i<B::Reels;i++) bspins*=B::Stops;
    auto bnext=[&](){
        for(int i=0;i<B::Reels;i++){
            if(++bstop[i]<B::Stops) return true;
            bstop[i]=0;
        }
        return false;
    };
    do { bout += B::Evaluate(bstop).Units; } while(bnext());
    const double brtp=double(bout)/double(bspins);
    std::printf("bells spins=%lld return=%lld rtp=%.6f\n", bspins, bout, brtp);
    uint64_t rng=1;
    int wins=0;
    for(int i=0;i<10000;i++) if(L::Spin(rng).Units) wins++;
    std::printf("sample hit-rate %.4f\n", wins/10000.0);
    if(rtp<0.90 || rtp>0.965) return 2;
    if(brtp<0.90 || brtp>0.965) return 3;
    (void)n;
    return 0;
}
