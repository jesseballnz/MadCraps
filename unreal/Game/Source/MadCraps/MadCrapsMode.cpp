#include "MadCrapsMode.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Pit.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, MadCraps, "MadCraps");

AMadCrapsMode::AMadCrapsMode()
{
    HUDClass = AMadCrapsHUD::StaticClass();
    DefaultPawnClass = nullptr;
}
void AMadCrapsMode::StartPlay()
{
    auto* World = GetWorld();
    auto* Table = World->SpawnActor<ACrapsTableActor>();
    Session = World->SpawnActor<ACrapsTableManager>();
    if (Session) Session->TableActor = Table;
    Super::StartPlay();
    Pit::Build(Table);
    auto* View = World->SpawnActor<ACameraActor>(FVector(0,-108,225), FRotator(-64.36,90,0));
    if (auto* PC = World->GetFirstPlayerController(); PC && View){
        View->GetCameraComponent()->SetFieldOfView(66.f);
        PC->bAutoManageActiveCameraTarget=false;
        PC->SetViewTarget(View);
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
}
void AMadCrapsHUD::Cue(FString Name,float Level,bool Dealer)
{
    if(Muted) return;
    const FString Root=Dealer ? FPaths::ProjectSavedDir()/TEXT("Dealer") : FPaths::ProjectContentDir()/TEXT("PitAudio");
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*(Root/(Name+TEXT(".pcm")))) || Data.IsEmpty()) return;
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000); Wave->NumChannels=1; Wave->Duration=Data.Num()/48000.f;
    Wave->QueueAudio(Data.GetData(),Data.Num());
    UAudioComponent* Audio=nullptr;
    if(Name.StartsWith(TEXT("roll")) || Name==TEXT("chip") || Name==TEXT("pay")){
        FVector Source(0,12,6);
        if(Name==TEXT("chip") && Pit::Layout().IsValidIndex(Hover)){
            const auto& Spot=Pit::Layout()[Hover]; Source=FVector(Spot.X,Spot.Y,4);
        }
        Audio=UGameplayStatics::SpawnSoundAtLocation(this,Wave,Source,FRotator::ZeroRotator,Level);
    }else Audio=UGameplayStatics::SpawnSound2D(this,Wave,Level);
    if(!Audio) return;
    Voices.RemoveAll([](const auto& Ref){return !Ref.IsValid();});
    Voices.Add(Audio);
    FTimerHandle Stop;
    GetWorldTimerManager().SetTimer(Stop,FTimerDelegate::CreateWeakLambda(Audio,[Audio](){Audio->Stop();}),Wave->Duration+.05f,false);
}
void AMadCrapsHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Mode=GetWorld()->GetAuthGameMode<AMadCrapsMode>();
    auto* PC=GetOwningPlayerController();
    if(!Mode || !Mode->Session || !PC) return;
    auto& S=*Mode->Session;
    const auto Press=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    if(Press(EKeys::M)){
        Muted=!Muted; RoomTimer=0;
        for(auto& Ref:Voices) if(Ref.IsValid()) Ref->Stop();
    }
    RoomTimer-=Dt;
    if(!Muted && RoomTimer<=0){
        Cue(FString::Printf(TEXT("room%d"),FMath::RandRange(0,2)),.48f);
        if(!Greeted){ Greeted=true; Cue(TEXT("open"),.64f,true); }
        RoomTimer=9.95f;
    }
    if(Elapsed>=0){
        Elapsed+=Dt;
        Pit::Throw(S.TableActor,FMath::Min(Elapsed,1.f),A,B);
        if(Elapsed<1) return;
        Elapsed=-1;
        const float Before=S.PlayerBalance+S.GetTotalWagered();
        const auto Result=S.SubmitRoll(A,B);
        Pit::Stack(S);
        LastNet=S.PlayerBalance+S.GetTotalWagered()-Before;
        History.Insert(A+B,0); if(History.Num()>10) History.Pop();
        FString Voice=FString::Printf(TEXT("number%d"),A+B);
        using O=ECrapsOutcome;
        switch(Result.Outcome){
        case O::PointSet: Call=FString::Printf(TEXT("Point is %d   /   Make it before seven"),A+B); Voice=FString::Printf(TEXT("point%d"),A+B); break;
        case O::PointHit: Call=TEXT("Point made!   /   Coming out"); Voice=TEXT("hit"); break;
        case O::SevenOut: Call=TEXT("Seven out   /   New shooter"); Voice=TEXT("out"); break;
        case O::NaturalWin: Call=TEXT("Natural   /   Pass line wins"); Voice=TEXT("natural"); break;
        case O::CrapsOut: Call=A+B==12?TEXT("Twelve   /   Don't pass pushes"):TEXT("Craps   /   Don't pass wins"); Voice=A+B==12?TEXT("bar"):TEXT("craps"); break;
        default: Call=FString::Printf(TEXT("%d   /   Point stays %d"),A+B,S.CurrentPoint); break;
        }
        if(LastNet>0) Cue(TEXT("pay"),.46f);
        Cue(Voice,.74f,true);
        return;
    }
    if(Press(EKeys::One)) Chip=5;
    if(Press(EKeys::Two)) Chip=10;
    if(Press(EKeys::Three)) Chip=25;
    if(Press(EKeys::Four)) Chip=100;
    if(Press(EKeys::R) && S.PlayerBalance<5 && S.ActiveBets.IsEmpty()){
        S.InitSession(); History.Reset(); LastNet=0; Call=TEXT("Fresh rack   /   Coming out");
    }
    if(Press(EKeys::SpaceBar)) { A=FMath::RandRange(1,6); B=FMath::RandRange(1,6); Elapsed=0; Cue(FString::Printf(TEXT("roll%d"),FMath::RandRange(0,2)),.69f); return; }
    int Slot=Press(EKeys::P)?0:Press(EKeys::D)?1:Press(EKeys::F)?2:-1;
    const bool Take=Press(EKeys::RightMouseButton);
    if(Press(EKeys::LeftMouseButton)||Take) Slot=Hover;
    if(!Pit::Layout().IsValidIndex(Slot)) return;
    const auto& Spot=Pit::Layout()[Slot];
    if(Take?S.RemoveBet(Spot.Zone):S.PlaceBet(Spot.Zone,Chip)){
        Pit::Stack(S); Cue(TEXT("chip"),.68f);
        Call=FString(Take?TEXT("Removed   /   "):TEXT("Bet   /   "))+Spot.Name;
    }else Call=Take?TEXT("No removable chip here"):S.CurrentPoint&&Slot<2?TEXT("Line opens on the next come-out"):TEXT("Check balance or table limit");
}
void AMadCrapsHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Mode=GetWorld()->GetAuthGameMode<AMadCrapsMode>();
    auto* PC=GetOwningPlayerController(); if(!Canvas || !PC || !Mode || !Mode->Session) return;
    const auto& S=*Mode->Session;
    const float W=Canvas->SizeX,H=Canvas->SizeY,K=FMath::Min(W/1440.f,H/810.f);
    const FLinearColor Cream(.96,.89,.73),Gold(1,.65,.22),Night(.007,.011,.02,.94),Mint(.22,1,.66);
    auto Label=[&](const FString& Str,float X,float Y,float Scale,FLinearColor C){
        float Width,Height; GetTextSize(Str,Width,Height,nullptr,Scale*K);
        DrawText(Str,C,X-Width*.5f,Y-Height*.5f,nullptr,Scale*K);
    };
    float MX=-1,MY=-1; PC->GetMousePosition(MX,MY); Hover=-1;
    const int Numbers[]={4,5,6,8,9,10};
    for(int i=0;i<Pit::Layout().Num();i++){
        const auto& L=Pit::Layout()[i];
        const auto Pos=Project({L.X,L.Y,0});
        const auto TL=Project({L.X-L.W*.5,L.Y+L.H*.5,0});
        const auto BR=Project({L.X+L.W*.5,L.Y-L.H*.5,0});
        const float Span=BR.Y-TL.Y;
        if(MY>=TL.Y && MY<BR.Y && Span>0 && FMath::Abs(MX-Pos.X)<FMath::Lerp(Pos.X-TL.X,BR.X-Pos.X,(MY-TL.Y)/Span)) Hover=i;
        const bool Point=i>=3&&i<9&&S.CurrentPoint==Numbers[i-3];
        const bool Hot=Hover==i && Elapsed<0;
        if(Hot || Point) DrawRect(FLinearColor(1,.68,.1,Point?.26f:.13f),TL.X,TL.Y,BR.X-TL.X,Span);
        Label(L.Name,Pos.X,Pos.Y-Span*.14f,i>=3&&i<9?1.85f:1.35f,Point||Hot||i==0?Gold:Cream);
        Label(Point?TEXT("ON"):L.Pay,Pos.X,Pos.Y+Span*.23f,.96f,Point?Gold:Cream);
        float Amt=0; for(const auto& Bet:S.ActiveBets) if(Bet.Zone==L.Zone) Amt+=Bet.Amount;
        if(Amt>0) Label(FString::Printf(TEXT("$%.0f"),Amt),BR.X-21*K,Pos.Y,1.12f,Mint);
    }
    DrawRect(Night,0,0,W,74*K); DrawRect(Gold,0,73*K,W,K);
    Label(TEXT("MAD  CRAPS"),W*.095,36*K,2,Gold);
    Label(FString::Printf(TEXT("BANK   $%.2f"),S.PlayerBalance),W*.29,36*K,1.5f,Cream);
    Label(FString::Printf(TEXT("IN PLAY   $%.2f"),S.GetTotalWagered()),W*.49,36*K,1.5f,Cream);
    Label(S.CurrentPoint?FString::Printf(TEXT("POINT   %d"),S.CurrentPoint):FString(TEXT("COME-OUT")),W*.68,36*K,1.5f,Gold);
    FString Rolls; for(int N:History) Rolls+=FString::Printf(TEXT("%d  "),N);
    Label(Rolls.IsEmpty()?FString(TEXT("VEGAS   /   01")):Rolls,W*.88,36*K,1.12f,Cream);
    DrawRect(Night,0,H-91*K,W,91*K);
    Label(Elapsed>=0?FString(TEXT("Dice out!")):Call,W*.32,H-63*K,1.45f,Gold);
    if(S.RollCount && Elapsed<0) Label(FString::Printf(TEXT("%d + %d = %d     /     %+.2f"),S.LastDieA,S.LastDieB,S.LastDieA+S.LastDieB,LastNet),W*.75,H-63*K,1.5f,LastNet>=0?Mint:FLinearColor(1,.38,.27));
    const FString Help=S.PlayerBalance<5 && S.ActiveBets.IsEmpty()?FString(TEXT("R   /   New $1,000 rack")):FString::Printf(TEXT("$%.0f CHIP     1-4: $5 / $10 / $25 / $100      Click: bet      Right-click: remove      SPACE: roll      M: %s"),Chip,Muted?TEXT("unmute"):TEXT("mute"));
    Label(Help,W*.5,H-24*K,1.24f,Cream);
}
