#include "BarTV.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "StreamMediaSource.h"
#include "MediaSoundComponent.h"
#include "MediaPlayerOptions.h"
#include "GameFramework/Actor.h"
namespace BarTV {
static TWeakObjectPtr<UMediaPlayer> Player[2];
static TWeakObjectPtr<UMediaTexture> Tex[2];
static TWeakObjectPtr<UStreamMediaSource> Source[2];
static TWeakObjectPtr<UMediaSoundComponent> Sound[2];
static TWeakObjectPtr<AActor> Root;
static float Quiet[2]={0,0};
static bool bWanted[2]={false,false};
static int Heard=1;
static int Idx(int Channel){ return Channel==2?1:0; }
UMediaTexture* Texture(int Channel){ return Tex[Idx(Channel)].Get(); }
bool Playing(int Channel){ const int I=Idx(Channel); return Player[I].IsValid() && Player[I]->IsPlaying(); }
void Stop(){ for(auto& P:Player) if(P.IsValid()) P->Close(); }
void Hear(int Channel){
    Heard=Channel;          // 0 silences both, for the app screen
    for(int I=0;I<2;I++) if(Sound[I].IsValid()) Sound[I]->SetVolumeMultiplier(I+1==Heard?0.9f:0.f);
}
static void Open(int I){
    if(!Player[I].IsValid()||!Root.IsValid()) return;
    auto* Src=NewObject<UStreamMediaSource>(Root.Get());
    Src->StreamUrl=FString::Printf(TEXT("https://video.trackside.co.nz/HLS/Trackside%d/master.m3u8"),I+1);
    Src->AddToRoot();
    if(Source[I].IsValid()) Source[I]->RemoveFromRoot();
    Source[I]=Src;
    FMediaPlayerOptions Opt; Opt.SetAllAsOptional();
    Opt.PlayOnOpen=EMediaPlayerOptionBooleanOverride::Enabled;
    Opt.Loop=EMediaPlayerOptionBooleanOverride::Enabled;
    Opt.SeekTimeType=EMediaPlayerOptionSeekTimeType::Ignored;   // live edge, not the start of the window
    const bool Ok=Player[I]->OpenSourceWithOptions(Src,Opt);
    Player[I]->SetLooping(true);
    UE_LOG(LogTemp,Display,TEXT("BarTV open Trackside%d ok=%d"),I+1,Ok?1:0);
}
void Start(AActor* Owner,int Channel){
    if(!Owner) return;
    Root=Owner;
    const int I=Idx(Channel); bWanted[I]=true;
    if(!Player[I].IsValid()){
        auto* P=NewObject<UMediaPlayer>(Owner); P->PlayOnOpen=true; P->SetLooping(true); P->AddToRoot();
        auto* T=NewObject<UMediaTexture>(Owner); T->SetMediaPlayer(P); T->AutoClear=false; T->UpdateResource(); T->AddToRoot();
        auto* Snd=NewObject<UMediaSoundComponent>(Owner);
        Snd->SetupAttachment(Owner->GetRootComponent());
        Snd->SetRelativeLocation(FVector(0,-1500,80));
        Snd->SetMediaPlayer(P);
        Snd->RegisterComponent();
        if(I==1) Snd->SetActive(false);   // one commentary track, not both at once
        Player[I]=P; Tex[I]=T; Sound[I]=Snd;
    }
    if(!Playing(Channel)) Open(I);
}
void Tick(float Dt){
    for(int I=0;I<2;I++){
        if(!bWanted[I]||!Player[I].IsValid()) continue;
        auto* P=Player[I].Get();
        if(P->IsPlaying()||P->IsPreparing()||P->IsBuffering()||P->IsConnecting()){ Quiet[I]=0; continue; }
        Quiet[I]+=Dt;
        if(Quiet[I]>=2.f){ Quiet[I]=0; UE_LOG(LogTemp,Display,TEXT("BarTV reopen Trackside%d"),I+1); Open(I); }
    }
}
}
