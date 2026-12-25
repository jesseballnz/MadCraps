#include "RaceFeed.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformTime.h"

namespace RaceFeed {
static const TCHAR* FeedUrl=TEXT("https://dev.betman.co.nz/betman-tv-data/races.json"); // DEV only
static constexpr double PollEvery=15., Timeout=8., MaxAge=120., MaxFuture=30.;
struct FRace { FString Id, Meeting, Name, Status, Start; int Number=0, Distance=0; FString Track; int64 AdvertisedStart=0; TArray<FRunner> Runners; };
static TArray<FRace> Races;
static FDateTime Updated; static bool bHave=false;
static FString Wanted, FailText;
static FBoard Current;
static bool bInFlight=false; static double NextPoll=0, NextCheck=0, Skew=0;
static double Now(){ return FDateTime::UtcNow().ToUnixTimestampDecimal()+Skew; }
void DebugSkew(double S){ Skew=S; NextCheck=0; }
static FBoard Unavailable(const FString& Why){ FBoard B; B.Message=Why; return B; }
static bool Closed(const FString& S){ const FString L=S.ToLower(); return L==TEXT("closed")||L==TEXT("final")||L==TEXT("cancelled")||L==TEXT("abandoned"); }

static void Rebuild(){   // atomic: build a complete board, then swap
    if(!bHave){ Current=Unavailable(FailText.IsEmpty()?TEXT("Race information unavailable"):FailText); return; }
    const double Age=Now()-Updated.ToUnixTimestampDecimal();
    if(Age>MaxAge){ Current=Unavailable(TEXT("Race information stale")); return; }
    if(Age<-MaxFuture){ Current=Unavailable(TEXT("Race information unavailable")); return; }
    const FRace* Pick=nullptr;
    if(!Wanted.IsEmpty()){
        for(const FRace& R:Races) if(R.Id==Wanted){ Pick=&R; break; }
        if(!Pick){ Current=Unavailable(TEXT("Requested race not in feed")); return; }   // never substitute
    }else{
        for(const FRace& R:Races) if(R.AdvertisedStart>Now() && !Closed(R.Status) && (!Pick||R.AdvertisedStart<Pick->AdvertisedStart)) Pick=&R;
        if(!Pick){ Current=Unavailable(TEXT("Feed connected  /  no races listed yet")); return; }
    }
    FBoard B; B.bValid=true; B.EventId=Pick->Id;
    B.Heading=FString::Printf(TEXT("%s  R%d"),*Pick->Meeting,Pick->Number);
    B.Description=Pick->Name;
    B.Conditions=FString::Printf(TEXT("%dm   %s"),Pick->Distance,*Pick->Track);
    B.StartAndStatus=FString::Printf(TEXT("%s   %s"),*Pick->Start,*Pick->Status);
    B.Runners=Pick->Runners;
    Current=MoveTemp(B);
}
static void Parse(const FString& Body){
    TSharedPtr<FJsonObject> Root;
    auto Reader=TJsonReaderFactory<>::Create(Body);
    FString Stamp; FDateTime T;
    if(!FJsonSerializer::Deserialize(Reader,Root)||!Root.IsValid()||!Root->TryGetStringField(TEXT("updatedAt"),Stamp)||!FDateTime::ParseIso8601(*Stamp,T)||!(Stamp.EndsWith(TEXT("Z"))||Stamp.Right(6).Contains(TEXT("+"))||(Stamp.Len()>6&&Stamp[Stamp.Len()-3]==TEXT(':')&&Stamp.Right(6).Contains(TEXT("-"))))){
        bHave=false; Races.Reset(); FailText=TEXT("Race information unavailable"); return;
    }
    const TArray<TSharedPtr<FJsonValue>>* List=nullptr;
    if(!Root->TryGetArrayField(TEXT("races"),List)){ bHave=false; Races.Reset(); FailText=TEXT("Race information unavailable"); return; }
    TArray<FRace> Fresh;
    for(const auto& V:*List){
        const auto O=V->AsObject(); if(!O.IsValid()) continue;
        FRace R; double D=0;
        O->TryGetStringField(TEXT("event_id"),R.Id); if(R.Id.IsEmpty()) continue;
        O->TryGetStringField(TEXT("meeting"),R.Meeting); O->TryGetStringField(TEXT("description"),R.Name);
        O->TryGetStringField(TEXT("race_status"),R.Status); O->TryGetStringField(TEXT("start_time_nz"),R.Start);
        O->TryGetStringField(TEXT("track_condition"),R.Track);
        if(O->TryGetNumberField(TEXT("race_number"),D)) R.Number=int(D);
        if(O->TryGetNumberField(TEXT("distance"),D)) R.Distance=int(D);
        if(O->TryGetNumberField(TEXT("advertised_start"),D)) R.AdvertisedStart=int64(D);
        const TArray<TSharedPtr<FJsonValue>>* Run=nullptr;
        if(O->TryGetArrayField(TEXT("runners"),Run)) for(const auto& RV:*Run){
            const auto RO=RV->AsObject(); if(!RO.IsValid()) continue;
            bool Scratched=false; const bool Known=RO->TryGetBoolField(TEXT("is_scratched"),Scratched); if(Scratched) continue;
            FRunner X; X.Unconfirmed=!Known; double N=0; RO->TryGetStringField(TEXT("name"),X.Name); RO->TryGetStringField(TEXT("jockey"),X.Jockey);
            if(RO->TryGetNumberField(TEXT("runner_number"),N)) X.Number=int(N);
            if(RO->TryGetNumberField(TEXT("barrier"),N)) X.Barrier=int(N);
            R.Runners.Add(X);   // odds / model_probabilities deliberately never read
        }
        R.Runners.Sort([](const FRunner& A,const FRunner& B){return A.Number<B.Number;});
        Fresh.Add(MoveTemp(R));
    }
    { TSet<FString> Seen,Dup; for(const FRace& R:Fresh){ if(Seen.Contains(R.Id)) Dup.Add(R.Id); Seen.Add(R.Id); } Fresh.RemoveAll([&](const FRace& R){return Dup.Contains(R.Id);}); }   // ambiguous duplicate ids rejected
    Races=MoveTemp(Fresh); Updated=T; bHave=true; FailText.Reset();
}
static void Fetch(){
    if(bInFlight) return;
    bInFlight=true;
    auto Req=FHttpModule::Get().CreateRequest();
    Req->SetURL(FeedUrl); Req->SetVerb(TEXT("GET")); Req->SetTimeout(float(Timeout));
    Req->OnProcessRequestComplete().BindLambda([](FHttpRequestPtr,FHttpResponsePtr Resp,bool bOk){
        bInFlight=false;
        if(bOk&&Resp.IsValid()&&Resp->GetResponseCode()==200) Parse(Resp->GetContentAsString());
        else { bHave=false; Races.Reset(); FailText=TEXT("Race information unavailable"); }   // clear on failure
        Rebuild();
    });
    if(!Req->ProcessRequest()){ bInFlight=false; bHave=false; Races.Reset(); FailText=TEXT("Race information unavailable"); Rebuild(); }
}
void Tick(float){
    const double T=FPlatformTime::Seconds();   // wall clock: frame Dt stalls while the window is slow
    if(T>=NextPoll){ NextPoll=T+PollEvery; Fetch(); }
    if(T>=NextCheck){ NextCheck=T+1.; Rebuild(); }
}
void SetEvent(const FString& Id){ Wanted=Id; Rebuild(); }
FString Event(){ return Wanted; }
const FBoard& Board(){ return Current; }
TArray<FString> EventIds(){ TArray<FString> Out; for(const FRace& R:Races) if(!Closed(R.Status)) Out.Add(R.Id); return Out; }
}
