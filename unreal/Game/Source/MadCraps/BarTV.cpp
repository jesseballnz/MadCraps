#include "BarTV.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "StreamMediaSource.h"
#include "MediaSoundComponent.h"
#include "GameFramework/Actor.h"
namespace BarTV {
static TWeakObjectPtr<UMediaPlayer> Player[2];
static TWeakObjectPtr<UMediaTexture> Tex[2];
static TWeakObjectPtr<UStreamMediaSource> Source[2];
static int Idx(int Channel){ return Channel==2?1:0; }
UMediaTexture* Texture(int Channel){ return Tex[Idx(Channel)].Get(); }
bool Playing(int Channel){ const int I=Idx(Channel); return Player[I].IsValid() && Player[I]->IsPlaying(); }
void Stop(){ for(auto& P:Player) if(P.IsValid()) P->Close(); }
void Start(AActor* Owner,int Channel)
{
    const int I=Idx(Channel);
    if(!Player[I].IsValid()){
        auto* P=NewObject<UMediaPlayer>(Owner); P->SetLooping(false); P->PlayOnOpen=true;
        auto* T=NewObject<UMediaTexture>(Owner); T->SetMediaPlayer(P); T->AutoClear=true; T->UpdateResource();
        Player[I]=P; Tex[I]=T;
    }
    auto* Src=NewObject<UStreamMediaSource>(Owner);
    Src->StreamUrl=FString::Printf(TEXT("https://video.trackside.co.nz/HLS/Trackside%d/master.m3u8"),I+1);
    Source[I]=Src;
    const bool Ok=Player[I]->OpenSource(Src);
    UE_LOG(LogTemp,Display,TEXT("BarTV open Trackside%d ok=%d"),I+1,Ok);
}
}
