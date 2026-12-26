#pragma once
#include "CoreMinimal.h"
class AActor; class APlayerController; class ACameraActor; class AHUD; class UCanvas;
// Seven-foot bar table in the sports bar. Q (or E beside it) plays; rules and physics live in Pool*.h.
namespace Pool {
void Build(AActor* Root);
bool Active();
void Enter();
bool Near(const FVector& World);                 // close enough to press E while walking
struct Io { APlayerController* PC; ACameraActor* Camera; float Dt; TFunction<void(const TCHAR*,float)> Sound; };
bool Run(Io& In);                                // true while it owns input and camera
void Draw(AHUD* Hud,UCanvas* Canvas);
}
