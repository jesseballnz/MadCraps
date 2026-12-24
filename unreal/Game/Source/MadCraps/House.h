#pragma once
#include "CoreMinimal.h"
class AActor;
namespace House {
enum Action { Leave, Left, Right, Up, Down, Deal, Fold, Call, Raise, T0, T1, T2, T3, T4 };
void Build(AActor* Root);
void Tick(float Dt, float& Rack, FString& Call);
void NoteRoll(int A, int B);
bool Seated();
int Seat();
void Toggle(int Which);
bool Act(int Action, float Chip, float& Rack, FString& Call);
bool Pick(FVector Origin, FVector Direction, float Chip);
float SpinLeft();
void ClearPick();
FVector Lens();
FString Glass();
}
