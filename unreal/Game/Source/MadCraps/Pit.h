#pragma once
#include "CoreMinimal.h"
#include "ThrowPath.h"
#include "RailGuests.h"
#include "CrapsTableTypes.h"
class ACrapsTableActor;
class ACrapsTableManager;
namespace Pit
{
struct Spot { ECrapsBetZone Zone; float X,Y,W,H; const TCHAR* Name; const TCHAR* Pay; float R0=0,R1=0; };
const TArray<Spot>& Layout();
void Room(ACrapsTableActor* Table,int Index);
void TickLife(float Dt);
void Build(ACrapsTableActor* Table);
void Stack(ACrapsTableManager& S,const TMap<ECrapsBetZone,int32>& Preferred);
FLinearColor SeatColor(int Seat);
void GuestStacks(ACrapsTableActor* Table,const TArray<TObjectPtr<ACrapsTableManager>>& Guests,int Point,Crowd& Cast);

void PlanThrow(ACrapsTableActor* T,Toss::Pair& Paths);
void Throw(ACrapsTableActor* T,const Toss::Pair& Paths,float Time,int A,int B);
}
