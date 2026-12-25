#pragma once
#include "CoreMinimal.h"
#include "Templates/Function.h"
class AActor;
class ACameraActor;
class AHUD;
class APlayerController;
class UCanvas;
// The blackjack salon: J sits down from the floor. Rules live in BlackjackRules.h.
namespace Blackjack {
struct Io {
    APlayerController* PC=nullptr;
    ACameraActor* Camera=nullptr;
    float* Rack=nullptr;          // the shared bankroll
    float* Chip=nullptr;          // selected denomination, shared with craps
    float Dt=0;
    bool CanSit=false;
    TFunction<void(const TCHAR*,float)> Call;   // croupier voice line
    TFunction<void(const TCHAR*,float)> Sound;  // table effect
};
void Build(AActor* Root);
bool Run(const Io& In);           // true while seated: the caller skips the rest of its tick
bool Seated();
void Draw(AHUD* Hud,UCanvas* Canvas,float Rack);
}
