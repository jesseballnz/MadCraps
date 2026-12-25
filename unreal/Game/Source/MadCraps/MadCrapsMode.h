#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "CrapsTableTypes.h"
#include "Players.h"
#include "RailGuests.h"
#include "ThrowPath.h"
#include "MadCrapsMode.generated.h"

UCLASS()
class AMadCrapsMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AMadCrapsMode();
    virtual void StartPlay() override;
    UPROPERTY() TObjectPtr<class ACrapsTableManager> Session;
    UPROPERTY() TArray<TObjectPtr<ACrapsTableManager>> Guests;
    Pit::Crowd Cast;
    Players::Mind Minds[4];
    UPROPERTY() TObjectPtr<class ACameraActor> TableCamera;
    int32 Shooter=0;
    void BetGuests();
};

UCLASS()
class AMadCrapsHUD : public AHUD
{
    GENERATED_BODY()
public:
    bool Walking=false;
    FVector WalkEye=FVector(0,-250,74);
    FRotator WalkAim=FRotator(-6,90,0);
    bool LedgerOpen=false;
    int32 LedgerSeat=0, LedgerPage=0;
    TArray<FString> LastTicket[5];
    void RecordTicket(int32 Seat,const ACrapsTableManager& Table,const TArray<FCrapsBet>& Prior,int32 PreviousPoint);
    int32 DealerIndex=0,Venue=0;
    bool Wide=true, CleanView=false;
    Toss::Pair Paths;
    int PokerUnit=10;
    float SalonZoom=0,WheelHold=0,ResultTime=0;
    bool SlotBusy=false;
    float SlotArrival=0, FilmClock=0, Rail=0, Tilt=0, Zoom=0, Landing=0;
    int32 CaptureStep=0;
    bool Preview=false, HasInput=false;

    float Chatter=3.2f;
    int Talker=0;
    float NextThrow=9.f;
    bool Paused=false;
    TWeakObjectPtr<class UAudioComponent> Speaking;
    float Elapsed=-1.f, RoomTimer=0.f, Chip=10.f, LastNet=0.f;
    TMap<ECrapsBetZone,int32> PreferredSpots;
    int32 A=1, B=1, Hover=-1;
    int32 AtSlots=-1, SlotLine=100;
    bool Muted=false, Greeted=false;
    FString Call=TEXT("Coming out  /  Click PASS LINE to start");
    TArray<int32> History;
    TArray<TWeakObjectPtr<class UAudioComponent>> Voices;
    void Cue(FString Name,float Level=1.f,bool Dealer=false);
    void Sfx(const TCHAR* Name,float Level=.8f);
    int PrevStage=0;
    float StaffChat=8.f, SlotChat=14.f;
    void Bed(float Dt,const FString& Want);
    TWeakObjectPtr<UAudioComponent> BedAudio;
    FString BedName; float BedFade=0.f; TArray<uint8> BedData; TWeakObjectPtr<class USoundWaveProcedural> BedWave;
    virtual void DrawHUD() override;
    virtual void Tick(float DeltaSeconds) override;
};
