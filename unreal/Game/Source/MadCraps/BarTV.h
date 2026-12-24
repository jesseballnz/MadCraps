#pragma once
#include "CoreMinimal.h"
class UMaterialInterface; class UMediaPlayer; class UMediaTexture; class AActor;
// Live racing channel for the sports bar. Streams Trackside over HLS through Unreal's Electra player.
namespace BarTV {
void Start(AActor* Owner,int Channel);
UMediaTexture* Texture(int Channel=1);
bool Playing(int Channel=1);
void Stop();
}
