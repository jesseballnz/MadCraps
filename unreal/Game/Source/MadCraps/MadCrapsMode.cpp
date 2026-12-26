#include "MadCrapsMode.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "DiceActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Pit.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/PointLightComponent.h"
#include "Felt.h"
#include "Floor.h"
#include "Slots.h"
#include "House.h"
#include "BarTV.h"
#include "SportsBar.h"
#include "Golf.h"
#include "AppScreen.h"
#include "WalkFloor.h"
#include "Pool.h"
#include "Blackjack.h"
#include "RaceFeed.h"
#include "MediaTexture.h"
#include "MediaPlayer.h"
#include "PokerGame.h"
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
    House::Build(Table);
    Blackjack::Build(Table);
    SportsBar::Build(Table);
    Pool::Build(Table);
    Cast.Build(Table);
    BetGuests();
    Pit::Room(Table,0);
    auto* View = World->SpawnActor<ACameraActor>(FVector(112,-247,99), FRotator(-8,108,0));
    TableCamera=View;
    if (auto* PC = World->GetFirstPlayerController(); PC && View){
#if PLATFORM_MAC
        // Preserve hardware RT; use cached lighting at ray hits plus TSR on the local Mac.
        if(!FParse::Param(FCommandLine::Get(),TEXT("FullQuality"))){
            PC->ConsoleCommand(TEXT("r.Lumen.HardwareRayTracing.LightingMode 0"),true);
            PC->ConsoleCommand(TEXT("r.TSR.History.ScreenPercentage 100"),true);
            PC->ConsoleCommand(TEXT("r.ScreenPercentage 83"),true);
        }
#endif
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
    for(int i=0;i<Guests.Num();++i) if(Guests[i]){
        auto& Prior=Cast.People[i].Prior; Prior.Reset();
        for(const auto& Bet:Guests[i]->ActiveBets) Prior.FindOrAdd(Bet.Zone)+=Bet.Amount;
        Minds[i].Decide(*Guests[i],i,Shooter==i+1);
    }
    if(Session) Pit::GuestStacks(Session->TableActor,Guests,Session->CurrentPoint,Cast);
}
// One looping bed at a time. Recorded ElevenLabs ambience loops seamlessly via a procedural wave that refills itself.
void AMadCrapsHUD::Bed(float Dt,const FString& Want)
{
    if(Muted||Preview){ if(BedAudio.IsValid()) BedAudio->SetVolumeMultiplier(0); return; }
    if(Want!=BedName){
        BedFade=FMath::Max(0.f,BedFade-Dt*1.6f);
        if(BedFade<=0.f){
            if(BedAudio.IsValid()) BedAudio->Stop();
            BedName=Want; BedAudio=nullptr;
            TArray<uint8> Data;
            if(!Want.IsEmpty() && FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectSavedDir()/TEXT("Ambience")/(Want+TEXT(".pcm")))) && !Data.IsEmpty()){
                auto* Wave=NewObject<USoundWaveProcedural>(this);
                Wave->SetSampleRate(24000); Wave->NumChannels=1; Wave->Duration=INDEFINITELY_LOOPING_DURATION; Wave->bLooping=true;
                Wave->QueueAudio(Data.GetData(),Data.Num());
                BedAudio=UGameplayStatics::SpawnSound2D(this,Wave,0.f);
                BedData=Data; BedWave=Wave;
            }
        }
    }else BedFade=FMath::Min(1.f,BedFade+Dt*1.2f);
    if(BedWave.IsValid() && BedWave->GetAvailableAudioByteCount()<48000*4) BedWave->QueueAudio(BedData.GetData(),BedData.Num());
    if(BedAudio.IsValid()) BedAudio->SetVolumeMultiplier(.55f*BedFade);
}
void AMadCrapsHUD::Cue(FString Name,float Level,bool Dealer)
{
    if(Muted) return;
    const FString Root=Name.StartsWith(TEXT("guest")) ? FPaths::ProjectSavedDir()/TEXT("Guests") : Dealer ? FPaths::ProjectSavedDir()/TEXT("Dealer")/Dealers[DealerIndex] : FPaths::ProjectContentDir()/TEXT("PitAudio");
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*(Root/(Name+TEXT(".pcm")))) || Data.IsEmpty()) return;
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000); Wave->NumChannels=1; Wave->Duration=Data.Num()/48000.f;
    Wave->QueueAudio(Data.GetData(),Data.Num());
    UAudioComponent* Audio=nullptr;
    if(Name.StartsWith(TEXT("roll")) || Name.StartsWith(TEXT("chip")) || Name==TEXT("pay")){
        FVector Source(0,12,6);
        if(Name.StartsWith(TEXT("chip")) && Pit::Layout().IsValidIndex(Hover)){
            const auto& Spot=Pit::Layout()[Hover]; Source=FVector(Spot.X,Spot.Y,4);
        }
        Audio=UGameplayStatics::SpawnSoundAtLocation(this,Wave,Source,FRotator::ZeroRotator,Level);
    }else Audio=UGameplayStatics::SpawnSound2D(this,Wave,Level);
    if(Name.Contains(TEXT("dt_"))){
        UE_LOG(LogTemp,Display,TEXT("DartCall %s spawned=%d voices=%d"),*Name,Audio!=nullptr,Voices.Num());
        if(Audio){
            FTimerHandle Check; TWeakObjectPtr<UAudioComponent> Weak=Audio; TWeakObjectPtr<USoundWaveProcedural> W=Wave;
            GetWorldTimerManager().SetTimer(Check,FTimerDelegate::CreateWeakLambda(this,[Weak,W,Name,Bytes=Data.Num()](){
                UE_LOG(LogTemp,Display,TEXT("DartHeard %s alive=%d playing=%d consumed=%d/%d"),*Name,Weak.IsValid(),Weak.IsValid()&&Weak->IsPlaying(),W.IsValid()?Bytes-W->GetAvailableAudioByteCount():-1,Bytes);
            }),.4f,false);
        }
    }
    if(!Audio) return;
    if(Preview){
        FTimerHandle Probe;
        GetWorldTimerManager().SetTimer(Probe,FTimerDelegate::CreateWeakLambda(Wave,[Wave,Name,Bytes=Data.Num()](){
            UE_LOG(LogTemp,Display,TEXT("PitMix %s consumed=%d/%d"),*Name,Bytes-Wave->GetAvailableAudioByteCount(),Bytes);
        }),.21f,false);
    }
    if(Dealer){ if(Speaking.IsValid()) Speaking->Stop(); Speaking=Audio; }
    Voices.RemoveAll([](const auto& Ref){return !Ref.IsValid();});
    Voices.Add(Audio);
    FTimerHandle Stop;
    GetWorldTimerManager().SetTimer(Stop,FTimerDelegate::CreateWeakLambda(Audio,[Audio](){Audio->Stop();}),Wave->Duration+.05f,false);
}
void AMadCrapsHUD::Sfx(const TCHAR* Name,float Level)
{
    if(Muted) return;
    static TMap<FString,TArray<uint8>> Cache;
    auto& Data=Cache.FindOrAdd(Name);
    if(Data.IsEmpty()) FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectSavedDir()/TEXT("Sfx")/(FString(Name)+TEXT(".pcm"))));
    if(Data.IsEmpty()) return;
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000); Wave->NumChannels=1; Wave->Duration=Data.Num()/48000.f;
    Wave->QueueAudio(Data.GetData(),Data.Num());
    auto* Audio=UGameplayStatics::SpawnSound2D(this,Wave,Level);
    if(!Audio) return;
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
    static const bool TestPacing=FParse::Param(FCommandLine::Get(),TEXT("PacingReview"));
    FKey ReviewPress;
    const auto Press=[PC,&ReviewPress](FKey Key){return !TestPacing && (Key==ReviewPress || PC->WasInputKeyJustPressed(Key));};
    if(Press(EKeys::M)){
        Muted=!Muted; SportsBar::Quiet(Muted); RoomTimer=0;
        for(auto& Ref:Voices) if(Ref.IsValid()) Ref->Stop();
    }
    if(!Walking && Elapsed<0 && !Blackjack::Seated() && Press(EKeys::L)){ LedgerOpen=!LedgerOpen; LedgerPage=0; Hover=-1; }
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
    static bool DieShot=false, HouseShot=false, PeopleShot=false, TableShot=false;
    if(FilmClock==0){ Preview=FParse::Param(FCommandLine::Get(),TEXT("PitReview")); DieShot=FParse::Param(FCommandLine::Get(),TEXT("DieReview")); HouseShot=FParse::Param(FCommandLine::Get(),TEXT("HouseReview")); PeopleShot=FParse::Param(FCommandLine::Get(),TEXT("PeopleReview")); TableShot=FParse::Param(FCommandLine::Get(),TEXT("TableReview")); }
    const float Step=FMath::Min(.06f,Dt);
    FilmClock+=Step;
    {   // Blackjack (J): owns input, camera and sound while seated, so the pit waits.
        Blackjack::Io Seat{PC,Mode->TableCamera.Get(),&S.PlayerBalance,&Chip,Step,
            Elapsed<0 && Landing<=0 && !Walking && !House::Seated() && AtSlots<0 && !SportsBar::Inside()};
        // Miles's roulette result lines talk about numbers and spins.
        Seat.Call=[this](const TCHAR* Name,float Level){ if(DealerIndex!=1 || !FString(Name).StartsWith(TEXT("rl_"))) Cue(Name,Level,true); };
        Seat.Sound=[this](const TCHAR* Name,float Level){ Sfx(Name,Level); };
        if(Blackjack::Run(Seat)){ Hover=-1; CleanView=false; Bed(Dt,TEXT("poker")); return; }
    }
    if(TestPacing){
        static double Start=FPlatformTime::Seconds(),Last=Start;
        static int Phase=0; static TArray<double> Samples;
        double Now=FPlatformTime::Seconds(),Age=Now-Start;
        if(Phase>0 || Age>3) Samples.Add((Now-Last)*1000);
        Last=Now;
        if(Age>9 && !Samples.IsEmpty()){
            Samples.Sort(); int N=Samples.Num(),Slow=0;double Total=0; for(double Ms:Samples){Total+=Ms;Slow+=Ms>50;}
            int W,H; PC->GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PACING phase=%d %dx%d fps=%.1f p95=%.1f over50=%d/%d"),Phase,W,H,1000*N/Total,Samples[N*95/100],Slow,N);
            Samples.Reset();Start=Now;++Phase;
            if(Phase==1 || Phase==7) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Pace%d.png"),Phase),true,false);
            if(Phase==8) FPlatformMisc::RequestExit(false);
        }
    }
    static const bool Heritage=FParse::Param(FCommandLine::Get(),TEXT("HeritageReview"));
    static int DisplayCase=0;
    if(Heritage){
        if(FilmClock>2 && !SportsBar::Inside()) SportsBar::Toggle();
        if(DisplayCase<4 && FilmClock>8+DisplayCase*4.5){
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Heritage%d.png"),DisplayCase),false,false); ++DisplayCase;
        }
        if(FilmClock>23) FPlatformMisc::RequestExit(false);
    }
    static const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("RoomAudit"));
    if(Audit){
        static double Start=FPlatformTime::Seconds(), Last=Start;
        static TArray<double> Frames;
        const double Now=FPlatformTime::Seconds(), Time=Now-Start, Delta=(Now-Last)*1000.; Last=Now;
        static int Phase=0;
        if(Phase==0 && Time>=5){ SportsBar::Toggle(); Phase++; }
        if(Phase==1 && Time>=9 && Time<24){
            Frames.Add(Delta);
            SportsBar::LookAt(65.*FMath::Sin((Time-9.)*2.*PI/15.),1.);
        }
        if(Phase==1 && Time>=24){
            Phase++; Frames.Sort(); double Total=0; int Slow=0;
            for(double V:Frames){Total+=V; Slow+=V>50.;}
            if(Frames.Num()) UE_LOG(LogTemp,Display,TEXT("ROOM AUDIT n=%d fps=%.2f median=%.2f p95=%.2f p99=%.2f over50=%d"),Frames.Num(),1000.*Frames.Num()/Total,Frames[Frames.Num()/2],Frames[Frames.Num()*95/100],Frames[Frames.Num()*99/100],Slow);
        }
        if(Phase>=2 && Phase<=5){
            const int I=Phase-2; const float Y[]={17,61,-58,0}; SportsBar::LookAt(Y[I],I==1?-4:2);
            if(Time>26.+I*2.){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Room%d.png"),I),true,false); Phase++;}
        }
        if(Time>33.) FPlatformMisc::RequestExit(false);
    }
    const bool SalonReview=FParse::Param(FCommandLine::Get(),TEXT("SalonReview"));
    const auto Crossed=[&](float At){return FilmClock>=At && FilmClock-Step<At;};
    ResultTime=FMath::Max(0.f,ResultTime-Step);WheelHold=FMath::Max(0.f,WheelHold-Step);
    if(FParse::Param(FCommandLine::Get(),TEXT("TVTest"))){
        static bool Opened=false; static float Wait=0;
        if(!Opened){Opened=true;BarTV::Start(this,1);}
        Wait+=Dt;
        if(Wait>4&&Wait-Dt<=4)UE_LOG(LogTemp,Display,TEXT("BarTV 4s playing=%d"),BarTV::Playing());
        if(Wait>12){UE_LOG(LogTemp,Display,TEXT("BarTV 12s playing=%d tex=%d"),BarTV::Playing(),BarTV::Texture()?(int)BarTV::Texture()->GetWidth():-1);FPlatformMisc::RequestExit(false);}
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VisitReview"))){
        if(Crossed(3.f)){SportsBar::Toggle(); SportsBar::DartsToggle(); SportsBar::StartDarts(true);}
        if(Crossed(26.f)) SportsBar::StartDarts(false);
        for(float T:{6.f,8.6f,11.2f,15.4f,18.f,20.6f,27.f,29.6f,32.2f}) if(Crossed(T)) SportsBar::Throw();
        int Index=0; for(float T:{5.8f,7.5f,12.7f,15.1f,22.f,25.f,43.5f,47.f}){
            if(Crossed(T))FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Leg%d.png"),Index),true,false); ++Index;
        }
        if(FilmClock>48.f) FPlatformMisc::RequestExit(false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("AimReview"))){
        if(Crossed(3.f)){SportsBar::Toggle(); SportsBar::DartsToggle(); SportsBar::StartDarts(true);}
        if(Crossed(6.f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Aim0.png"),true,false);
        for(float T:{7.f,9.6f,12.2f}) if(Crossed(T)) SportsBar::Throw();
        if(Crossed(15.f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Aim1.png"),true,false);
        if(FilmClock>16.f) FPlatformMisc::RequestExit(false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("BarReview")) && Crossed(.3f)) SportsBar::Toggle();
    if(FParse::Param(FCommandLine::Get(),TEXT("RemoteReview"))){
        if(Crossed(.3f)) ReviewPress=EKeys::B;
        if(Crossed(1.f)) ReviewPress=EKeys::R;
        if(Crossed(45.f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Remote0.png"),true,false);
        if(Crossed(46.f)) ReviewPress=EKeys::Right;
        if(Crossed(47.f)) ReviewPress=EKeys::Down;
        if(Crossed(51.5f)) ReviewPress=EKeys::Escape;
        if(Crossed(52.f)) UE_LOG(LogTemp,Display,TEXT("Remote released=%d inside bar=%d"),!SportsBar::Remote(),SportsBar::Inside());
        if(Crossed(51.f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Remote1.png"),true,false);
        if(Crossed(53.f)) FPlatformMisc::RequestExit(false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("TankReview"))){
        if(Crossed(.3f)){SportsBar::Toggle(); SportsBar::TankView();}
        int Shot=0; for(float T:{8.f,10.f,13.f}){ if(Crossed(T)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Tank%d.png"),Shot),true,false); ++Shot; }
        if(Crossed(15.f)) SportsBar::TankView();
        if(Crossed(18.f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Tank3.png"),true,false);
        if(FilmClock>20.f) FPlatformMisc::RequestExit(false);
    }
    const bool PokerReview=FParse::Param(FCommandLine::Get(),TEXT("PokerReview"));
    if(PokerReview && Crossed(.3f))House::Toggle(0);
    const bool FloorTest=FParse::Param(FCommandLine::Get(),TEXT("FloorReview"));
    if(FloorTest && Crossed(10.f)){
        const FVector Eye=Mode->TableCamera->GetActorLocation();
        AtSlots=Floor::CabinetAt(Eye,(FVector(-138,399.4,109)-Eye).GetSafeNormal());
        UE_LOG(LogTemp,Display,TEXT("Reel pickup %d"),AtSlots);
    }
    if(FloorTest && Crossed(19.f))AtSlots=9;
    if(SalonReview && Crossed(.2f)){
        const float Initial=S.PlayerBalance;
        S.PlaceBet(ECrapsBetZone::Field,5);S.PlaceBet(ECrapsBetZone::Field,10);
        const float Placed=S.PlayerBalance;
        S.RemoveBet(ECrapsBetZone::Field);const float Single=S.PlayerBalance;
        S.RemoveAllRemovableBets();S.RemoveAllRemovableBets();
        UE_LOG(LogTemp,Display,TEXT("RefundCheck %.2f -> %.2f -> %.2f -> %.2f remaining %.2f"),Initial,Placed,Single,S.PlayerBalance,S.GetTotalWagered());
    }
    if(SalonReview && Crossed(.5f))House::Toggle(1);
    if(SalonReview && Crossed(9.6f)){House::Act(House::Leave,Chip,S.PlayerBalance,Call);AtSlots=0;ResultTime=0;}
    const bool InLounge=SportsBar::Inside();
    const int Clicks=InLounge?0:Mode->Cast.Update(Step);
    Pit::TickLife(Step);
    if(Clicks) Cue(TEXT("chip"),.48f);
    if(!InLounge || SlotBusy || AtSlots>=0){
        const auto Pulse=Floor::Tick(Step,AtSlots);
        if(Pulse.PlayerDone){
            SlotBusy=false;ResultTime=3.f;
            S.PlayerBalance+=Pulse.WinCents/100.f;
            Call=Pulse.WinCents?FString::Printf(TEXT("Slots paid $%.2f"),Pulse.WinCents/100.f):FString(TEXT("Slots   /   no line"));
            if(Pulse.WinCents){ Cue(TEXT("pay"),.5f); Sfx(Pulse.WinCents>=Pulse.StakeCents*20&&Pulse.StakeCents>0?TEXT("slot_jackpot"):TEXT("slot_win"),.8f); }
            else Sfx(TEXT("slot_lose"),.5f);
        }
    }
    const bool WasSpinning=House::SpinLeft()>0;
    const float SpinBefore=House::SpinLeft(), RackBefore=S.PlayerBalance;
    if(Elapsed<0) House::Tick(Step,S.PlayerBalance,Call);
    // Ball rattle starts as the ball leaves the track, not after it has landed.
    if(SpinBefore>House::DropAt && House::SpinLeft()<=House::DropAt && House::Seat()==1) Sfx(TEXT("roulette_ball"),.7f);
    // Must run every frame: the tables and slots return early below, and an unfed loop runs dry.
    {
        FString Want=TEXT("floor");
        if(House::Seat()==0) Want=TEXT("poker");
        else if(AtSlots>=0) Want=TEXT("slots");
        else if(House::Seat()==1) Want=TEXT("lounge");
        Bed(Step,Want);
    }
    SportsBar::Tick(Step);
    {FString C; while(SportsBar::TakeCue(C)){ if(C.StartsWith(TEXT("sfx:"))) Sfx(*C.Mid(4),.9f); else Cue(C,.9f,!C.StartsWith(TEXT("guest"))); }}
    RaceFeed::Tick(Step);
    {   // Pool: owns input and camera while you're at the table.
        Pool::Io Table{PC,Mode->TableCamera.Get(),Step};
        Table.Sound=[this](const TCHAR* Name,float Level){ Sfx(Name,Level); };
        if(Pool::Run(Table)){ Hover=-1; CleanView=false; Bed(Dt,BedName); return; }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RaceTest"))){
        static int Phase=0; static double T0=0; T0+=Step;
        const auto& Bd=RaceFeed::Board();
        auto Log=[&](const TCHAR* Tag){UE_LOG(LogTemp,Display,TEXT("RaceTest %s valid=%d msg='%s' event=%s head='%s' desc='%s' cond='%s' start='%s' runners=%d first='%s'"),Tag,Bd.bValid,*Bd.Message,*Bd.EventId,*Bd.Heading,*Bd.Description,*Bd.Conditions,*Bd.StartAndStatus,Bd.Runners.Num(),Bd.Runners.Num()?*Bd.Runners[0].Name:TEXT(""));};
        if(Phase==0&&T0>4){Log(TEXT("auto-next"));Phase=1;auto Ids=RaceFeed::EventIds();if(Ids.Num()>2)RaceFeed::SetEvent(Ids[2]);}
        else if(Phase==1&&T0>5){Log(TEXT("exact-event"));Phase=2;RaceFeed::SetEvent(TEXT("00000000-0000-0000-0000-000000000000"));}
        else if(Phase==2&&T0>6){Log(TEXT("missing-event-no-substitute"));Phase=3;RaceFeed::SetEvent(FString());RaceFeed::DebugSkew(200);}
        else if(Phase==3&&T0>8){Log(TEXT("stale-200s"));Phase=4;RaceFeed::DebugSkew(-200);}
        else if(Phase==4&&T0>10){Log(TEXT("future-200s"));Phase=5;RaceFeed::DebugSkew(0);}
        else if(Phase==5&&T0>12){Log(TEXT("recovered"));Phase=6;}
        else if(Phase==6&&T0>13) FPlatformMisc::RequestExit(false);
    }
    {FString Clip,Words; if(House::TakeLine(Clip,Words)) Cue(Clip,.9f);}
    {   // Table staff chatter: dealer at roulette / poker, host, waitress and punters at the slots.
        static int Last=-2; const int Now=House::Seated()?House::Seat():AtSlots>=0?5:-1;
        if(Now!=Last){ Last=Now; if(Now==1) Cue(TEXT("rl_open"),.8f,true); else if(Now==0) Cue(TEXT("pk_chat"),.7f,true); StaffChat=9.f+FMath::FRand()*6.f; SlotChat=7.f; }
        if(Now>=0){
            StaffChat-=Step;
            if(StaffChat<=0){
                StaffChat=12.f+FMath::FRand()*10.f;
                if(Now==1&&House::SpinLeft()<=0) Cue(FMath::RandBool()?TEXT("rl_again"):TEXT("rl_open"),.7f,true);
                else if(Now==0) Cue(TEXT("pk_chat"),.65f,true);
                else if(Now==5){
                    const TCHAR* Who[]={TEXT("host"),TEXT("waitress"),TEXT("player")};
                    Cue(FString::Printf(TEXT("guestsl_%s%d"),Who[FMath::RandRange(0,2)],FMath::RandRange(0,3)),.5f);
                }
            }
        }
    }
    if(WasSpinning && House::SpinLeft()<=0 && House::Seat()==1){WheelHold=1.15f;ResultTime=4.f;if(S.PlayerBalance>RackBefore)Sfx(TEXT("roulette_win"),.5f);Cue(FString::Printf(TEXT("rl_num%d"),House::LastSpin()),.8f,true);StaffChat=6.f+FMath::FRand()*5;}
    if(House::Seated()||AtSlots>=0){
        if(Press(EKeys::MouseScrollUp)||Press(EKeys::Equals))SalonZoom=FMath::Min(12.f,SalonZoom+3);
        if(Press(EKeys::MouseScrollDown)||Press(EKeys::Hyphen))SalonZoom=FMath::Max(-12.f,SalonZoom-3);
        if(Press(EKeys::Home))SalonZoom=0;
    }else SalonZoom=0;

    if(Elapsed<0 && !Landing && (Chatter-=Step)<=0){
        if(!Speaking.IsValid() || !Speaking->IsPlaying()){
            for(int n=0;n<4;n++){
                const int Seat=(Talker+n)%4;
                if(Mode->Cast.People[Seat].Count){
                    Cue(FString::Printf(TEXT("guest%d_%d"),Seat,History.IsEmpty()?0:1),.47f);
                    Talker=(Seat+1)%4;break;
                }
            }
            Chatter=10000;
        }
    }
    static const bool WalkTest=FParse::Param(FCommandLine::Get(),TEXT("WalkReview"));
    auto WalkMode=[&](bool On){
        Walking=On; Hover=-1; CleanView=false; PC->bShowMouseCursor=!On;
        if(On){
            WalkEye=SportsBar::Inside()?SportsBar::Eye():FVector(0,-250,74);
            WalkAim=SportsBar::Inside()?(SportsBar::Aim()-WalkEye).Rotation():FRotator(-6,90,0);
            PC->SetInputMode(FInputModeGameOnly());
        }else{
            FInputModeGameAndUI Input;Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Input);
        }
    };
    const bool WasWalking=Walking;
    if(!Walking && Elapsed<0 && Landing<=0 && !House::Seated() && AtSlots<0 && !SportsBar::Darts() && !SportsBar::Remote() && !Golf::Active() &&
        (Press(EKeys::Tab)||Press(EKeys::W)||(WalkTest&&Crossed(2)))) WalkMode(true);
    if(Walking){
        auto Key=[&](FKey K){return double(PC->IsInputKeyDown(K));};
        float X=0,Y=0;PC->GetInputMouseDelta(X,Y);
        WalkAim.Yaw=FRotator::NormalizeAxis(WalkAim.Yaw+X*.14+(Key(EKeys::Right)-Key(EKeys::Left))*100*Step);
        WalkAim.Pitch=FMath::Clamp(WalkAim.Pitch+Y*.14+(Key(EKeys::Up)-Key(EKeys::Down))*75*Step,-72.,72.);
        FVector Local(Key(EKeys::W)-Key(EKeys::S),Key(EKeys::D)-Key(EKeys::A),0);
        FVector Move=FRotator(0,WalkAim.Yaw,0).RotateVector(Local.GetSafeNormal())*(Key(EKeys::LeftShift)?345.:185.)*Step;
        if(WalkTest){
            static int Index=0;
            const FVector Way[]={{330,-250,74},{230,-330,74},{230,-775,74},{330,-1140,74},{120,-1140,74},{120,-1710,74},{120,-1140,74},{420,-1140,74},{330,-775,74},{330,-250,74}};
            if(Index<10){
                FVector To=Way[Index]-WalkEye; WalkAim=To.Rotation();Move=To.GetClampedToMaxSize(180.*Step);
                if(To.Size()<40.){
                    UE_LOG(LogTemp,Display,TEXT("WALK point=%d x=%.1f y=%.1f bar=%d"),Index,WalkEye.X,WalkEye.Y,SportsBar::Inside());
                    Index++;
                }
            }else Move=FVector::ZeroVector;
            if(Index==10||FilmClock>36)FPlatformMisc::RequestExit(false);
            for(int i=0;i<5;i++) if(Crossed(4.2f+i*2.45f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Walk%d.png"),i),true,false);
        }
        WalkFloor::Move(WalkEye,Move);
        const bool InBar=WalkEye.Y<-1036;
        if(InBar!=SportsBar::Inside())SportsBar::Toggle();
        if(InBar&&Press(EKeys::T))SportsBar::Channel();
        if(InBar&&Press(EKeys::G)){WalkMode(false);Golf::Enter();return;}
        if(InBar&&Press(EKeys::R)){WalkMode(false);SportsBar::RemoteToggle();return;}
        if(InBar&&(Press(EKeys::Q)||(Press(EKeys::E)&&Pool::Near(WalkEye)))){WalkMode(false);Pool::Enter();return;}
        if(InBar&&Press(EKeys::N)){auto Ids=RaceFeed::EventIds();if(Ids.Num())RaceFeed::SetEvent(Ids[(Ids.Find(RaceFeed::Event())+1)%Ids.Num()]);}
        if(Press(EKeys::B)){WalkMode(false);SportsBar::Toggle();}
        else if(Press(EKeys::Tab)||Press(EKeys::Escape))WalkMode(false);
        else if(Press(EKeys::E)){
            if(InBar){if(WalkEye.X<-410 && WalkEye.Y<-1580)SportsBar::DartsToggle();WalkMode(false);}
            else if(WalkEye.Y>-421){
                WalkMode(false);
                if(WalkEye.Y>270)AtSlots=FMath::Clamp(FMath::RoundToInt((WalkEye.X+322.)/92.),0,7);
                else if(FMath::Abs(WalkEye.X)>295) House::Toggle(WalkEye.X<0?0:1);
            }
        }
    }
    if(!Walking&&!WasWalking){
    if(Elapsed<0 && Press(EKeys::G) && !SportsBar::Inside()){ Venue=(Venue+1)%4; Pit::Room(S.TableActor,Venue); Wide=true; }
    if(Elapsed<0 && Press(EKeys::V)) { Wide=!Wide; Hover=-1; }
    if(Elapsed<0 && !House::Seated() && AtSlots<0){
        if(Press(EKeys::Z)){Wide=true;Zoom=56;Rail=90;Tilt=0;}
        if(Press(EKeys::MouseScrollUp)||Press(EKeys::Equals)){Wide=true;Zoom=FMath::Min(66.f,Zoom+4.f);}
        if(Press(EKeys::MouseScrollDown)||Press(EKeys::Hyphen)) Zoom=FMath::Max(-6.f,Zoom-4.f);
    }
    if(!TestPacing && Wide && Elapsed<0 && !House::Seated() && AtSlots<0){
        Rail=FMath::Clamp(Rail+Step*92.f*(float(PC->IsInputKeyDown(EKeys::Left))-float(PC->IsInputKeyDown(EKeys::Right))),-140.f,140.f);
        Tilt=FMath::Clamp(Tilt+Step*23.f*(float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down))),-12.f,21.f);
        if(Press(EKeys::Home)){Rail=0; Tilt=0; Zoom=0;}
        if(Press(EKeys::H)) CleanView=!CleanView;
    }
    if(!Wide) CleanView=false;

    }
    Landing=FMath::Max(0.f,Landing-Step);
    SlotArrival=AtSlots<0?0.f:FMath::Min(2.2f,SlotArrival+Step);
    if(Mode->TableCamera){
        auto* Cam=Mode->TableCamera.Get();
        int32 VX=0,VY=0; PC->GetViewportSize(VX,VY);
        float Fov=float(Felt::Lens(VY>0?double(VX)/VY:16./9.));
        FVector Goal(0,0,310); FRotator Aim(-90,90,0);
        const bool Flight=Wide && (Elapsed>=0 || Landing>0);
        const bool SeatTest=FParse::Param(FCommandLine::Get(),TEXT("SeatReview"));
        if(FloorTest && FilmClock<7){Goal=FVector(0,55,176);Aim=(FVector(0,242,2)-Goal).Rotation();Fov=98;}
        else if(SeatTest){Wide=true;Zoom=FilmClock>8?56.f:0.f;Rail=FilmClock>8?90.f:0.f;}
        if(TableShot){
            CleanView=true;
            if(FilmClock<2.6f){Goal=FVector(0,-490,250);Aim=(FVector(0,0,8)-Goal).Rotation();Fov=68.f;}
            else if(FilmClock<4.5f){Goal=FVector(78,-10,250);Aim=(FVector(96,8,0)-Goal).Rotation();Fov=58.f;}
            else{Goal=FVector(70,-210,130);Aim=(FVector(120,4,6)-Goal).Rotation();Fov=64.f;}
        }else if(FloorTest && FilmClock<7){}else if(SalonReview && FilmClock>16.1){
            AtSlots=-1; CleanView=true;
            if(Crossed(16.1f)){
                S.PlaceBet(ECrapsBetZone::Field,500);Pit::Stack(S,PreferredSpots);
                UE_LOG(LogTemp,Display,TEXT("ChipCheck stake=%.2f"),S.GetTotalWagered());
            }
            Goal=FVector(45.2,-42,25);Aim=(FVector(45.2,-25,.5)-Goal).Rotation();Fov=23;
        }else if(DieShot && S.TableActor){
            CleanView=true;
            if(S.TableActor->DiceA){ S.TableActor->DiceA->SetActorLocation(FVector(-7.f,-24,16)); S.TableActor->DiceA->SnapToFaces(6,0); }
            if(S.TableActor->DiceB){ S.TableActor->DiceB->SetActorLocation(FVector(7.f,-24,16)); S.TableActor->DiceB->SnapToFaces(5,0); }
            Goal=FVector(11,-58,38); Aim=(FVector(0,-24,16)-Goal).Rotation(); Fov=34.f;
        }else if(PeopleShot){
            if(FilmClock<2.5f){Goal=FVector(0,172,85);Aim=(FVector(0,438,14)-Goal).Rotation();Fov=83.f;}
            else if(FilmClock<5.f){Goal=FVector(-560,-351,280);Aim=FRotator(-30.8,90,0);Fov=70.f;}
            else if(FilmClock<7.f){Goal=FVector(560,-370,242);Aim=FRotator(-22.5,90,0);Fov=72.f;}
            else if(FilmClock>10.4f){Goal=FVector(100,-375,129);Aim=FRotator(-8,103,0);Fov=83.f;}
            else if(FilmClock<8.15f){ Goal=FVector(112,-247,99); Aim=FRotator(-8,108,0); Fov=70.f; }
            else { Goal=FVector(0,330,215); Aim=(FVector(0,545,190)-Goal).Rotation(); Fov=75.f; }
        }else if(Heritage && SportsBar::Inside()){
            const int Shot=FMath::Clamp(int((FilmClock-4.f)/4.5f),0,3);
            const double Centers[]={101,-88,101,290};
            Goal=FVector(Shot==0?212.:Shot==2?460.:410.,Centers[Shot]-1500,Shot==0?89.:132.);
            Aim=(FVector(685,Centers[Shot]-1500,132)-Goal).Rotation(); Fov=Shot==0?74.f:Shot==2?65.f:56.f;
        }else if(Golf::Camera(Goal,Aim,Fov)){
            CleanView=false;
        }else if(SportsBar::Inside()){
            CleanView=false; Goal=SportsBar::Eye(); Aim=(SportsBar::Aim()-Goal).Rotation(); Fov=SportsBar::Replaying()?34.f:SportsBar::Remote()?40.f:SportsBar::Darts()?26.f:SportsBar::Tank()?58.f:78.f;
        }else if(HouseShot){
            CleanView=true;
            const bool Wheel=FilmClock>2.2f;
            if(!Wheel){
                const FVector Seat(-560,-10,66);
                Goal=Seat+FVector(0,-150,118); Aim=(Seat+FVector(0,8,0)-Goal).Rotation(); Fov=50.f;
            }else if(FilmClock<3.7f){
                Goal=FVector(560,-228,162);
                Aim=(FVector(560,-62,58)-Goal).Rotation(); Fov=58.f;
            }else if(FilmClock>7.2f){
                Goal=FVector(549,-103,132);Aim=(FVector(451,-78,125)-Goal).Rotation();Fov=40.f;
            }else if(FilmClock>5.2f){
                Goal=FVector(563,-254,144);Aim=(FVector(560,-9,105)-Goal).Rotation();Fov=88.f;
            }else{
                Goal=FVector(456,-6,104);
                Aim=(FVector(560,52,70)-Goal).Rotation(); Fov=36.f;
            }
        }else if(House::Seated()){
            const FVector Seat=House::Lens();
            const float Establish=FMath::Clamp(float((-Seat.Y-60.)/165.),0.f,1.f);
            if(House::Seat()==1){
                const double Drift=sin(FilmClock*.46)*3.;
                Goal=FMath::Lerp(FVector(560+Drift,-178,251),FVector(560,-366,242),double(Establish));
                FVector Target=FMath::Lerp(FVector(560,-81,64),FVector(560,-20,68),double(Establish));
                Fov=72.f+Establish*4.f-SalonZoom;
                if(House::SpinLeft()>0||WheelHold>0){
                    Goal=FVector(560+22*sin(FilmClock*.75),-25,169);
                    Target=FVector(560,43,69); Fov=78.f;
                }
                Aim=(Target-Goal).Rotation();
            }else{
                const double Intro=FMath::Clamp((-Seat.Y-20.)/235.,0.,1.);
                Goal=FVector(-560+sin(FilmClock*.47)*2,-190-116*Intro,238-31*Intro);
                Aim=(FVector(-560,8,82+18*Intro)-Goal).Rotation(); Fov=66.f-SalonZoom+6*Intro;
            }
        }else if(AtSlots>=0){
            const FVector Seat=Floor::Lens(AtSlots);
            Goal=Seat+FVector(1.7*sin(FilmClock*.58),-24,19);
            Aim=(Seat+FVector(0,60,12)-Goal).Rotation();
            const double Room=1.-FMath::SmoothStep(.8,2.2,double(SlotArrival));
            Goal=FMath::Lerp(Goal,FVector(0,172,125),Room);
            Aim=FMath::Lerp(Aim,(FVector(0,438,52)-FVector(0,172,125)).Rotation(),Room);
            Fov=78.f+5.f*Room-SalonZoom;
        }else if(Wide){
            const float t=FMath::Clamp(FilmClock/4.5f,0.f,1.f);
            const float Intro=1-t*t*(3-2*t);
            const float X=Rail+Intro*112.f+4.f*FMath::Sin(FilmClock*.32f);
            Goal=FVector(X,-229-94*Intro,230-124*Intro+1.1f*FMath::Sin(FilmClock*.71f));
            Aim=(FVector(X*.12,0,16+63*Intro)-Goal).Rotation(); Aim.Pitch+=Tilt;
            Fov=78.f+Intro*8-Zoom;
            const double Close=FMath::SmoothStep(15.,54.,double(Zoom));
            Goal=FMath::Lerp(Goal,FVector(Rail,-65,185),Close);
            const FVector FocusBet(Rail,52,1);
            FRotator BetAim=(FocusBet-Goal).Rotation();BetAim.Pitch+=Tilt;
            Aim=FMath::Lerp(Aim,BetAim,Close);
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
        if(Walking){Goal=WalkEye; Aim=WalkAim; Fov=82; CleanView=false;}
        const float Alpha=(Walking||WasWalking)?1.f:1.f-FMath::Exp(-(Flight?14.f:Wide?3.4f:8.f)*Step);
        Cam->SetActorLocationAndRotation(FMath::Lerp(Cam->GetActorLocation(),Goal,double(Alpha)),
            FQuat::Slerp(Cam->GetActorQuat(),Aim.Quaternion(),Alpha));
        auto* Optics=Cam->GetCameraComponent();
        Optics->SetFieldOfView(FMath::Lerp(Optics->FieldOfView,Fov,Alpha));
        if(DieShot||HouseShot||PeopleShot||TableShot||Golf::Snap()){ Cam->SetActorLocationAndRotation(Goal,Aim); Optics->SetFieldOfView(Fov); }
    }
    if(TableShot){
        if(Crossed(.5f)){S.PlaceBet(ECrapsBetZone::PassLine,25);S.PlaceBet(ECrapsBetZone::Field,10);Pit::Stack(S,PreferredSpots);}
        if(Crossed(1.5f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TableWide.png"),true,false);
        if(Crossed(3.3f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TableEnd.png"),true,false);
        if(Crossed(4.6f)){Pit::PlanThrow(S.TableActor,Paths);Elapsed=0;A=6;B=5;}
        if(Crossed(6.4f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TableThrow.png"),true,false);
        if(FilmClock>7.2f) FPlatformMisc::RequestExit(false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("SeatReview"))){
        auto ShotAt=[&](float T,const TCHAR* Name){if(FilmClock>=T&&FilmClock-Step<T)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);};
        ShotAt(5.4f,TEXT("RailA.png"));ShotAt(6.1f,TEXT("RailB.png"));ShotAt(7.8f,TEXT("RailC.png"));ShotAt(10.3f,TEXT("FarBets.png"));
        if(FilmClock>11)FPlatformMisc::RequestExit(false);
    }
    // Only the isolated review process takes these frames and exits.
    if(Preview){
        const float Times[]={1.3f,6.f,6.6f,7.99f,10.6f,12.3f,13.9f,16.f};
        if(CaptureStep<8 && FilmClock>=Times[CaptureStep]){
            const int Shot=CaptureStep++;
            if(Shot==2){S.PlaceBet(ECrapsBetZone::PassLine,10); Pit::Stack(S,PreferredSpots); Mode->Cast.Update(0,true); Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; A=3; B=5;}
            else if(Shot==5){Mode->Cast.Update(0,true); Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; A=4; B=2;}
            else if(Shot==7) FPlatformMisc::RequestExit(false);
            else FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("PitReview%d.png"),Shot),true,false);
        }
        if(CaptureStep==4 && FilmClock>9.91f) Wide=false;
        if(FilmClock>=1.52f && FilmClock-Step<1.52f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Reach.png"),true,false);
        if(FilmClock>=9.78f && FilmClock-Step<9.78f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("NewBets.png"),true,false);
        if(CaptureStep==5 && FilmClock>11) Wide=true;
    }
    if(DieShot && FilmClock>=1.1f && FilmClock-Step<1.1f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("DieFace.png"),true,false);
    if(DieShot && FilmClock>=2.2f) FPlatformMisc::RequestExit(false);
    if(HouseShot && FilmClock>=1.3f && FilmClock-Step<1.3f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("PokerRoom.png"),true,false);
    if(HouseShot && FilmClock>=3.4f && FilmClock-Step<3.4f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("WheelRoom.png"),true,false);
    if(HouseShot && FilmClock>=4.8f && FilmClock-Step<4.8f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("WheelClose.png"),true,false);
    if(HouseShot && Crossed(6.8f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("WheelGuests.png"),true,false);
    if(HouseShot && Crossed(8.6f)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("WheelFace.png"),true,false);
    if(HouseShot && FilmClock>=9.2f) FPlatformMisc::RequestExit(false);
    if(PeopleShot){
        auto Frame=[&](float When,const TCHAR* File){if(FilmClock>=When && FilmClock-Step<When)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,true,false);};
        Frame(2.f,TEXT("SlotHall.png")); Frame(4.f,TEXT("PokerHall.png")); Frame(6.f,TEXT("WheelHall.png"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("BarReview"))){
        if(FilmClock>=6.f && FilmClock-Step<6.f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Bar0.png"),true,false);
        if(FilmClock>=7.f && FilmClock-Step<7.f) SportsBar::LookAt(-62,4);
        if(FilmClock>=9.f && FilmClock-Step<9.f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Bar1.png"),true,false);
        if(FilmClock>=10.f && FilmClock-Step<10.f) SportsBar::LookAt(78,2);
        if(FilmClock>=12.f && FilmClock-Step<12.f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Bar2.png"),true,false);
        if(FilmClock>=13.f && FilmClock-Step<13.f){ SportsBar::LookAt(70,0); SportsBar::DartsToggle(); }
        if(FilmClock>=14.f && FilmClock-Step<14.f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Dart0.png"),true,false);
        for(float T:{14.5f,17.5f}) if(FilmClock>=T && FilmClock-Step<T) SportsBar::Throw();
        if(FilmClock>=16.2f && FilmClock-Step<16.2f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Dart1.png"),true,false);
        if(FilmClock>=19.5f && FilmClock-Step<19.5f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Dart2.png"),true,false);
        if(FilmClock>=20.f) FPlatformMisc::RequestExit(false);
    }
    if(PeopleShot && FilmClock>=8.f && FilmClock-Step<8.f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("People.png"),true,false);
    if(PeopleShot && FilmClock>=8.7f && FilmClock-Step<8.7f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("FishA.png"),true,false);
    if(PeopleShot && FilmClock>=10.1f && FilmClock-Step<10.1f) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("FishB.png"),true,false);
    if(PeopleShot && FilmClock>=10.4f){
        int Next=FMath::Min(3,int((FilmClock-10.4f)/1.6f));
        if(Next!=Venue){Venue=Next;Pit::Room(S.TableActor,Venue);}
        float When=11.55f+Next*1.6f;
        if(FilmClock>=When && FilmClock-Step<When)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Venue%d.png"),Next),true,false);
        if(FilmClock>17.f)FPlatformMisc::RequestExit(false);
    }
    if(FloorTest){
        const float Times[]={2,4,6.8,9.8,12.9,14,15.6,17,18.8,20.9,23.6};
        for(int i=0;i<11;i++)if(Crossed(Times[i]))FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Visit%d.png"),i),true,false);
        if(FilmClock>24)FPlatformMisc::RequestExit(false);
    }
    if(SalonReview){
        auto Shot=[&](float At,const TCHAR* Name){if(Crossed(At))FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);};
        Shot(1.25,TEXT("Salon.png"));Shot(3.9,TEXT("Betting.png"));Shot(5.45,TEXT("Rotor.png"));Shot(7.4,TEXT("Pocket.png"));Shot(9.4,TEXT("WheelPaid.png"));
        Shot(12.95,TEXT("Cabinet.png"));Shot(13.85,TEXT("Rolling.png"));Shot(15.5,TEXT("Settled.png"));
        Shot(18.f,TEXT("Purple.png"));
        if(FilmClock>18.6f)FPlatformMisc::RequestExit(false);
    }
    if(Walking||WasWalking)return;
    FVector RayOrigin=FVector::ZeroVector,RayDir=FVector::ZeroVector;
    const bool RayValid=(Press(EKeys::LeftMouseButton)||Press(EKeys::RightMouseButton))&&PC->DeprojectMousePositionToWorld(RayOrigin,RayDir);
    const bool Hit=RayValid&&Press(EKeys::LeftMouseButton);
    if(House::Seat()==1 && (Press(EKeys::K)||Press(EKeys::O)||Press(EKeys::Escape))){
        if(House::SpinLeft()>0)return;
        House::ClearPick(S.PlayerBalance);ResultTime=0;
    }
    if(SportsBar::Inside()&&SportsBar::Remote()){
        if(Press(EKeys::Escape)||Press(EKeys::R)){ SportsBar::RemoteToggle(); return; }
        if(Press(EKeys::B)){ SportsBar::Leave(); return; }
        // PC key -> Android TV remote key code.
        const TPair<FKey,int> Pad[]={{EKeys::Up,19},{EKeys::Down,20},{EKeys::Left,21},{EKeys::Right,22},{EKeys::Enter,23},
            {EKeys::BackSpace,4},{EKeys::H,3},{EKeys::Tab,82},{EKeys::SpaceBar,85},{EKeys::Comma,89},{EKeys::Period,90},
            {EKeys::PageUp,166},{EKeys::PageDown,167},{EKeys::Equals,24},{EKeys::Hyphen,25},
            {EKeys::Zero,7},{EKeys::One,8},{EKeys::Two,9},{EKeys::Three,10},{EKeys::Four,11},{EKeys::Five,12},{EKeys::Six,13},{EKeys::Seven,14},{EKeys::Eight,15},{EKeys::Nine,16}};
        for(const auto& P:Pad) if(Press(P.Key)) AppScreen::Key(P.Value);
        return;
    }
    if(SportsBar::Inside()){
        if(Golf::Active()){
            Golf::AimHold(float(PC->IsInputKeyDown(EKeys::Right))-float(PC->IsInputKeyDown(EKeys::Left)),Step);
            if(Press(EKeys::Up)) Golf::Club(-1);
            if(Press(EKeys::Down)) Golf::Club(1);
            if(Press(EKeys::Q)) Golf::Brand(-1);
            if(Press(EKeys::E)) Golf::Brand(1);
            if(Press(EKeys::One)) Golf::Ball(0);
            if(Press(EKeys::Two)) Golf::Ball(1);
            if(Press(EKeys::Three)) Golf::Ball(2);
            if(Press(EKeys::Four)) Golf::Ball(3);
            if(Press(EKeys::C)) Golf::ToggleView();
            if(Press(EKeys::SpaceBar)||Press(EKeys::LeftMouseButton)) Golf::Swing();
            if(Press(EKeys::Escape)||Press(EKeys::G)) Golf::Leave();
            return;
        }
        if(Press(EKeys::G)&&!SportsBar::Darts()){ Golf::Enter(); return; }
        if(Press(EKeys::R)&&!SportsBar::Darts()){ SportsBar::RemoteToggle(); return; }
        if(!SportsBar::Darts()&&Press(EKeys::LeftMouseButton)){
            FVector From,Dir; if(PC->DeprojectMousePositionToWorld(From,Dir)&&SportsBar::HitScreen(From,Dir)){ SportsBar::RemoteToggle(); return; }
        }
        if(Press(EKeys::B)||(Press(EKeys::Escape)&&!SportsBar::Darts())) SportsBar::Leave();
        else if(Press(EKeys::Escape)) SportsBar::DartsToggle();
        else if(Press(EKeys::D)) SportsBar::DartsToggle();
        else if(Press(EKeys::F)) SportsBar::TankView();
        else if(Press(EKeys::Q)&&!SportsBar::Darts()) Pool::Enter();
        else if(SportsBar::Darts() && (Press(EKeys::One)||Press(EKeys::Two))) SportsBar::StartDarts(Press(EKeys::Two));
        else if((Press(EKeys::SpaceBar)||Press(EKeys::LeftMouseButton))&&SportsBar::Darts()) SportsBar::Throw();
        else{
            if(!SportsBar::Darts()){
            if(Press(EKeys::Left)) SportsBar::Look(-8,0);
            if(Press(EKeys::Right)) SportsBar::Look(8,0);
            if(Press(EKeys::Up)) SportsBar::Look(0,4);
            if(Press(EKeys::Down)) SportsBar::Look(0,-4);
            }
        }
        if(Press(EKeys::T)&&!SportsBar::Darts()) SportsBar::Channel();
        if(Press(EKeys::N)){ auto Ids=RaceFeed::EventIds(); if(Ids.Num()){ int I=Ids.Find(RaceFeed::Event()); RaceFeed::SetEvent(Ids[(I+1)%Ids.Num()]); } }
        return;
    }
    if(Elapsed<0 && !House::Seated() && AtSlots<0 && Press(EKeys::B)){ SportsBar::Toggle(); Hover=-1; return; }
    if(Elapsed<0 && Press(EKeys::K)){ House::Toggle(0); AtSlots=-1; Hover=-1; }
    if(Elapsed<0 && Press(EKeys::O)){ House::Toggle(1); AtSlots=-1; Hover=-1; }
    if(House::Seat()==0){
        const auto& Game=House::TableHand();
        const bool Idle=Game.Stage==0||Game.Stage==7;
        int Move=-1;
        if(Press(EKeys::Escape))Move=House::Leave;
        else if(Press(EKeys::Left)&&Idle)Move=House::Left;
        else if(Press(EKeys::Right)&&Idle)Move=House::Right;
        else if(Press(EKeys::SpaceBar)||Press(EKeys::Enter))Move=House::Deal;
        else if(Press(EKeys::C)&&!Idle)Move=House::Call;
        else if(Press(EKeys::F)&&!Idle)Move=House::Fold;
        else if(Press(EKeys::R)&&Game.RaiseBy>0&&!Idle)Move=House::Raise;
        if(Idle){
            const int Antes[]={1,5,10,25,100,500};
            const FKey AnteKeys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
            for(int i=0;i<6;i++)if(Press(AnteKeys[i]))PokerUnit=Antes[i];
            if(Press(EKeys::Up))for(int i=0;i<6;i++)if(Antes[i]>PokerUnit){PokerUnit=Antes[i];break;}
            if(Press(EKeys::Down))for(int i=5;i>=0;i--)if(Antes[i]<PokerUnit){PokerUnit=Antes[i];break;}
        }
        const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        if(Game.Stage==5)for(int i=0;i<5;i++)if(Press(Numbers[i]))Move=House::T0+i;
        if(Hit){
            int32 Width,Height;PC->GetViewportSize(Width,Height);float X,Y;
            const float Scale=FMath::Min(Width/1440.f,Height/810.f);
            if(PC->GetMousePosition(X,Y)&&FMath::Abs(Y-Height+43*Scale)<24*Scale){
                for(int i=-1;i<=1;i++)if(FMath::Abs(X-Width*.5f-i*244*Scale)<116*Scale){
                    if(!i)Move=House::Deal;
                    else if(Idle)Move=i<0?House::Left:House::Right;
                    else if(i<0)Move=House::Fold;
                    else if(Game.RaiseBy>0&&Game.Stage!=5)Move=House::Raise;
                }
            }else if(Game.Stage==5 && RayDir.Z<-.001){
                const FVector Local=RayOrigin+RayDir*((68-RayOrigin.Z)/RayDir.Z)-FVector(-560,-40,68);
                for(int i=0;i<5;i++)if(FMath::Abs(Local.X-(i-2)*13)<6.5&&FMath::Abs(Local.Y)<11)Move=House::T0+i;
            }
        }
        if(PokerReview){
            for(int i=0;i<21;i++)if(Crossed(3.f+i*.85f)){
                if(Game.Stage==7&&Game.Kind<2)Move=House::Right;
                else if(Game.Stage==7)Move=-1;
                else if(Game.Stage==5&&!Game.Discard[1])Move=House::T1;
                else Move=House::Deal;
            }
            for(int i=0;i<21;i++)if(Crossed(3.69f+i*.85f))FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Hand%d.png"),i),true,false);
            if(FilmClock>21.3f)FPlatformMisc::RequestExit(false);
        }
        if(Move>=0){
            const float Prior=S.PlayerBalance;
            House::Act(Move,PokerUnit,S.PlayerBalance,Call);
            const int St=House::TableHand().Stage;
            if(Move==House::Deal && St!=0 && St!=7){ Sfx(TEXT("card_shuffle"),.55f); Sfx(TEXT("card_deal"),.7f); Cue(TEXT("pk_deal"),.75f,true); }
            else if(Move==House::Fold) Sfx(TEXT("fold_toss"),.7f);
            else if(Move==House::Call||Move==House::Raise) Sfx(TEXT("chips_push"),.7f);
            else if(Move==House::Left||Move==House::Right) Sfx(TEXT("ui_click"),.5f);
            if(St==7 && Prior<S.PlayerBalance) Sfx(TEXT("chips_win"),.8f);
            else if(St>=2&&St<=4) Sfx(TEXT("card_flip"),.6f);
            if(St!=PrevStage){ if(St==2)Cue(TEXT("pk_flop"),.75f,true); else if(St==3)Cue(TEXT("pk_turn"),.75f,true); else if(St==4)Cue(TEXT("pk_river"),.75f,true); else if(St==5)Cue(TEXT("pk_draw"),.75f,true); else if(St==7)Cue(Prior<S.PlayerBalance?TEXT("pk_win"):TEXT("pk_lose"),.75f,true); PrevStage=St; }
            if(Prior!=S.PlayerBalance)Cue(Prior>S.PlayerBalance?TEXT("chip"):TEXT("pay"),.44f);
        }
        return;
    }
    if(House::Seated() && House::Seat()==1){
        if(Press(EKeys::Escape)){House::Act(House::Leave,Chip,S.PlayerBalance,Call);return;}
        if(House::SpinLeft()>0)return;
        if(Press(EKeys::BackSpace)){
            House::ClearPick(S.PlayerBalance);Call=TEXT("Bets returned to rack");ResultTime=1;return;
        }
        if(Press(EKeys::One)||Press(EKeys::Two)||Press(EKeys::Three)||Press(EKeys::Four)||Press(EKeys::Five)||Press(EKeys::Six)){
            Chip=Press(EKeys::One)?1:Press(EKeys::Two)?5:Press(EKeys::Three)?10:Press(EKeys::Four)?25:Press(EKeys::Five)?100:500;
            House::Act(House::T0,Chip,S.PlayerBalance,Call);
        }
        if(RayValid){
            if(House::Pick(RayOrigin,RayDir,Chip,S.PlayerBalance,!Hit)){Cue(TEXT("chip"),.48f);ResultTime=0;WheelHold=0;}
            else if(Hit&&S.PlayerBalance<Chip){Call=TEXT("Not enough on rack");ResultTime=1;}
            return;
        }
        if(SalonReview && Crossed(3.2f)){
            const FVector Eye=Mode->TableCamera->GetActorLocation();
            for(FVector Target:{FVector(587.5,-82,64),FVector(587.5,-82,64),FVector(549,-118,64),FVector(604,-101,64),FVector(488.5,-43.5,64),FVector(560,-60,64)})
                House::Pick(Eye,(Target-Eye).GetSafeNormal(),Chip,S.PlayerBalance);
            UE_LOG(LogTemp,Display,TEXT("Multi %s rack %.2f"),*House::Glass(),S.PlayerBalance);
        }
        if(Press(EKeys::SpaceBar)||Press(EKeys::Enter)||(SalonReview && Crossed(4.35f))){
            House::Act(House::Deal,Chip,S.PlayerBalance,Call);ResultTime=3.f;WheelHold=0;if(House::SpinLeft()>0){Sfx(TEXT("roulette_spin"),.8f);Cue(TEXT("rl_nomore"),.8f,true);}return;
        }
    }
    if(House::Seated()){
        if(Press(EKeys::Escape)) House::Act(House::Leave,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Left)) House::Act(House::Left,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Right)) House::Act(House::Right,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Up)) House::Act(House::Up,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Down)) House::Act(House::Down,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::SpaceBar)||Press(EKeys::Enter)){ House::Act(House::Deal,Chip,S.PlayerBalance,Call); if(House::SpinLeft()>0){Sfx(TEXT("roulette_spin"),.8f);Cue(TEXT("rl_nomore"),.8f,true);} }
        else if(Press(EKeys::F)) House::Act(House::Fold,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::C) && House::Seat()==0) House::Act(House::Call,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::R)) House::Act(House::Raise,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::One)) House::Act(House::T0,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Two)) House::Act(House::T1,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Three)) House::Act(House::T2,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Four)) House::Act(House::T3,Chip,S.PlayerBalance,Call);
        else if(Press(EKeys::Five)) House::Act(House::T4,Chip,S.PlayerBalance,Call);
        return;
    }
    if(Elapsed<0 && AtSlots<0 && Hit && Hover<0){
        const int Cabinet=Floor::CabinetAt(RayOrigin,RayDir);
        if(Cabinet>=0){AtSlots=Cabinet;CleanView=false;ResultTime=0;return;}
    }
    if(Elapsed<0 && Press(EKeys::S)){ AtSlots=AtSlots<0?2:-1; Hover=-1;CleanView=false;ResultTime=0;return; }
    if(AtSlots>=0){
        if(SlotBusy){if(Press(EKeys::Escape))AtSlots=-1;return;}
        if(Press(EKeys::Left)) AtSlots=(AtSlots+Floor::Count()-1)%Floor::Count();
        if(Press(EKeys::Right)) AtSlots=(AtSlots+1)%Floor::Count();
        if(Press(EKeys::Escape)) AtSlots=-1;
        const int TopLine=50000/(AtSlots%2==0?Slots::Lights::Lines:1);   // cents per line for a $500 spin
        SlotLine=FMath::Min(SlotLine,TopLine);
        if(Press(EKeys::Up)) SlotLine=SlotLine>=500?TopLine:SlotLine+100;
        if(Press(EKeys::Down)) SlotLine=SlotLine>500?500:FMath::Max(100,SlotLine-100);
        if(Press(EKeys::Six)) SlotLine=TopLine;
        if(AtSlots>=0 && (Press(EKeys::SpaceBar)||Press(EKeys::Enter)||(Hit&&Floor::HitSpin(AtSlots,RayOrigin,RayDir))||(FloorTest&&(Crossed(13.1f)||Crossed(16.f)||Crossed(21.f)))||(SalonReview && Crossed(13.4f)&&Floor::HitSpin(AtSlots,Mode->TableCamera->GetActorLocation(),(FVector(-305,407,8)-Mode->TableCamera->GetActorLocation()).GetSafeNormal())))){
            FString Note;
            if(Floor::Spin(AtSlots,S.PlayerBalance,SlotLine,Note)){SlotBusy=true;Call=Note;Sfx(TEXT("slot_button"),.6f);Sfx(TEXT("reel_spin"),.7f);}
            else if(!Note.IsEmpty()) Call=Note;
            ResultTime=2.f;
        }
        return;
    }
    if(Press(EKeys::C)){ DealerIndex=(DealerIndex+1)%3; Greeted=true; Cue(S.CurrentPoint?FString::Printf(TEXT("point%d"),S.CurrentPoint):FString(TEXT("open")),.74f,true); }
    if(Press(EKeys::T)) Paused=!Paused;
    RoomTimer-=Dt;
    if(!Muted && RoomTimer<=0){
        Cue(FString::Printf(TEXT("room%d"),FMath::RandRange(0,2)),.95f);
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
        Mode->BetGuests(); Chatter=1.32f; NextThrow=9.f;
        Pit::Stack(S,PreferredSpots);
        LastNet=S.PlayerBalance+S.GetTotalWagered()-Before;
        History.Insert(A+B,0); if(History.Num()>10) History.Pop();
        House::NoteRoll(A,B);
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
        if(LastNet>0){ Cue(TEXT("pay"),.46f); Sfx(TEXT("crowd_cheer"),.55f); Sfx(TEXT("chips_win"),.5f); }
        if(Result.Outcome==O::SevenOut||Result.Outcome==O::CrapsOut) Sfx(TEXT("crowd_groan"),.5f);
        Cue(Voice,.74f,true);
        return;
    }
    if(Press(EKeys::One)) Chip=1;
    if(Press(EKeys::Two)) Chip=5;
    if(Press(EKeys::Three)) Chip=10;
    if(Press(EKeys::Four)) Chip=25;
    if(Press(EKeys::Five)) Chip=100;
    if(Press(EKeys::Six)) Chip=500;
    if(Press(EKeys::R) && S.PlayerBalance<1 && S.ActiveBets.IsEmpty()){
        S.SetBalance(1000); LastNet=0; Call=TEXT("Fresh rack   /   Table stays live");
    }
    if(Press(EKeys::BackSpace)){
        const float Before=S.PlayerBalance;
        S.RemoveAllRemovableBets();Pit::Stack(S,PreferredSpots);
        const float Returned=S.PlayerBalance-Before;
        if(Returned>0)Cue(TEXT("chip"),.6f);
        Call=FString::Printf(TEXT("$%.2f returned   /   $%.2f locked"),Returned,S.GetTotalWagered());ResultTime=2.5f;return;
    }
    if(Mode->Shooter && !Paused && GetWorld()->GetGameViewport() && FApp::HasFocus()) NextThrow-=Dt;
    const bool Ready=Press(EKeys::SpaceBar);
    if(!Mode->Shooter && Ready && !S.CurrentPoint){
        bool Line=false; for(const auto& Bx:S.ActiveBets) if(Bx.Zone==ECrapsBetZone::PassLine || Bx.Zone==ECrapsBetZone::DontPass) Line=true;
        if(!Line){Call=TEXT("Shooter: bet Pass or Don't Pass first");ResultTime=2.5f;return;}
    }
    if((!Mode->Shooter && Ready) || (Mode->Shooter && !Paused && (NextThrow<=0 || Ready))) { A=FMath::RandRange(1,6); B=FMath::RandRange(1,6); Mode->Cast.Update(0,true); Pit::PlanThrow(S.TableActor,Paths); Elapsed=0; Cue(FString::Printf(TEXT("roll%d"),FMath::RandRange(0,2)),.69f); return; }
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
    const float BeforeTake=S.PlayerBalance;
    const bool OnChips=PreferredSpots.Contains(Zone);
    if(Take?S.RemoveBet(Zone):S.PlaceBet(Zone,Chip)){
        if(!Take) PreferredSpots.Add(Zone,Slot);
        Pit::Stack(S,PreferredSpots); Cue(OnChips?TEXT("chiptop"):TEXT("chip"),OnChips&&!Take?.62f:.68f);
        Call=FString(Take?TEXT("Removed   /   "):TEXT("Bet   /   "))+Spot.Name;
        if(Take){Call=FString::Printf(TEXT("$%.2f returned to rack"),S.PlayerBalance-BeforeTake);ResultTime=2;}
    }else if(Take){Call=TEXT("No removable chip here");ResultTime=2;}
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
    if(Blackjack::Seated()){ Blackjack::Draw(this,Canvas,S.PlayerBalance); return; }
    if(Pool::Active()){ Pool::Draw(this,Canvas); return; }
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
        auto Badge=[&](float X,float Y,float Width,const FString& Text,FLinearColor Color){
            DrawRect(FLinearColor(.004,.008,.012,.80),X-Width*K*.5,Y-17*K,Width*K,34*K);
            Label(Text,X,Y,1.14f,Color);
        };
        static bool KeysOn=true;
        if(PC->WasInputKeyJustPressed(EKeys::F1)) KeysOn=!KeysOn;
        if(!CleanView){
            if(!KeysOn) Label(TEXT("F1  controls"),W-70*K,H-12*K,.8f,FLinearColor(.96,.89,.73,.55f));
            else {
                FString Nav;
                if(Walking){
                    const TCHAR* Action=SportsBar::Inside()?(Pool::Near(WalkEye)?TEXT("E or Q  play pool"):WalkEye.X<-410 && WalkEye.Y<-1580?TEXT("E  darts"):TEXT("E  bar   Q  pool   G  golf   R  remote   T  channel   N  race")):
                        WalkEye.Y<-421?TEXT("Follow passage"):WalkEye.Y>270?TEXT("E  slots"):WalkEye.X<-295?TEXT("E  poker"):WalkEye.X>295?TEXT("E  roulette"):TEXT("E  craps");
                    Nav=FString::Printf(TEXT("WASD  walk   /   Mouse or arrows  look   /   Shift  faster   /   %s   /   Tab or Esc  stop   /   B  bar"),Action);
                }else if(SportsBar::Inside()) Nav=SportsBar::Hint();
                else if(AtSlots>=0) Nav=TEXT("Esc  back to floor   /   S  leave slots   /   G  casino   /   M  sound   /   F1  hide");
                else if(House::Seat()==0) Nav=TEXT("Esc  back to floor   /   K  leave poker   /   G  casino   /   M  sound   /   F1  hide");
                else if(House::Seat()==1) Nav=TEXT("Esc  back to floor   /   O  leave roulette   /   G  casino   /   M  sound   /   F1  hide");
                else Nav=TEXT("W  walk   /   Arrows  look   /   Scroll  zoom   /   Z  bets   /   V  camera   /   J  blackjack   /   K  poker   /   O  roulette   /   S  slots   /   B  sports bar   /   G  casino   /   C  dealer   /   M  sound   /   F1  hide");
                const float NW=FMath::Min(W/K-20.f,1400.f);
                DrawRect(FLinearColor(.004,.008,.012,.62),W*.5-NW*K*.5,H-30*K,NW*K,26*K);
                Label(Nav,W*.5,H-17*K,1.0f,FLinearColor(.96,.89,.73,.9f));
            }
        }
        if(Golf::Active()){ Golf::Draw(this,Canvas); return; }
        if(SportsBar::Inside() && SportsBar::Darts()){
            const auto& Match=SportsBar::Scores();
            for(int i=0;i<2;i++){
                const auto& Row=Match.Row[i]; const bool Active=Match.Active==i;
                const float X=i?W-161*K:161*K; const auto Accent=Active?Mint:Cream;
                DrawRect(Night,X-141*K,32*K,282*K,240*K);
                DrawRect(Active?Mint:Gold,X-141*K,32*K,282*K,4*K);
                const TCHAR* Name=Match.Local?(i?TEXT("PLAYER 2"):TEXT("PLAYER 1")):(i?TEXT("RICO   /   AI"):TEXT("YOU"));
                Label(Name,X,61*K,1.55f,Accent);
                Label(FString::FromInt(Row.Left),X,114*K,4.f,Cream);
                for(int j=0;j<3;j++){
                    float CX=X+(j-1)*82*K;
                    DrawRect(FLinearColor(.04,.06,.075,.98),CX-38*K,163*K,76*K,46*K);
                    Label(Row.Points[j]<0?FString(TEXT("-")):FString::FromInt(Row.Points[j]),CX,186*K,1.65f,Accent);
                }
                Label(Row.Bust?FString(TEXT("BUST")):FString::Printf(TEXT("VISIT    %d"),Row.Total),X,239*K,1.4f,Gold);
            }
            Badge(W*.5f,38*K,360,FString::Printf(TEXT("301    /    ROUND %d    /    %s"),Match.Round,Match.Active?(Match.Local?TEXT("PLAYER 2"):TEXT("RICO")):(Match.Local?TEXT("PLAYER 1"):TEXT("YOU"))),Mint);
            Badge(W*.5f,H-65*K,460,Match.Status,Cream); return;
        }
        if(Walking)return;
        if(House::Seated()||AtSlots>=0){
            const bool Slot=AtSlots>=0;
            if(!Slot && House::Seat()==0){
                const auto& Game=House::TableHand();
                const TCHAR* Variants[]={TEXT("HOLD'EM"),TEXT("OMAHA"),TEXT("FIVE-CARD DRAW")};
                const TCHAR* Stages[]={TEXT("READY"),TEXT("OPENING"),TEXT("FLOP"),TEXT("TURN"),TEXT("RIVER"),TEXT("DRAW"),TEXT("FINAL BET"),TEXT("RESULT")};
                const bool Idle=Game.Stage==0||Game.Stage==7,Drawing=Game.Stage==5;
                Badge(170*K,34*K,308,FString::Printf(TEXT("%s   /   %s"),Variants[Game.Kind],Stages[Game.Stage]),Gold);
                Badge(W-190*K,34*K,350,FString::Printf(TEXT("Pot $%d    /    Rack $%.2f"),Game.Pot,S.PlayerBalance),Mint);
                FString Info=House::Glass();
                if(Game.Stage==0)Info=TEXT("Up / down: stakes     •     Esc: pit");
                if(Drawing)Info=TEXT("Click cards or press 1-5 to discard, then draw");
                Badge(W*.5,34*K,660,Info,Cream);
                if(!House::Subtitle().IsEmpty()) Badge(W*.5,82*K,720,House::Subtitle(),Gold);
                FString Main=Idle?FString::Printf(TEXT("DEAL   $%d"),PokerUnit):Drawing?FString(TEXT("DRAW")):Game.Due?FString::Printf(TEXT("CALL   $%d"),Game.Due):FString(TEXT("CHECK"));
                const FString Captions[]={Idle?FString(TEXT("<  PREVIOUS GAME")):FString(TEXT("F   FOLD")),TEXT("SPACE   ")+Main,Idle?FString(TEXT("NEXT GAME  >")):Drawing||!Game.RaiseBy?FString():FString::Printf(TEXT("R   RAISE   $%d"),Game.Due+Game.RaiseBy)};
                for(int i=0;i<3;i++)if(!Captions[i].IsEmpty()){
                    const float X=W*.5f+(i-1)*244*K,Y=H-78*K;
                    const bool Hot=FMath::Abs(X-MX)<116*K&&FMath::Abs(Y-MY)<24*K;
                    DrawRect(Hot?Cream:Gold,X-116*K,Y-24*K,232*K,48*K);
                    DrawRect(Hot?FLinearColor(.06,.23,.17):i==1?FLinearColor(.01,.13,.09):Night,X-114*K,Y-22*K,228*K,44*K);
                    Label(Captions[i],X,Y,1.32f,Cream);
                }
                return;
            }
            const int Lines=Slot && AtSlots%2==0?Slots::Lights::Lines:1;
            const FString Title=Slot?FString::Printf(TEXT("%s   /   $%.2f spin"),Floor::Title(AtSlots),SlotLine*Lines/100.f):FString::Printf(TEXT("ROULETTE   /   $%.0f chip"),Chip);
            Badge(173*K,34*K,315,Slot?FString::Printf(TEXT("#%02d  %s"),AtSlots+1,*Title):Title,Gold);
            Badge(W-125*K,34*K,220,FString::Printf(TEXT("Rack  $%.2f"),S.PlayerBalance),Cream);
            const FString Detail=Slot?FString::Printf(TEXT("%d lines   /   $%.2f per line"),Lines,SlotLine/100.f):House::Glass();
            Badge(W*.5,34*K,370,ResultTime>0?Call:Detail,Mint);
            const FString Guide=Slot?TEXT("Click SPIN or Space     /     Left, right: machine     /     Up, down: stake     /     6: max $500     /     Esc: pit"):TEXT("Click: add   /   Right-click: take   /   1-6: chip   /   Backspace: clear   /   Space: spin");
            Badge(W*.5,H-52*K,790,Guide,Cream);return;
        }
        if(Elapsed<0 && Landing<=0){
            FVector O,D;
            if(MX>=0 && MY>=0 && PC->DeprojectScreenPositionToWorld(MX,MY,O,D)){
                for(int i=0;i<Pit::Layout().Num();++i) if(Felt::Hits(O,D,Pit::Layout()[i])) Hover=i;
            }
        }
        if(Elapsed<0 && !SportsBar::Inside()){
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
                if(ResultTime>0)Hint=Call;
                if(S.GetTotalWagered()>0)Badge(W*.5,34*K,455,TEXT("Right-click: take one   /   Backspace: take all eligible"),Cream);
                Badge(W*.5,H-58*K,500,Hint,Mint);
                Badge(150*K,H-58*K,264,FString::Printf(TEXT("$%.0f chip   /   1-6  chips   /   V  view"),Chip),Cream);
                Badge(W-142*K,H-58*K,250,S.CurrentPoint?FString::Printf(TEXT("Point %d   /   SPACE  roll"),S.CurrentPoint):FString(TEXT("P  pass   /   SPACE  roll")),Gold);
            }
        }
        return;
    }
}
