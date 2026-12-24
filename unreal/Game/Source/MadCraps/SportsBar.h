#pragma once
#include "CoreMinimal.h"
class AActor;
// Sports bar: a lounge off the casino floor with live Trackside TV, a BETMAN race board and bar games.
namespace SportsBar {
void Build(AActor* Root);
void Tick(float Dt);
bool Inside();
void Toggle();                  // B key
void Leave();
FVector Eye();                  // camera position while inside
FVector Aim();                  // camera target while inside
void Look(float Yaw,float Pitch);
FString Hint();
}
