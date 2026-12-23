#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "MadCrapsMode.generated.h"

UCLASS()
class AMadCrapsMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AMadCrapsMode();
    virtual void StartPlay() override;
    UPROPERTY() TObjectPtr<class ACrapsTableManager> Session;
};

UCLASS()
class AMadCrapsHUD : public AHUD
{
    GENERATED_BODY()
public:
    float Elapsed=-1.f, RoomTimer=0.f, Chip=10.f, LastNet=0.f;
    int32 Page=0, TabHover=-1, CardHover=-1;
    int32 A=1, B=1, Hover=-1;
    bool Muted=false, Greeted=false;
    FString Call=TEXT("Coming out  /  Click PASS LINE to start");
    TArray<int32> History;
    TArray<TWeakObjectPtr<class UAudioComponent>> Voices;
    void Cue(FString Name,float Level=1.f,bool Dealer=false);
    virtual void DrawHUD() override;
    virtual void Tick(float DeltaSeconds) override;
};
