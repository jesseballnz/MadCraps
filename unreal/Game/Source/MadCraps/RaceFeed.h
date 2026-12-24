#pragma once
#include "CoreMinimal.h"
// BETMAN TV race information (DEV feed only). Information only: no video, audio, odds or signals.
// One shared manager for every bar screen: 15 s poll, one request in flight, 8 s timeout.
namespace RaceFeed {
struct FRunner { int Number=0; FString Name, Jockey; int Barrier=0; bool Unconfirmed=false; /* scratch status missing */ };
struct FBoard {
    bool bValid=false;
    FString Message;            // shown when !bValid, e.g. "Race information unavailable"
    FString EventId, Heading, Description, Conditions, StartAndStatus;
    TArray<FRunner> Runners;    // scratched runners already excluded
};
void Tick(float Dt);
void SetEvent(const FString& EventId);   // empty = next eligible upcoming race
FString Event();
const FBoard& Board();
TArray<FString> EventIds();              // for the bar controller to cycle races
void DebugSkew(double Seconds);          // test hook: shifts the wall clock used for freshness
}
