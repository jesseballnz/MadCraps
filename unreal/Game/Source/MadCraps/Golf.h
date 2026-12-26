#pragma once
// Golf bay on the sports-bar dark wall, and the holes it plays. Rules live in GolfCore.h.
#include "CoreMinimal.h"
class AActor;
class AHUD;
class UCanvas;
namespace Golf {
void Build(AActor* Root);
void Tick(float Dt);
void Enter();
void Leave();
bool Active();
// Course or bay camera. False when the bar camera should stay in charge.
bool Camera(FVector& Eye, FRotator& Aim, float& Fov);
bool Snap();
FString Hint();
void Draw(AHUD* Hud, UCanvas* Canvas);
void AimHold(float Axis, float Dt);
void Club(int Dir);
void Brand(int Dir);
void Ball(int Index);
void Swing();
void ToggleView();
}
