#include "MadCrapsMode.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Pit.h"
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
    auto* View = World->SpawnActor<ACameraActor>(FVector(0,-108,225), FRotator(-64.36,90,0));
    TableCamera=View;
    if (auto* PC = World->GetFirstPlayerController(); PC && View){
        View->GetCameraComponent()->SetFieldOfView(66.f);
        PC->bAutoManageActiveCameraTarget=false;
        PC->SetViewTarget(View);
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
}
static const TCHAR* const Venues[]={TEXT("Golden Nugget"),TEXT("Bellagio"),TEXT("Caesars Palace"),TEXT("MGM Grand")};
static const TCHAR* const Dealers[]={TEXT("Ruby"),TEXT("Miles"),TEXT("Kit")};
static const TCHAR* const Seats[]={TEXT("YOU"),TEXT("Cal / Line"),TEXT("Jo / 6 + 8"),TEXT("Ray / Dark"),TEXT("Liv / Press")};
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
struct Card { Z Zone; const TCHAR* Title; const TCHAR* Rule; };
static const TCHAR* const Tabs[]={TEXT("FELT"),TEXT("BUY / LAY"),TEXT("COME / ODDS"),TEXT("PROPS"),TEXT("HOPS"),TEXT("BONUS")};
static const TArray<TArray<Card>>& Menu(){
    static const TArray<TArray<Card>> Pages={
        {
        },
        {
            {Z::Buy4,TEXT("Buy 4"),TEXT("2:1 less 5% stake")},
            {Z::Buy5,TEXT("Buy 5"),TEXT("3:2 less 5% stake")},
            {Z::Buy6,TEXT("Buy 6"),TEXT("6:5 less 5% stake")},
            {Z::Buy8,TEXT("Buy 8"),TEXT("6:5 less 5% stake")},
            {Z::Buy9,TEXT("Buy 9"),TEXT("3:2 less 5% stake")},
            {Z::Buy10,TEXT("Buy 10"),TEXT("2:1 less 5% stake")},
            {Z::Lay4,TEXT("Lay 4"),TEXT("1:2 less 5% win")},
            {Z::Lay5,TEXT("Lay 5"),TEXT("2:3 less 5% win")},
            {Z::Lay6,TEXT("Lay 6"),TEXT("5:6 less 5% win")},
            {Z::Lay8,TEXT("Lay 8"),TEXT("5:6 less 5% win")},
            {Z::Lay9,TEXT("Lay 9"),TEXT("2:3 less 5% win")},
            {Z::Lay10,TEXT("Lay 10"),TEXT("1:2 less 5% win")},
        },
        {
            {Z::Come,TEXT("Come"),TEXT("Point on  /  even")},
            {Z::DontCome,TEXT("Don't Come"),TEXT("Bar 12  /  even")},
            {Z::PassLineOdds,TEXT("Pass odds"),TEXT("3x / 4x / 5x")},
            {Z::DontPassOdds,TEXT("Don't odds"),TEXT("Lay up to 6x")},
            {Z::ComeOn4,TEXT("Come 4"),TEXT("Travels here")},
            {Z::ComeOn5,TEXT("Come 5"),TEXT("Travels here")},
            {Z::ComeOn6,TEXT("Come 6"),TEXT("Travels here")},
            {Z::ComeOn8,TEXT("Come 8"),TEXT("Travels here")},
            {Z::ComeOn9,TEXT("Come 9"),TEXT("Travels here")},
            {Z::ComeOn10,TEXT("Come 10"),TEXT("Travels here")},
            {Z::DontComeOn4,TEXT("Don't 4"),TEXT("Travels here")},
            {Z::DontComeOn5,TEXT("Don't 5"),TEXT("Travels here")},
            {Z::DontComeOn6,TEXT("Don't 6"),TEXT("Travels here")},
            {Z::DontComeOn8,TEXT("Don't 8"),TEXT("Travels here")},
            {Z::DontComeOn9,TEXT("Don't 9"),TEXT("Travels here")},
            {Z::DontComeOn10,TEXT("Don't 10"),TEXT("Travels here")},
            {Z::ComeOdds4,TEXT("Odds 4"),TEXT("2:1  /  off on come-out")},
            {Z::ComeOdds5,TEXT("Odds 5"),TEXT("3:2  /  off on come-out")},
            {Z::ComeOdds6,TEXT("Odds 6"),TEXT("6:5  /  off on come-out")},
            {Z::ComeOdds8,TEXT("Odds 8"),TEXT("6:5  /  off on come-out")},
            {Z::ComeOdds9,TEXT("Odds 9"),TEXT("3:2  /  off on come-out")},
            {Z::ComeOdds10,TEXT("Odds 10"),TEXT("2:1  /  off on come-out")},
            {Z::DontComeOdds4,TEXT("Lay odds 4"),TEXT("1:2  /  6x max")},
            {Z::DontComeOdds5,TEXT("Lay odds 5"),TEXT("2:3  /  6x max")},
            {Z::DontComeOdds6,TEXT("Lay odds 6"),TEXT("5:6  /  6x max")},
            {Z::DontComeOdds8,TEXT("Lay odds 8"),TEXT("5:6  /  6x max")},
            {Z::DontComeOdds9,TEXT("Lay odds 9"),TEXT("2:3  /  6x max")},
            {Z::DontComeOdds10,TEXT("Lay odds 10"),TEXT("1:2  /  6x max")},
        },
        {
            {Z::Any7,TEXT("Any seven"),TEXT("4:1")},
            {Z::AnyCraps,TEXT("Any craps"),TEXT("2, 3, 12   /   7:1")},
            {Z::Aces,TEXT("Aces  /  2"),TEXT("30:1")},
            {Z::AceDeuce,TEXT("Ace-deuce  /  3"),TEXT("15:1")},
            {Z::Yo,TEXT("Yo  /  11"),TEXT("15:1")},
            {Z::Boxcars,TEXT("Boxcars  /  12"),TEXT("30:1")},
            {Z::CE,TEXT("C & E"),TEXT("Half craps, half yo")},
            {Z::Horn,TEXT("Horn"),TEXT("2, 3, 11, 12")},
            {Z::Horn2,TEXT("Horn high 2"),TEXT("Double high share")},
            {Z::Horn3,TEXT("Horn high 3"),TEXT("Double high share")},
            {Z::Horn11,TEXT("Horn high 11"),TEXT("Double high share")},
            {Z::Horn12,TEXT("Horn high 12"),TEXT("Double high share")},
            {Z::World,TEXT("World / Whirl"),TEXT("Horn + any seven")},
            {Z::ThreeWaySeven,TEXT("Three-way 7"),TEXT("Hop all sevens")},
            {Z::Buffalo,TEXT("Buffalo 7"),TEXT("Hard hops + 7")},
            {Z::BuffaloYo,TEXT("Buffalo yo"),TEXT("Hard hops + 11")},
            {Z::Big6,TEXT("Big 6"),TEXT("Before 7  /  even")},
            {Z::Big8,TEXT("Big 8"),TEXT("Before 7  /  even")},
        },
        {
            {Z::Hop11,TEXT("1  +  1"),TEXT("30:1")},
            {Z::Hop12,TEXT("1  +  2"),TEXT("Either order  /  15:1")},
            {Z::Hop13,TEXT("1  +  3"),TEXT("Either order  /  15:1")},
            {Z::Hop14,TEXT("1  +  4"),TEXT("Either order  /  15:1")},
            {Z::Hop15,TEXT("1  +  5"),TEXT("Either order  /  15:1")},
            {Z::Hop16,TEXT("1  +  6"),TEXT("Either order  /  15:1")},
            {Z::Hop22,TEXT("2  +  2"),TEXT("30:1")},
            {Z::Hop23,TEXT("2  +  3"),TEXT("Either order  /  15:1")},
            {Z::Hop24,TEXT("2  +  4"),TEXT("Either order  /  15:1")},
            {Z::Hop25,TEXT("2  +  5"),TEXT("Either order  /  15:1")},
            {Z::Hop26,TEXT("2  +  6"),TEXT("Either order  /  15:1")},
            {Z::Hop33,TEXT("3  +  3"),TEXT("30:1")},
            {Z::Hop34,TEXT("3  +  4"),TEXT("Either order  /  15:1")},
            {Z::Hop35,TEXT("3  +  5"),TEXT("Either order  /  15:1")},
            {Z::Hop36,TEXT("3  +  6"),TEXT("Either order  /  15:1")},
            {Z::Hop44,TEXT("4  +  4"),TEXT("30:1")},
            {Z::Hop45,TEXT("4  +  5"),TEXT("Either order  /  15:1")},
            {Z::Hop46,TEXT("4  +  6"),TEXT("Either order  /  15:1")},
            {Z::Hop55,TEXT("5  +  5"),TEXT("30:1")},
            {Z::Hop56,TEXT("5  +  6"),TEXT("Either order  /  15:1")},
            {Z::Hop66,TEXT("6  +  6"),TEXT("30:1")},
        },
        {
            {Z::Small,TEXT("All Small"),TEXT("2 through 6  /  30:1")},
            {Z::Tall,TEXT("All Tall"),TEXT("8 through 12  /  30:1")},
            {Z::AllNumbers,TEXT("Make them all"),TEXT("All ten  /  150:1")},
            {Z::Fire,TEXT("Fire"),TEXT("4 / 5 / 6 points")},
        },
    };
    return Pages;
}
}
namespace PitBook {
static FString BetTitle(Z Zone){
    for(const auto& Spot:Pit::Layout()) if(Spot.Zone==Zone){
        if(Zone==Z::Field) return TEXT("Field");
        if(Zone>=Z::Place4 && Zone<=Z::Place10) return FString(TEXT("Place "))+Spot.Name;
        if(Zone>=Z::HardWay4 && Zone<=Z::HardWay10) return FString(TEXT("Hard "))+Spot.Name;
        return Spot.Name;
    }
    for(const auto& Cards:Menu()) for(const auto& Item:Cards) if(Item.Zone==Zone)
        return Zone>=Z::Hop11 && Zone<=Z::Hop66 ? FString(TEXT("Hop "))+Item.Title : FString(Item.Title);
    return TEXT("Other");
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
    if(Elapsed<0 && Press(EKeys::L)){ LedgerOpen=!LedgerOpen; LedgerPage=0; Wide=false; Page=0; Hover=-1; TabHover=-1; }
    if(LedgerOpen){
        if(Press(EKeys::Right)||Press(EKeys::Left)){
            LedgerSeat=(LedgerSeat+(Press(EKeys::Right)?1:4))%5; LedgerPage=0;
        }
        if(Press(EKeys::Down)) ++LedgerPage;
        if(Press(EKeys::Up)) LedgerPage=FMath::Max(0,LedgerPage-1);
        return;
    }
    if(Elapsed<0 && Press(EKeys::G)){ Venue=(Venue+1)%4; Pit::Room(S.TableActor,Venue); Wide=true; Page=0; }
    if(Elapsed<0 && Press(EKeys::V)) { Wide=!Wide; Page=0; }
    if(Wide && Elapsed<0){
        if(Press(EKeys::Left)) RoomAngle=RoomAngle<=-1?1:RoomAngle-1;
        if(Press(EKeys::Right)) RoomAngle=RoomAngle>=1?-1:RoomAngle+1;
        if(Press(EKeys::H)) CleanView=!CleanView;
    }
    if(!Wide) CleanView=false;
    if(Wide!=InkVisible){ Pit::ShowInk(S.TableActor,Wide); InkVisible=Wide; }
    if(Mode->TableCamera){
        const bool Look=Wide && !Page;
        auto* Cam=Mode->TableCamera.Get();
        const auto Lens=Interiors::Camera(RoomAngle);
        const FVector Goal=Look?FVector(Lens.X,Lens.Y,Lens.Z):FVector(0,-108,225);
        const FRotator Aim=Look?FRotator(Lens.Pitch,Lens.Yaw,0):FRotator(-64.36,90,0);
        // Ease across the rail, but never slide the clickable betting surface.
        const float Alpha=Look?1.f-FMath::Exp(-6.f*Dt):1.f;
        Cam->SetActorLocationAndRotation(FMath::Lerp(Cam->GetActorLocation(),Goal,double(Alpha)),
            FQuat::Slerp(Cam->GetActorQuat(),Aim.Quaternion(),Alpha));
        auto* Optics=Cam->GetCameraComponent();
        int32 VX=0,VY=0; PC->GetViewportSize(VX,VY);
        const float TableFov=float(Felt::Lens(VY>0?double(VX)/VY:16./9.));
        Optics->SetFieldOfView(FMath::Lerp(Optics->FieldOfView,Look?float(Lens.Fov):TableFov,Alpha));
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
        Pit::Throw(S.TableActor,FMath::Min(Elapsed,1.f),A,B);
        if(Elapsed<1) return;
        Elapsed=-1;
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
    if(Mode->Shooter && !Wide && !Paused && GetWorld()->GetGameViewport() && FApp::HasFocus()) NextThrow-=Dt;
    const bool Ready=!Wide && Press(EKeys::SpaceBar);
    if(!Mode->Shooter && Ready && !S.CurrentPoint){
        bool Line=false; for(const auto& Bx:S.ActiveBets) if(Bx.Zone==ECrapsBetZone::PassLine || Bx.Zone==ECrapsBetZone::DontPass) Line=true;
        if(!Line){Call=TEXT("Shooter: bet Pass or Don't Pass first");return;}
    }
    if((!Mode->Shooter && Ready) || (Mode->Shooter && !Wide && !Paused && (NextThrow<=0 || Ready))) { A=FMath::RandRange(1,6); B=FMath::RandRange(1,6); Elapsed=0; Cue(FString::Printf(TEXT("roll%d"),FMath::RandRange(0,2)),.69f); return; }
    if(Press(EKeys::Tab)){ Wide=false; Page=(Page+1)%6; CardHover=-1; return; }
    const bool Left=Press(EKeys::LeftMouseButton);
    const bool Take=Press(EKeys::RightMouseButton);
    if(Wide){ if(Left||Take) Wide=false; return; }
    if(Left && TabHover>=0){ Page=TabHover; Wide=false; CardHover=-1; return; }
    if(Page && (Left||Take)){
        const auto& Cards=PitBook::Menu()[Page];
        if(!Cards.IsValidIndex(CardHover)) return;
        const auto& Card=Cards[CardHover];
        using Z=ECrapsBetZone;
        if(Take ? S.RemoveBet(Card.Zone) : S.PlaceBet(Card.Zone,Chip)){
            Pit::Stack(S); Cue(TEXT("chip"),.68f);
            Call=FString(Take?TEXT("Removed   /   "):TEXT("Bet   /   "))+Card.Title;
        }else if(Take) Call=TEXT("No removable chip   /   Remove odds first");
        else if(Card.Zone>=Z::ComeOn4 && Card.Zone<=Z::DontComeOn10) Call=TEXT("Bet Come or Don't Come first. The dice choose the number.");
        else if(Page==2) Call=TEXT("Check point, parent bet, odds limit and balance");
        else if(Page==5) Call=TEXT("Bonus closed   /   Wait for the next qualifying seven");
        else Call=TEXT("Check balance or table limit");
        return;
    }
    int Slot=Press(EKeys::P)?0:Press(EKeys::D)?1:Press(EKeys::F)?2:-1;
    if(Left||Take) Slot=Hover;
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
    TabHover=-1; CardHover=-1;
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
    if(Wide){
        if(!CleanView){
            DrawRect(Night,W*.5f-197*K,16*K,394*K,47*K);
            Label(Venues[Venue],W*.5f,39*K,1.65f,Gold);
            DrawRect(Night,0,H-51*K,W,51*K);
            Label(TEXT("LEFT / RIGHT: move along rail      G: casino      H: hide HUD      V: return to felt"),W*.5f,H-25*K,1.16f,Cream);
        }
        return;
    }
    FVector Origin,Direction;
    const bool Ray=MX>=0 && MY>=114*K && MY<H-91*K && PC->DeprojectScreenPositionToWorld(MX,MY,Origin,Direction);
    const int Numbers[]={4,5,6,8,9,10};
    for(int i=0;!Wide && i<Pit::Layout().Num();i++){
        const auto& L=Pit::Layout()[i];
        const auto Pos=Project({L.X,L.Y,0});
        const auto FarEdge=Project({L.X,L.Y+L.H*.5,0});
        const auto NearEdge=Project({L.X,L.Y-L.H*.5,0});
        const float Span=FMath::Abs(NearEdge.Y-FarEdge.Y);
        const float Half=FMath::Abs(Project({L.X+L.W*.5,L.Y,0}).X-Pos.X);
        if(Ray && Felt::Hits(Origin,Direction,L)) Hover=i;
        const bool Point=i>=3&&i<9&&S.CurrentPoint==Numbers[i-3];
        const bool Hot=Hover==i && Elapsed<0;
        if(Hot || Point) DrawRect(FLinearColor(1,.68,.1,Point?.26f:.13f),Pos.X-Half,FarEdge.Y,Half*2,Span);
        Label(L.Name,Pos.X,Pos.Y-Span*.14f,i>=3&&i<9?1.85f:1.35f,Point||Hot||i==0?Gold:Cream);
        Label(Point?TEXT("ON"):L.Pay,Pos.X,Pos.Y+Span*.23f,.96f,Point?Gold:Cream);
        float Amt=0; for(const auto& Bet:S.ActiveBets) if(Bet.Zone==L.Zone) Amt+=Bet.Amount;
        if(Amt>0) Label(FString::Printf(TEXT("$%.0f"),Amt),Pos.X+Half-21*K,Pos.Y,1.12f,Mint);
    }
    DrawRect(Night,0,0,W,74*K); DrawRect(Gold,0,73*K,W,K);
    Label(TEXT("MAD  CRAPS"),W*.095,23*K,1.65f,Gold);
    Label(FString::Printf(TEXT("G: %s   V: View"),Venues[Venue]),W*.095,53*K,.95f,Cream);
    Label(FString::Printf(TEXT("BANK   $%.2f"),S.PlayerBalance),W*.29,36*K,1.5f,Cream);
    Label(FString::Printf(TEXT("IN PLAY   $%.2f"),S.GetTotalWagered()),W*.49,36*K,1.5f,Cream);
    Label(S.CurrentPoint?FString::Printf(TEXT("POINT   %d"),S.CurrentPoint):FString(TEXT("COME-OUT")),W*.68,36*K,1.5f,Gold);
    FString Rolls; for(int N:History) Rolls+=FString::Printf(TEXT("%d  "),N);
    Label(Rolls.IsEmpty()?FString(TEXT("VEGAS   /   01")):Rolls,W*.88,36*K,1.12f,Cream);
    TabHover=-1; CardHover=-1;
    if(Elapsed<0){
        const auto& Pages=PitBook::Menu();
        for(int j=0;j<6;j++){
            const float X=j*W/6.f;
            if(MX>=X && MX<X+W/6.f && MY>=74*K && MY<114*K) TabHover=j;
            float Active=0;
            if(j) for(const auto& Card:Pages[j]) for(const auto& Bet:S.ActiveBets) if(Bet.Zone==Card.Zone) Active+=Bet.Amount;
            DrawRect(Page==j?FLinearColor(.08,.20,.17):Night,X,74*K,W/6.f-1,40*K);
            FString Caption(PitBook::Tabs[j]); if(Active>0) Caption+=FString::Printf(TEXT("  $%.0f"),Active);
            Label(Caption,X+W/12.f,94*K,1.12f,TabHover==j||Page==j?Gold:Active?Mint:Cream);
        }
        if(Page){
            DrawRect(FLinearColor(.005,.026,.025,.99),0,114*K,W,H-205*K);
            const auto& Cards=Pages[Page];
            const int Cols=Page==2?4:Page==5?2:Page==1?6:Page==4?7:6;
            const int Rows=(Cards.Num()+Cols-1)/Cols;
            const float CW=.94f*W/Cols,CH=FMath::Min(125.f*K,(H-276*K)/Rows);
            for(int j=0;j<Cards.Num();j++){
                const auto& Card=Cards[j];
                const float X=.03f*W+(j%Cols)*CW,Y=133*K+(j/Cols)*CH;
                if(MX>=X && MX<X+CW-5*K && MY>=Y && MY<Y+CH-5*K) CardHover=j;
                float Amt=0;int Mask=0;
                for(const auto& Bet:S.ActiveBets) if(Bet.Zone==Card.Zone){ Amt+=Bet.Amount; Mask=Bet.TargetNumber; }
                DrawRect(CardHover==j?FLinearColor(.15,.22,.16):Amt?FLinearColor(.025,.18,.12):FLinearColor(.015,.065,.058),X,Y,CW-5*K,CH-5*K);
                FString Name(Card.Title); if(Amt) Name+=FString::Printf(TEXT("   $%.0f"),Amt);
                Label(Name,X+CW*.5f,Y+CH*.31f,1.27f,Amt?Mint:Gold);
                Label(Card.Rule,X+CW*.5f,Y+CH*.63f,1.03f,Cream);
                if(Page==5 && Amt){
                    FString Hits=TEXT("Hit: "); for(int n=2;n<=12;n++) if((Mask&(1<<n)) && !(j==0&&n>6) && !(j==1&&n<8)) Hits+=FString::Printf(TEXT("%d  "),n);
                    Label(Hits,X+CW*.5f,Y+CH*.83f,1.f,Mint);
                }
            }
            const TCHAR* Notes[]={TEXT(""),TEXT("Commission on wins only   /   Buy: 5% of stake   /   Lay: 5% of profit"),TEXT("Come bets travel automatically. Add odds below their numbers. Pass odds: 3x on 4/10, 4x on 5/9, 5x on 6/8."),TEXT("One roll except Big 6 / 8. Your chip is the total stake, split across combinations."),TEXT("One roll   /   Either order   /   Doubles pay 30:1"),TEXT("Small / Tall / All start after any 7. Fire starts with a shooter: 4, 5 or 6 distinct points pay 24, 249 or 999 to 1.")};
            Label(Notes[Page],W*.5,H-117*K,1.1f,Cream);
        }
    }
    DrawRect(Night,0,H-91*K,W,91*K);
    const FString Turn=Mode->Shooter==0?FString(TEXT("YOU SHOOT")):FString::Printf(TEXT("%s   %s"),Seats[Mode->Shooter],Paused?TEXT("WAIT"):*FString::Printf(TEXT("%ds"),FMath::CeilToInt(NextThrow)));
    Label(FString::Printf(TEXT("C: %s   /   %s   /   T: Hold"),Dealers[DealerIndex],*Turn),W*.5,H-80*K,.9f,Mint);
    for(int i=0;i<Mode->Guests.Num();i++) if(const auto* Guest=Mode->Guests[i].Get()){
        const float X=(i<2?.065f:.935f)*W,Y=H*(i%2?.61f:.37f);
        if(Page==0 || Elapsed>=0){
            DrawRect(Night,X-81*K,Y-36*K,162*K,72*K);
            DrawRect(Pit::SeatColor(i),X-81*K,Y-36*K,4*K,72*K);
            Label(Seats[i+1],X,Y-21*K,1.05f,Mode->Shooter==i+1?Gold:Cream);
            Label(FString::Printf(TEXT("$%.0f  /  $%.0f bet"),Guest->PlayerBalance,Guest->GetTotalWagered()),X,Y,.94f,Cream);
            Label(FString::Printf(TEXT("Last   %+.2f"),Mode->Minds[i].Net),X,Y+20*K,.9f,Mint);
        }
    }
    Label(Elapsed>=0?FString(TEXT("Dice out!")):Call,W*.32,H-63*K,1.45f,Gold);
    if(S.RollCount && Elapsed<0) Label(FString::Printf(TEXT("%d + %d = %d     /     %+.2f"),S.LastDieA,S.LastDieB,S.LastDieA+S.LastDieB,LastNet),W*.75,H-63*K,1.5f,LastNet>=0?Mint:FLinearColor(1,.38,.27));
    const FString Help=S.PlayerBalance<5 && S.ActiveBets.IsEmpty()?FString(TEXT("R   /   New $1,000 rack")):FString::Printf(TEXT("$%.0f CHIP     L: ledger   TAB: bets    1-4: $5 / $10 / $25 / $100      Click: bet      Right-click: remove      SPACE: roll      M: %s"),Chip,Muted?TEXT("unmute"):TEXT("mute"));
    Label(Help,W*.5,H-24*K,1.24f,Cream);
}
