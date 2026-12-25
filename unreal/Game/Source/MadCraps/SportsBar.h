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
void LookAt(float Yaw,float Pitch);
FString Hint();
void Channel();   // T: big screen split / TS1 / TS2
bool Remote();                  // R or click the big screen: sit up to BETMAN TV with its remote
void RemoteToggle();
bool HitScreen(const FVector& From,const FVector& Dir);
void Quiet(bool Muted);
bool Tank();                    // F: fish tank close-up
void TankView();
bool Darts();                   // dart mode (D in the bar)
void DartsToggle();
struct Visit { int Left=301, Points[3]={-1,-1,-1}, Total=0; bool Bust=false; };
struct Scorecard { Visit Row[2]; int Active=0, Round=1; bool Local=false; FString Status; };
const Scorecard& Scores();
void StartDarts(bool Local);
bool Replaying();
bool TakeCue(FString& Clip);   // "sfx:name" or a dealer clip name
void Throw();                   // Space in dart mode
}
