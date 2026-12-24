#include "BarTV.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "StreamMediaSource.h"
#include "MediaSoundComponent.h"
#include "GameFramework/Actor.h"
namespace BarTV {
static TWeakObjectPtr<UMediaPlayer> Player;
static TWeakObjectPtr<UMediaTexture> Tex;
static TWeakObjectPtr<UStreamMediaSource> Source;
UMediaTexture* Texture(){ return Tex.Get(); }
bool Playing(){ return Player.IsValid() && Player->IsPlaying(); }
void Stop(){ if(Player.IsValid()) Player->Close(); }
void Start(AActor* Owner,int Channel)
{
    if(!Player.IsValid()){
        auto* P=NewObject<UMediaPlayer>(Owner); P->SetLooping(false); P->PlayOnOpen=true;
        auto* T=NewObject<UMediaTexture>(Owner); T->SetMediaPlayer(P); T->AutoClear=true; T->UpdateResource();
        Player=P; Tex=T;
    }
    auto* Src=NewObject<UStreamMediaSource>(Owner);
    Src->StreamUrl=FString::Printf(TEXT("https://video.trackside.co.nz/HLS/Trackside%d/master.m3u8"),Channel);
    Source=Src;
    const bool Ok=Player->OpenSource(Src);
    UE_LOG(LogTemp,Display,TEXT("BarTV open Trackside%d ok=%d"),Channel,Ok);
}
}
