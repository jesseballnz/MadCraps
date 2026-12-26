#pragma once
#include "CoreMinimal.h"
class AActor;
class USceneComponent;
namespace People {
USceneComponent* Spawn(AActor* Owner, FVector Feet, float Yaw, int Variant);
}
namespace People {
struct Rig { USceneComponent *Head=nullptr,*Upper=nullptr,*Lower=nullptr,*Hand=nullptr; };
struct Seated{USceneComponent *Body=nullptr,*Head=nullptr,*U[2]{},*L[2]{},*H[2]{};double W=16;};
extern Seated Last;
Seated WheelGuest(AActor* Owner,FVector Feet,float Yaw,int Variant,bool Sitting);
Rig Rail(AActor* Owner,FVector Base,int Variant,bool Animate=true);
void Bend(USceneComponent* Segment,FVector A,FVector B);
}
