#include "MadCrapsMode.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Pit.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/PointLightComponent.h"
#include "Felt.h"
#include "Ticket.h"
#include "Interiors.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "TimerManager.h"
#include "Misc/App.h"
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
    for(int i=0;i<4;i++) Guests.Add(World->SpawnActor<ACrapsTableManager>());
    Super::StartPlay();
    Pit::Build(Table);
    BetGuests();
    Pit::Room(Table,0);
    auto* View = World->SpawnActor<ACameraActor>(FVector(112,-247,99), FRotator(-8,108,0));
    TableCamera=View;
    if (auto* PC = World->GetFirstPlayerController(); PC && View){
        auto* Lens=View->GetCameraComponent();
        Lens->SetFieldOfView(79.f);
        auto& Grade=Lens->PostProcessSettings;
        Grade.bOverride_AutoExposureBias=true; Grade.AutoExposureBias=-1.1f;
        Grade.bOverride_VignetteIntensity=true; Grade.VignetteIntensity=.33f;
        Grade.bOverride_BloomIntensity=true; Grade.BloomIntensity=.28f;
        Grade.bOverride_MotionBlurAmount=true; Grade.MotionBlurAmount=.12f;
        if(Table){
            Table->OverheadLight1->SetIntensity(800.f);
            Table->OverheadLight2->SetIntensity(950.f);
            Table->OverheadLight3->SetIntensity(800.f);
        }
        PC->bAutoManageActiveCameraTarget=false;
        PC->SetViewTarget(View);
        PC->bShowMouseCursor=true;

    }
}
static const TCHAR* const Venues[]={TEXT("Golden Nugget"),TEXT("Bellagio"),TEXT("Caesars Palace"),TEXT("MGM Grand")};
static const TCHAR* const Dealers[]={TEXT("Ruby"),TEXT("Miles"),TEXT("Kit")};
static const TCHAR* const Seats[]={TEXT("YOU"),TEXT("Cal / Three-point"),TEXT("Jo / Inside"),TEXT("Ray / Dark side"),TEXT("Liv / Iron cross")};
void AMadCrapsMode::BetGuests()
{
    for(int i=0;i<Guests.Num();++i) if(Guests[i]) Minds[i].Decide(*Guests[i],i,Shooter==i+1);
    if(Session) Pit::GuestStacks(Session->TableActor,Guests,Session->CurrentPoint);
}
void AMadCrapsHUD::Cue(FString Name,float Level,bool Dealer)
{
    if(Muted) return;
    const FString Root=Dealer ? FPaths::ProjectSavedDir()/TEXT("Dealer")/Dealers[DealerIndex] : FPaths::ProjectContentDir()/TEXT("PitAudio");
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
    if(Dealer){ if(Speaking.IsValid()) Speaking->Stop(); Speaking=Audio; }
    Voices.RemoveAll([](const auto& Ref){return !Ref.IsValid();});
    Voices.Add(Audio);
    FTimerHandle Stop;
    GetWorldTimerManager().SetTimer(Stop,FTimerDelegate::CreateWeakLambda(Audio,[Audio](){Audio->Stop();}),Wave->Duration+.05f,false);
}
namespace PitBook
{
using Z=ECrapsBetZone;
static FString BetTitle(Z Zone){
    for(const auto& Spot:Pit::Layout()) if(Spot.Zone==Zone) return Spot.Name;
    return StaticEnum<ECrapsBetZone>()->GetNameStringByValue(int64(Zone));
}
static TArray<FCrapsBet> Group(const TArray<FCrapsBet>& Bets){
    TArray<FCrapsBet> Rows;
    for(const auto& Bet:Bets){
        auto* Found=Rows.FindByPredicate([&](const FCrapsBet& R){return R.Zone==Bet.Zone;});
        if(Found) Found->Amount+=Bet.Amount; else Rows.Add(Bet);
    }
    return Rows;
}
}
void AMadCrapsHUD::RecordTicket(int32 Seat,const ACrapsTableManager& Table,const TArray<FCrapsBet>& Prior,int32 PreviousPoint)
{
    using Z=ECrapsBetZone;
    auto& Lines=LastTicket[Seat]; Lines.Reset();
    const int Total=Table.LastDieA+Table.LastDieB;
    double Net=0;
    for(const auto& Bet:PitBook::Group(Prior)){
        const auto R=Ticket::Read(Bet.Amount,Table.LastChipReturn(Bet,PreviousPoint),
            Bet.Zone==Z::Come||Bet.Zone==Z::DontCome,Bet.Zone==Z::DontPass && !PreviousPoint && Total==12);
        FString Outcome;
        switch(R.State){
        case Ticket::Status::Travel: Outcome=FString::Printf(TEXT("to %d"),Total); break;
        case Ticket::Status::Push: Outcome=TEXT("push");break;
        case Ticket::Status::Up: Outcome=TEXT("stays up");break;
        default: Outcome=FString::Printf(TEXT("%+.2f"),R.Net);break;
        }
        Net+=R.Net;
        Lines.Add(FString::Printf(TEXT("%s   $%.0f    /    %s"),*PitBook::BetTitle(Bet.Zone),Bet.Amount,*Outcome));
    }
    Lines.Insert(FString::Printf(TEXT("%d + %d = %d     Net  %+.2f"),Table.LastDieA,Table.LastDieB,Total,Net),0);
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
    if(Elapsed<0 && Press(EKeys::L)){ LedgerOpen=!LedgerOpen; LedgerPage=0; Hover=-1; }
    if(LedgerOpen){
        if(Press(EKeys::Right)||Press(EKeys::Left)){
            LedgerSeat=(LedgerSeat+(Press(EKeys::Right)?1:4))%5; LedgerPage=0;
        }
        if(Press(EKeys::Down)) ++LedgerPage;
        if(Press(EKeys::Up)) LedgerPage=FMath::Max(0,LedgerPage-1);
        return;
    }
    if(!HasInput && PC->PlayerInput){
        PC->bShowMouseCursor=true;
        HasInput=true;
    }
    if(FilmClock==0) Preview=FParse::Param(FCommandLine::Get(),TEXT("PitReview"));
    const float Step=FMath::Min(.06f,Dt);
    FilmClock+=Step;
    if(Elapsed<0 && Press(EKeys::G)){ Venue=(Venue+1)%4; Pit::Room(S.TableActor,Venue); Wide=true; }
    if(Elapsed<0 && Press(EKeys::V)) { Wide=!Wide; Hover=-1; }
    if(Wide && Elapsed<0){
        Rail=FMath::Clamp(Rail+Step*92.f*(float(PC->IsInputKeyDown(EKeys::Left))-float(PC->IsInputKeyDown(EKeys::Right))),-140.f,140.f);
        Tilt=FMath::Clamp(Tilt+Step*23.f*(float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down))),-12.f,21.f);
        if(Press(EKeys::MouseScrollUp)) Zoom=FMath::Min(20.f,Zoom+4.f);
        if(Press(EKeys::MouseScrollDown)) Zoom=FMath::Max(-6.f,Zoom-4.f);
        if(Press(EKeys::Home)){Rail=0; Tilt=0; Zoom=0;}
        if(Press(EKeys::H)) CleanView=!CleanView;
    }
    if(!Wide) CleanView=false;

    Landing=FMath::Max(0.f,Landing-Step);
    if(Mode->TableCamera){
        auto* Cam=Mode->TableCamera.Get();
        int32 VX=0,VY=0; PC->GetViewportSize(VX,VY);
        float Fov=float(Felt::Lens(VY>0?double(VX)/VY:16./9.));
        FVector Goal(0,-57,286); FRotator Aim(-78.73,90,0);
        const bool Flight=Wide && (Elapsed>=0 || Landing>0);
        if(Wide){
            const float t=FMath::Clamp(FilmClock/4.5f,0.f,1.f);
            const float Intro=1-t*t*(3-2*t);
            const float X=Rail+Intro*112.f+4.f*FMath::Sin(FilmClock*.32f);
            Goal=FVector(X,-268-55*Intro,151-45*Intro+1.1f*FMath::Sin(FilmClock*.71f));
            Aim=(FVector(X*.12,0,16+63*Intro)-Goal).Rotation(); Aim.Pitch+=Tilt;
            Fov=84.f+Intro*2-Zoom;
            if(Flight){
                const float U=Elapsed<0?1.f:FMath::Clamp(Elapsed,0.f,1.f);
                const auto D0=Paths.Dice[0].At(FMath::Min(1.f,U+.045f));
                const auto D1=Paths.Dice[1].At(FMath::Min(1.f,U+.045f));
                const FVector Focus((D0.X+D1.X)/2,(D0.Y+D1.Y)/2,(D0.Z+D1.Z)/2);
                const float Spread=FMath::Sqrt(FMath::Square(D1.X-D0.X)+FMath::Square(D1.Y-D0.Y));
                const float Pull=FMath::Max(0.f,Spread-18.f);
                Goal=Focus+FVector(-Focus.X*.13,-58-Pull,43+Pull*.6);
                Aim=(Focus-Goal).Rotation(); Fov=U<.76f?67.f:50.f;
            }
        }
        const float Alpha=1.f-FMath::Exp(-(Flight?14.f:Wide?3.4f:8.f)*Step);
        Cam->SetActorLocationAndRotation(FMath::Lerp(Cam->GetActorLocation(),Goal,double(Alpha)),
            FQuat::Slerp(Cam->GetActorQuat(),Aim.Quaternion(),Alpha));
        auto* Optics=Cam->GetCameraComponent();
        Optics->SetFieldOfView(FMath::Lerp(Optics->FieldOfView,Fov,Alpha));
    }
    // Only the isolated review process takes these frames and exits.
    if(Preview){
        const float Times[]={1.3f,6.f,6.6f,7.99f,10.6f,12.3f,13.9f,16.f};
        if(CaptureStep<8 && FilmClock>=Times[CaptureStep]){
            const int Shot=CaptureStep++;
            if(Shot==2){S.PlaceBet(ECrapsBetZone::PassLine,10); Pit::Stack(S,PreferredSpots); Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; A=3; B=5;}
            else if(Shot==5){Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; A=4; B=2;}
            else if(Shot==7) FPlatformMisc::RequestExit(false);
            else FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("PitReview%d.png"),Shot),true,false);
        }
        if(CaptureStep==4 && FilmClock>9) Wide=false;
        if(CaptureStep==5 && FilmClock>11) Wide=true;
    }
    if(Press(EKeys::C)){ DealerIndex=(DealerIndex+1)%3; Greeted=true; Cue(S.CurrentPoint?FString::Printf(TEXT("point%d"),S.CurrentPoint):FString(TEXT("open")),.74f,true); }
    if(Press(EKeys::T)) Paused=!Paused;
    RoomTimer-=Dt;
    if(!Muted && RoomTimer<=0){
        Cue(FString::Printf(TEXT("room%d"),FMath::RandRange(0,2)),.48f);
        if(!Greeted){ Greeted=true; Cue(TEXT("open"),.64f,true); }
        RoomTimer=9.95f;
    }
    if(Elapsed>=0){
        Elapsed+=Dt;
        Pit::Throw(S.TableActor,Paths,FMath::Min(Elapsed,1.f),A,B);
        if(Elapsed<1) return;
        Elapsed=-1; Landing=1.1f;
        const float Before=S.PlayerBalance+S.GetTotalWagered();
        const int PreviousPoint=S.CurrentPoint;
        const auto Prior=S.ActiveBets;
        const auto Result=S.SubmitRoll(A,B);
        RecordTicket(0,S,Prior,PreviousPoint);
        for(int i=0;i<Mode->Guests.Num();i++) if(auto* Guest=Mode->Guests[i].Get()){
            const float Equity=Guest->PlayerBalance+Guest->GetTotalWagered();
            const auto GuestPrior=Guest->ActiveBets;
            Guest->SubmitRoll(A,B);
            RecordTicket(i+1,*Guest,GuestPrior,PreviousPoint);
            Mode->Minds[i].Observe(Guest->PlayerBalance+Guest->GetTotalWagered()-Equity);
        }
        Mode->Shooter=Players::Next(Mode->Shooter,Result.Outcome==ECrapsOutcome::SevenOut);
        for(int tries=0;Mode->Shooter && tries<4;tries++){
            const auto* G=Mode->Guests[Mode->Shooter-1].Get();
            if(G && (G->PlayerBalance>=5 || G->CurrentPoint)) break;
            Mode->Shooter=Players::Next(Mode->Shooter,true);
        }
        Mode->BetGuests(); NextThrow=9.f;
        Pit::Stack(S,PreferredSpots);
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
        const int Total=A+B;
        if(Result.Outcome==O::NaturalWin) Voice=Total==7?TEXT("seven"):TEXT("eleven");
        if(Result.Outcome==O::CrapsOut && Total!=12) Voice=FString::Printf(TEXT("craps%d"),Total);
        if(Result.Outcome==O::PointHit) Voice=FString::Printf(TEXT("made%d"),Total);
        if(Total==4||Total==6||Total==8||Total==10){
            const TCHAR* Event=Result.Outcome==O::PointSet?TEXT("point"):Result.Outcome==O::PointHit?TEXT("made"):TEXT("");
            Voice=FString::Printf(TEXT("%s%s%d"),A==B?TEXT("hard"):TEXT("easy"),Event,Total);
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
        S.SetBalance(1000); LastNet=0; Call=TEXT("Fresh rack   /   Table stays live");
    }
    if(Mode->Shooter && !Paused && GetWorld()->GetGameViewport() && FApp::HasFocus()) NextThrow-=Dt;
    const bool Ready=Press(EKeys::SpaceBar);
    if(!Mode->Shooter && Ready && !S.CurrentPoint){
        bool Line=false; for(const auto& Bx:S.ActiveBets) if(Bx.Zone==ECrapsBetZone::PassLine || Bx.Zone==ECrapsBetZone::DontPass) Line=true;
        if(!Line){Call=TEXT("Shooter: bet Pass or Don't Pass first");return;}
    }
    if((!Mode->Shooter && Ready) || (Mode->Shooter && !Paused && (NextThrow<=0 || Ready))) { A=FMath::RandRange(1,6); B=FMath::RandRange(1,6); Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; Cue(FString::Printf(TEXT("roll%d"),FMath::RandRange(0,2)),.69f); return; }
    const bool Left=Press(EKeys::LeftMouseButton),Take=Press(EKeys::RightMouseButton);
    using Z=ECrapsBetZone;
    Z Key=Press(EKeys::P)?Z::PassLine:Press(EKeys::D)?Z::DontPass:Press(EKeys::F)?Z::Field:Z::None;
    int Slot=INDEX_NONE;
    if(Left||Take) Slot=Hover;
    else if(Key!=Z::None) Slot=Pit::Layout().IndexOfByPredicate([&](const Pit::Spot& L){return L.Zone==Key && L.W>L.H;});
    if(!Pit::Layout().IsValidIndex(Slot)) return;
    const auto& Spot=Pit::Layout()[Slot];
    Z Zone=Spot.Zone;
    if(Take && PC->IsInputKeyDown(EKeys::LeftShift) && Zone>=Z::DontComeOdds4 && Zone<=Z::DontComeOdds10) Zone=Z(int(Zone)-12);
    if(Take?S.RemoveBet(Zone):S.PlaceBet(Zone,Chip)){
        if(!Take) PreferredSpots.Add(Zone,Slot);
        Pit::Stack(S,PreferredSpots); Cue(TEXT("chip"),.68f);
        Call=FString(Take?TEXT("Removed   /   "):TEXT("Bet   /   "))+Spot.Name;
    }else if(Take) Call=TEXT("No removable chip here");
    else if(Zone==Z::PassLine || Zone==Z::DontPass) Call=TEXT("Line opens at come-out");
    else if((Zone==Z::Come||Zone==Z::DontCome)&&!S.CurrentPoint) Call=TEXT("Come bets open after a point");
    else if(Zone>=Z::Small && Zone<=Z::Fire) Call=TEXT("Bonus bets closed for this run");
    else Call=TEXT("Check the parent bet, limit and rack");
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

    if(LedgerOpen){
        const auto* Player=LedgerSeat==0?Mode->Session.Get():Mode->Guests[LedgerSeat-1].Get();
        if(!Player) return;
        const auto Live=PitBook::Group(Player->ActiveBets);
        const auto& Lines=LastTicket[LedgerSeat];
        constexpr int PerPage=12;
        const int Pages=FMath::Max(1,(FMath::Max(Live.Num(),Lines.Num())+PerPage-1)/PerPage);
        LedgerPage=FMath::Clamp(LedgerPage,0,Pages-1);
        DrawRect(Night,0,0,W,H);
        Label(TEXT("TABLE LEDGER   /   Throws paused"),W*.5,52*K,1.55f,Gold);
        for(int j=0;j<5;j++) Label(Seats[j],W*(.1+.2*j),115*K,1.4f,j==LedgerSeat?Gold:Cream);
        Label(FString::Printf(TEXT("Rack $%.2f     /     At risk $%.2f"),Player->PlayerBalance,Player->GetTotalWagered()),W*.5,165*K,1.6f,Mint);
        Label(TEXT("LIVE BETS"),W*.25,222*K,1.34f,Gold);
        Label(TEXT("LAST THROW   /   NET CHANGE"),W*.75,222*K,1.34f,Gold);
        if(Live.IsEmpty()) Label(TEXT("No bets up"),W*.25,265*K,1.25f,Cream);
        if(Lines.IsEmpty()) Label(TEXT("Waiting for a throw"),W*.75,265*K,1.25f,Cream);
        for(int i=0;i<PerPage;i++){
            const int j=LedgerPage*PerPage+i; const float Y=(265+i*35)*K;
            if(Live.IsValidIndex(j)) Label(FString::Printf(TEXT("%s    $%.2f"),*PitBook::BetTitle(Live[j].Zone),Live[j].Amount),W*.25,Y,1.35f,Cream);
            if(Lines.IsValidIndex(j)) Label(Lines[j],W*.75,Y,1.35f,j==0?Mint:Cream);
        }
        Label(FString::Printf(TEXT("Left / right: seat       Up / down: page %d of %d       L: return"),LedgerPage+1,Pages),W*.5,H-53*K,1.25f,Gold);
        return;
    }
    {
        if(CleanView) return;
        if(Elapsed<0 && Landing<=0){
            FVector O,D;
            if(MX>=0 && MY>=0 && PC->DeprojectScreenPositionToWorld(MX,MY,O,D)){
                for(int i=0;i<Pit::Layout().Num();++i) if(Felt::Hits(O,D,Pit::Layout()[i])) Hover=i;
            }
        }
        auto Badge=[&](float X,float Y,float Width,const FString& Text,FLinearColor Color){
            DrawRect(FLinearColor(.004,.008,.012,.80),X-Width*K*.5,Y-17*K,Width*K,34*K);
            Label(Text,X,Y,1.14f,Color);
        };
        if(Elapsed<0){
            Badge(142*K,38*K,252,FString::Printf(TEXT("%s   /   %s"),Venues[Venue],Dealers[DealerIndex]),Gold);
            Badge(W-167*K,38*K,302,FString::Printf(TEXT("$%.2f     /     $%.0f in play"),S.PlayerBalance,S.GetTotalWagered()),Cream);
            if(Landing>0) Badge(W*.5,H-58*K,440,FString::Printf(TEXT("%d  +  %d     /     %s"),A,B,*Call),Gold);
            else {
                FString Hint=Hover>=0 ? FString::Printf(TEXT("$%.0f  /  %s    %s"),Chip,Pit::Layout()[Hover].Name,Pit::Layout()[Hover].Pay):Call;
                if(Hover>=0){
                    const auto& Spot=Pit::Layout()[Hover];
                    float Stake=0;for(const auto& Bet:S.ActiveBets) if(Bet.Zone==Spot.Zone) Stake+=Bet.Amount;
                    if(Stake) Hint+=FString::Printf(TEXT("    ($%.0f up)"),Stake);
                    const auto Pos=Project(FVector(Spot.X,Spot.Y,.4));
                    DrawRect(Gold,Pos.X-13*K,Pos.Y+8*K,26*K,2*K);
                }
                if(Mode->Shooter && Hover<0) Hint=FString::Printf(TEXT("%s   /   %s"),Seats[Mode->Shooter],Paused?TEXT("Held"):*FString::Printf(TEXT("Roll in %ds"),FMath::CeilToInt(NextThrow)));
                Badge(W*.5,H-41*K,500,Hint,Mint);
                Badge(150*K,H-41*K,264,FString::Printf(TEXT("$%.0f chip   /   1-4  chips   /   V  view"),Chip),Cream);
                Badge(W-142*K,H-41*K,250,S.CurrentPoint?FString::Printf(TEXT("Point %d   /   SPACE  roll"),S.CurrentPoint):FString(TEXT("P  pass   /   SPACE  roll")),Gold);
            }
        }
        return;
    }
}
