#pragma once
#include "CoreMinimal.h"
#include "CrapsTableTypes.h"
class UStaticMeshComponent;
class ACrapsTableActor;
namespace Pit {
struct Motion {
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    FVector Target;
    float Start;
    bool Sound;
};
struct Patron {
    FVector Base,Shoulder,Rest,Mouth;
    TWeakObjectPtr<UStaticMeshComponent> Glass,Cigarette,Smoke[3];
    TWeakObjectPtr<UStaticMeshComponent> Upper,Lower,Hand,Head;
    TArray<Motion> Moves;
    TMap<ECrapsBetZone,float> Prior;
    int Count=0;
};
struct Crowd {
    Patron People[4];
    float Clock=-1,Age=0;
    bool First=true;
    void Build(ACrapsTableActor* T);
    int Update(float Dt,bool Finish=false);
};
}
