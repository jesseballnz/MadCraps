#pragma once
#include "CoreMinimal.h"
class AActor;
namespace Poker {struct Game;}
namespace House {
const Poker::Game& TableHand();
enum Action { Leave, Left, Right, Up, Down, Deal, Fold, Call, Raise, T0, T1, T2, T3, T4 };
void Build(AActor* Root);
void Tick(float Dt, float& Rack, FString& Call);
void NoteRoll(int A, int B);
bool Seated();
int Seat();
void Toggle(int Which);
bool Act(int Action, float Chip, float& Rack, FString& Call);
bool Pick(FVector Origin, FVector Direction, float Chip,float& Rack,bool Take=false);
float SpinLeft();
constexpr float DropAt=1.55f;   // seconds left when the ball leaves the track
void ClearPick(float& Rack);
bool TakeLine(FString& Clip,FString& Text);
FString Subtitle();
FVector Lens();
FString Glass();
int LastSpin();
}
