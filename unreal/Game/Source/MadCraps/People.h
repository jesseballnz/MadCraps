#pragma once
#include "CoreMinimal.h"
class AActor;
class USceneComponent;
namespace People {
USceneComponent* Spawn(AActor* Owner, FVector Feet, float Yaw, int Variant);
}
