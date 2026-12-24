#pragma once
#include "CoreMinimal.h"
class AActor;
class USceneComponent;
namespace People {
USceneComponent* Spawn(AActor* Owner, FVector Feet, float Yaw, int Variant);
}
namespace People {
struct Rig { USceneComponent *Head=nullptr,*Upper=nullptr,*Lower=nullptr,*Hand=nullptr; };
Rig Rail(AActor* Owner,FVector Base,int Variant);
void Bend(USceneComponent* Segment,FVector A,FVector B);
}
