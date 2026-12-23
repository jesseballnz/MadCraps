#pragma once
#include "CoreMinimal.h"
#include "CrapsTableTypes.h"
class ACrapsTableActor;
class ACrapsTableManager;
namespace Pit
{
struct Spot { ECrapsBetZone Zone; float X,Y,W,H; const TCHAR* Name; const TCHAR* Pay; };
const TArray<Spot>& Layout();
void Room(ACrapsTableActor* Table,int Index);
void Build(ACrapsTableActor* Table);
void Stack(ACrapsTableManager& S);
void Throw(ACrapsTableActor* T,float Time,int A,int B);
}
