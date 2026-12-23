#include "CrapsTableManager.h"
#include "CrapsTableActor.h"
#include "BetZoneComponent.h"
#include "DiceActor.h"
#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"

ACrapsTableManager::ACrapsTableManager()
{
    PrimaryActorTick.bCanEverTick = true;
}

void ACrapsTableManager::BeginPlay()
{
    Super::BeginPlay();
    InitSession();
}

void ACrapsTableManager::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
}

// ---------------------------------------------------------------------------
// Session control
// ---------------------------------------------------------------------------

void ACrapsTableManager::InitSession()
{
    PlayerBalance = StartingBalance;
    CurrentPoint  = 0;
    RollCount     = 0;
    LastDieA      = 0;
    LastDieB      = 0;
    ActiveBets.Empty();

    if (TableActor)
    {
        TableActor->ClearAllBets();
        TableActor->SetCurrentPoint(0);
    }

    OnPointChanged.Broadcast(0);
}

void ACrapsTableManager::SetBalance(float NewBalance)
{
    PlayerBalance = FMath::Max(0.f, NewBalance);
}

// ---------------------------------------------------------------------------
// Betting
// ---------------------------------------------------------------------------

bool ACrapsTableManager::PlaceBet(ECrapsBetZone Zone, float Amount, int32 TargetNumber)
{
    using Z = ECrapsBetZone;
    if (Zone == Z::None || Zone > Z::BuffaloYo || (Zone >= Z::ComeOn4 && Zone <= Z::DontComeOn10)) return false;
    if ((Zone == Z::Come || Zone == Z::DontCome) && !CurrentPoint) return false;
    if (Zone >= Z::Small && Zone <= Z::Fire) {
        if (RollCount && (LastDieA + LastDieB != 7 || (Zone == Z::Fire && LastResolution.Outcome != ECrapsOutcome::SevenOut))) return false;
        TargetNumber = 0;
    }
    if (Zone == Z::PassLineOdds || Zone == Z::DontPassOdds || (Zone >= Z::ComeOdds4 && Zone <= Z::DontComeOdds10)) {
        const bool Line = Zone == Z::PassLineOdds || Zone == Z::DontPassOdds;
        const bool Dark = Zone == Z::DontPassOdds || Zone >= Z::DontComeOdds4;
        if (Line && !CurrentPoint) return false;
        const int Index = (int(Zone)-int(Z::ComeOdds4)+12)%6;
        const int Numbers[] = {4,5,6,8,9,10};
        const int Number = Line ? CurrentPoint : Numbers[Index];
        const Z Parent = Line ? (Dark ? Z::DontPass : Z::PassLine) : Z(int(Dark ? Z::DontComeOn4 : Z::ComeOn4)+Index);
        float Flat=0, Risk=Amount;
        for (const auto& Existing:ActiveBets) {
            if (Existing.Zone==Parent) Flat+=Existing.Amount;
            if (Existing.Zone==Zone) Risk+=Existing.Amount;
        }
        const int Cap = Dark ? 6 : (Number==4 || Number==10 ? 3 : Number==5 || Number==9 ? 4 : 5);
        if (Risk>Flat*Cap) return false;
    }
    if (CurrentPoint && (Zone == ECrapsBetZone::PassLine || Zone == ECrapsBetZone::DontPass)) return false;
    float ZoneTotal = Amount;
    for (const auto& Existing : ActiveBets) if (Existing.Zone == Zone) ZoneTotal += Existing.Amount;
    if (!FMath::IsFinite(Amount) || Amount < MinBet || ZoneTotal > MaxBet)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("ACrapsTableManager: Bet amount %.2f is outside [%.2f, %.2f]"),
            Amount, MinBet, MaxBet);
        return false;
    }

    if (PlayerBalance < Amount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("ACrapsTableManager: Insufficient balance %.2f for bet %.2f"),
            PlayerBalance, Amount);
        return false;
    }

    PlayerBalance -= Amount;

    FCrapsBet NewBet;
    NewBet.Zone         = Zone;
    NewBet.Amount       = Amount;
    NewBet.TargetNumber = TargetNumber;
    NewBet.bActive      = true;
    ActiveBets.Add(NewBet);

    if (TableActor)
    {
        TableActor->PlaceBet(Zone, Amount);
    }

    OnBetPlaced.Broadcast(Zone, Amount);
    return true;
}

bool ACrapsTableManager::RemoveBet(ECrapsBetZone Zone)
{
    if (!IsBetRemovable(Zone))
    {
        return false;
    }

    for (int32 i = ActiveBets.Num() - 1; i >= 0; --i)
    {
        if (ActiveBets[i].Zone == Zone)
        {
            const float Amount = ActiveBets[i].Amount;
            PlayerBalance += Amount;
            ActiveBets.RemoveAt(i);

            if (TableActor)
            {
                TableActor->RemoveBet(Zone);
                for (const auto& Remaining : ActiveBets)
                    if (Remaining.Zone == Zone) TableActor->PlaceBet(Zone, Remaining.Amount);
            }

            OnBetRemoved.Broadcast(Zone, Amount);
            return true;
        }
    }
    return false;
}

void ACrapsTableManager::RemoveAllRemovableBets()
{
    for (int32 i = ActiveBets.Num() - 1; i >= 0; --i)
    {
        const ECrapsBetZone Zone = ActiveBets[i].Zone;
        if (IsBetRemovable(Zone))
        {
            const float Amount = ActiveBets[i].Amount;
            PlayerBalance += Amount;
            ActiveBets.RemoveAt(i);
            if (TableActor) { TableActor->RemoveBet(Zone); }
            OnBetRemoved.Broadcast(Zone, Amount);
        }
    }
}

float ACrapsTableManager::GetTotalWagered() const
{
    float Total = 0.f;
    for (const FCrapsBet& Bet : ActiveBets)
    {
        Total += Bet.Amount;
    }
    return Total;
}

// ---------------------------------------------------------------------------
// Roll submission
// ---------------------------------------------------------------------------

FCrapsRollResolution ACrapsTableManager::SubmitRoll(int32 DieA, int32 DieB)
{
    DieA = FMath::Clamp(DieA, 1, 6);
    DieB = FMath::Clamp(DieB, 1, 6);

    LastDieA = DieA;
    LastDieB = DieB;
    ++RollCount;

    // Animate dice actors if available
    if (TableActor)
    {
        if (TableActor->DiceA) { TableActor->DiceA->SnapToFaces(DieA, 0); }
        if (TableActor->DiceB) { TableActor->DiceB->SnapToFaces(DieB, 0); }
    }

    LastResolution = ResolveRollInternal(DieA, DieB);

    // Pay out winners
    PlayerBalance += LastResolution.TotalPayout;

    // Returns include the stake. Collect both winning and losing wagers once.
    const auto Settled = [&](const FCrapsBet& B) {
        const auto Same = [&](const FCrapsBet& Other) { return Other.Zone == B.Zone; };
        return LastResolution.WinningBets.ContainsByPredicate(Same) ||
               LastResolution.LosingBets.ContainsByPredicate(Same);
    };
    ActiveBets.RemoveAll(Settled);
    if (TableActor)
    {
        for (const auto& B : LastResolution.WinningBets) TableActor->RemoveBet(B.Zone);
        for (const auto& B : LastResolution.LosingBets) TableActor->RemoveBet(B.Zone);
    }

    // Move only after settling the previous contracts on this number.
    using Z = ECrapsBetZone;
    const int Total = DieA + DieB;
    const int Numbers[] = {4,5,6,8,9,10};
    for (auto& Bet : ActiveBets) {
        if (Bet.Zone==Z::Come || Bet.Zone==Z::DontCome) {
            for(int i=0;i<6;i++) if(Total==Numbers[i]) {
                Bet.Zone=Z(int(Bet.Zone==Z::Come ? Z::ComeOn4 : Z::DontComeOn4)+i);
                Bet.TargetNumber=Total;
            }
        } else if (Bet.Zone>=Z::Small && Bet.Zone<=Z::AllNumbers) Bet.TargetNumber |= (1<<Total);
        else if (Bet.Zone==Z::Fire) {
            Bet.TargetNumber |= 1; // locked after the first throw
            if(CurrentPoint==Total) Bet.TargetNumber |= (1<<Total);
        }
    }
    // Update manager point state
    CurrentPoint = LastResolution.PointAfterRoll;

    // Drive table visuals
    if (TableActor)
    {
        TableActor->OnRollResult(LastResolution);
    }

    OnRollResolved.Broadcast(LastResolution);
    OnPointChanged.Broadcast(CurrentPoint);

    return LastResolution;
}

FCrapsRollResolution ACrapsTableManager::RollLocal()
{
    const int32 A = FMath::RandRange(1, 6);
    const int32 B = FMath::RandRange(1, 6);
    return SubmitRoll(A, B);
}

// ---------------------------------------------------------------------------
// Visual helpers
// ---------------------------------------------------------------------------

void ACrapsTableManager::SetTableTheme(ECrapsTableTheme Theme)
{
    if (TableActor)
    {
        TableActor->ApplyTheme(Theme);
    }
}

void ACrapsTableManager::SetCameraPreset(ECrapsCameraPreset Preset)
{
    // Camera actor is not directly referenced here — broadcast via the table actor's event
    // or let Blueprints handle camera transitions.
    UE_LOG(LogTemp, Log, TEXT("ACrapsTableManager: SetCameraPreset %d requested"),
        static_cast<int32>(Preset));
}

// ---------------------------------------------------------------------------
// Internal resolution
// ---------------------------------------------------------------------------

FCrapsRollResolution ACrapsTableManager::ResolveRollInternal(int32 DieA, int32 DieB)
{
    FCrapsRollResolution R;
    R.DieA  = DieA;
    R.DieB  = DieB;
    R.Total = DieA + DieB;

    // ---------- Come-out phase (CurrentPoint == 0) ----------
    if (CurrentPoint == 0)
    {
        if (R.Total == 7 || R.Total == 11)
        {
            R.Outcome        = ECrapsOutcome::NaturalWin;
            R.PointAfterRoll = 0;
        }
        else if (R.Total == 2 || R.Total == 3 || R.Total == 12)
        {
            R.Outcome        = ECrapsOutcome::CrapsOut;
            R.PointAfterRoll = 0;
        }
        else
        {
            R.Outcome        = ECrapsOutcome::PointSet;
            R.PointAfterRoll = R.Total;
        }
    }
    // ---------- Point phase ----------
    else
    {
        if (R.Total == CurrentPoint)
        {
            R.Outcome        = ECrapsOutcome::PointHit;
            R.PointAfterRoll = 0;
        }
        else if (R.Total == 7)
        {
            R.Outcome        = ECrapsOutcome::SevenOut;
            R.PointAfterRoll = 0;
        }
        else
        {
            R.Outcome        = ECrapsOutcome::None;
            R.PointAfterRoll = CurrentPoint;
        }
    }

    // ---------- Resolve active bets ----------
    float TotalPayout = 0.f;

    for (FCrapsBet& Bet : ActiveBets)
    {
        const float Payout = CalculatePayout(Bet, R.Total, CurrentPoint);
        if (Payout > 0.f)
        {
            FCrapsBet WinCopy = Bet;
            R.WinningBets.Add(WinCopy);
            TotalPayout += Payout;
        }
        else if (Payout < 0.f)
        {
            R.LosingBets.Add(Bet);
        }
    }

    R.TotalPayout = TotalPayout;
    return R;
}

float ACrapsTableManager::CalculatePayout(const FCrapsBet& Bet, int32 Total, int32 Point) const
{
    // Returns net return (including stake) on a win, 0 on no resolution, -Bet.Amount on a loss.

    using Z = ECrapsBetZone;
    const Z Zone=Bet.Zone;
    const float Stake=Bet.Amount;
    const int N[]={4,5,6,8,9,10};
    if (Zone==Z::Come || Zone==Z::DontCome) {
        if (Total==12 && Zone==Z::DontCome) return Stake; // return the push, no travel
        if (Total==7 || Total==11) return Zone==Z::Come ? 2*Stake : -Stake;
        if (Total==2 || Total==3 || Total==12) return Zone==Z::Come ? -Stake : 2*Stake;
        return 0;
    }
    if ((Zone>=Z::Buy4 && Zone<=Z::DontComeOdds10) || Zone==Z::PassLineOdds || Zone==Z::DontPassOdds) {
        const bool Line=Zone==Z::PassLineOdds || Zone==Z::DontPassOdds;
        const int Offset=int(Zone)-int(Z::Buy4);
        const int Number=Line ? Point : N[Offset%6];
        const int Group=Line ? (Zone==Z::PassLineOdds ? 4 : 5) : Offset/6;
        const bool Dark=Group%2==1;
        if (Total!=Number && Total!=7) return 0;
        if (!Point && Group==4) return Stake; // come odds off, return when flat resolves
        if ((Total==7)!=Dark) return -Stake;
        if (Group==2 || Group==3) return Stake*2;
        const float TrueOdds=Number==4||Number==10 ? 2.f : Number==5||Number==9 ? 1.5f : 1.2f;
        const float Win=Dark ? Stake/TrueOdds : Stake*TrueOdds;
        const float Vig=Group==0 ? Stake*.05f : Group==1 ? Win*.05f : 0.f;
        return Stake+Win-Vig;
    }
    if (Zone>=Z::Hop11 && Zone<=Z::Hop66) {
        int Index=int(Zone)-int(Z::Hop11);
        for(int A=1;A<=6;A++) for(int B=A;B<=6;B++) if(Index--==0)
            return ((LastDieA==A && LastDieB==B)||(LastDieA==B && LastDieB==A)) ? Stake*(A==B?31:16) : -Stake;
    }
    if (Zone>=Z::Small && Zone<=Z::AllNumbers) {
        if(Total==7) return -Stake;
        const int Mask=Bet.TargetNumber|(1<<Total);
        const int Required=Zone==Z::Small ? 0x7c : Zone==Z::Tall ? 0x1f00 : 0x1f7c;
        return (Mask&Required)==Required ? Stake*(Zone==Z::AllNumbers ? 151 : 31) : 0;
    }
    if (Zone==Z::Fire) {
        if (Total!=7 || !Point) return 0;
        int Count=0;
        for(int Number:N) if(Bet.TargetNumber&(1<<Number)) ++Count;
        return Count<4 ? -Stake : Stake*(Count==4 ? 25 : Count==5 ? 250 : 1000);
    }
    const bool Extreme=Total==2 || Total==12;
    const bool Horn=Extreme || Total==3 || Total==11;
    if (Zone>=Z::Aces && Zone<=Z::Boxcars) {
        const int Target[]={2,3,11,12};
        return Total==Target[int(Zone)-int(Z::Aces)] ? Stake*(Extreme?31:16) : -Stake;
    }
    if (Zone>=Z::Horn2 && Zone<=Z::Horn12) {
        const int Target[]={2,3,11,12};
        const int Units=Total==Target[int(Zone)-int(Z::Horn2)] ? 2 : 1;
        return Horn ? Stake*Units*(Extreme?31:16)/5.f : -Stake;
    }
    if(Zone==Z::World) return Total==7 ? Stake : Horn ? Stake*(Extreme?31:16)/5.f : -Stake;
    if(Zone==Z::CE) return Total==11 ? Stake*8 : Extreme||Total==3 ? Stake*4 : -Stake;
    if(Zone==Z::ThreeWaySeven) return Total==7 ? Stake*16/3 : -Stake;
    if(Zone==Z::Buffalo || Zone==Z::BuffaloYo) {
        if(LastDieA==LastDieB && Total>=4 && Total<=10) return Stake*31/5;
        if(Zone==Z::BuffaloYo && Total==11) return Stake*16/5;
        if(Zone==Z::Buffalo && Total==7) return Stake;
        return -Stake;
    }
    switch (Bet.Zone)
    {
    // ---- Pass Line ----
    case ECrapsBetZone::PassLine:
        if (Point == 0) // come-out
        {
            if (Total == 7 || Total == 11) return Bet.Amount * 2.f;
            if (Total == 2 || Total == 3 || Total == 12) return -Bet.Amount;
        }
        else
        {
            if (Total == Point) return Bet.Amount * 2.f;
            if (Total == 7)     return -Bet.Amount;
        }
        return 0.f;

    // ---- Don't Pass ----
    case ECrapsBetZone::DontPass:
        if (Point == 0)
        {
            if (Total == 2 || Total == 3) return Bet.Amount * 2.f;
            if (Total == 12)              return 0.f; // push
            if (Total == 7 || Total == 11) return -Bet.Amount;
        }
        else
        {
            if (Total == 7)     return Bet.Amount * 2.f;
            if (Total == Point) return -Bet.Amount;
        }
        return 0.f;

    // ---- Field ----
    case ECrapsBetZone::Field:
        {
            if (Total == 3 || Total == 4 || Total == 9 || Total == 10 || Total == 11)
                return Bet.Amount * 2.f;                  // 1:1
            if (Total == 2)  return Bet.Amount * 3.f;     // 2:1 (some tables pay 3:1)
            if (Total == 12) return Bet.Amount * 4.f;     // 3:1 plus stake
            return -Bet.Amount;                           // 5,6,7,8 lose
        }

    // ---- Place bets ----
    case ECrapsBetZone::Place4:
        if (Total == 4) return Bet.Amount + Bet.Amount * 9.f / 5.f;  // 9:5
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Place5:
        if (Total == 5) return Bet.Amount + Bet.Amount * 7.f / 5.f;  // 7:5
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Place6:
        if (Total == 6) return Bet.Amount + Bet.Amount * 7.f / 6.f;  // 7:6
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Place8:
        if (Total == 8) return Bet.Amount + Bet.Amount * 7.f / 6.f;  // 7:6
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Place9:
        if (Total == 9) return Bet.Amount + Bet.Amount * 7.f / 5.f;  // 7:5
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Place10:
        if (Total == 10) return Bet.Amount + Bet.Amount * 9.f / 5.f; // 9:5
        if (Total == 7)  return -Bet.Amount;
        return 0.f;

    // ---- Hardways ----
    case ECrapsBetZone::HardWay4:
        if (Total == 4 && LastDieA == LastDieB) // hard: both dice show 2
            return Bet.Amount * 8.f; // 7:1
        if (Total == 7 || (Total == 4)) return -Bet.Amount; // seven out or easy way
        return 0.f;
    case ECrapsBetZone::HardWay6:
        if (Total == 6 && LastDieA == LastDieB)
            return Bet.Amount * 10.f; // 9:1
        if (Total == 7 || Total == 6) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::HardWay8:
        if (Total == 8 && LastDieA == LastDieB)
            return Bet.Amount * 10.f; // 9:1
        if (Total == 7 || Total == 8) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::HardWay10:
        if (Total == 10 && LastDieA == LastDieB)
            return Bet.Amount * 8.f; // 7:1
        if (Total == 7 || Total == 10) return -Bet.Amount;
        return 0.f;

    // ---- Any 7 ----
    case ECrapsBetZone::Any7:
        if (Total == 7)  return Bet.Amount * 5.f; // 4:1
        return -Bet.Amount;                         // always resolves per roll

    // ---- Any Craps ----
    case ECrapsBetZone::AnyCraps:
        if (Total == 2 || Total == 3 || Total == 12) return Bet.Amount * 8.f; // 7:1
        return -Bet.Amount;

    // ---- Horn (2, 3, 11, 12 — 1/4 each unit) ----
    case ECrapsBetZone::Horn:
        if (Total == 2 || Total == 12) return Bet.Amount * 31.f / 4.f; // 30:1 plus the winning quarter
        if (Total == 3 || Total == 11) return Bet.Amount * 16.f / 4.f;
        return -Bet.Amount;

    // ---- Big 6 / Big 8 ----
    case ECrapsBetZone::Big6:
        if (Total == 6) return Bet.Amount * 2.f;
        if (Total == 7) return -Bet.Amount;
        return 0.f;
    case ECrapsBetZone::Big8:
        if (Total == 8) return Bet.Amount * 2.f;
        if (Total == 7) return -Bet.Amount;
        return 0.f;

    default:
        return 0.f;
    }
}

bool ACrapsTableManager::IsBetRemovable(ECrapsBetZone Zone) const
{
    using Z = ECrapsBetZone;
    if (Zone>=Z::ComeOn4 && Zone<=Z::ComeOn10) return false;
    for (const auto& Bet:ActiveBets) {
        if (Zone==Z::DontPass && Bet.Zone==Z::DontPassOdds) return false;
        if (Zone>=Z::DontComeOn4 && Zone<=Z::DontComeOn10 && int(Bet.Zone)==int(Zone)+12) return false;
        if (Zone>=Z::Small && Zone<=Z::Fire && Bet.Zone==Zone && Bet.TargetNumber!=0) return false;
    }
    // Pass-line flat bet is not removable after the point is set
    if (Zone == ECrapsBetZone::PassLine && CurrentPoint != 0)
    {
        return false;
    }

    // Don't Pass flat bet is technically removable (though disadvantageous)
    // Place, Come, Field, Hardways, Props are always removable
    return true;
}

void ACrapsTableManager::GetOddsRatio(int32 PointNumber, int32& OutNumerator, int32& OutDenominator) const
{
    // True-odds payouts for pass-line odds bets
    switch (PointNumber)
    {
    case 4:
    case 10:
        OutNumerator   = 2;
        OutDenominator = 1;
        break;
    case 5:
    case 9:
        OutNumerator   = 3;
        OutDenominator = 2;
        break;
    case 6:
    case 8:
        OutNumerator   = 6;
        OutDenominator = 5;
        break;
    default:
        OutNumerator   = 1;
        OutDenominator = 1;
        break;
    }
}
