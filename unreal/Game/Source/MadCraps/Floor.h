#pragma once
#include "CoreMinimal.h"
class AActor;
namespace Floor {
struct Pulse { bool PlayerDone=false; int WinCents=0; int StakeCents=0; };
void Build(AActor* Table);
Pulse Tick(float Dt, int PlayerAt);
bool HitSpin(int Machine,FVector Origin,FVector Direction);
bool Spin(int Machine, float& Dollars, int LineCents, FString& Call);
FVector Lens(int Machine);
int Count();
int CabinetAt(FVector Origin,FVector Direction);
const TCHAR* Title(int Machine);
FString Glass(int Machine);
}
