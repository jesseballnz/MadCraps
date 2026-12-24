#include "Pit.h"
#include "Components/TextRenderComponent.h"
#include "Interiors.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "DiceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "VegasDie.h"
#include "Floor.h"
#include "People.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
namespace Pit
{
using Z=ECrapsBetZone;
const TArray<Spot>& Layout()
{
    static const TArray<Spot> Grid={
#include "PrintedSpots.inl"
    };
    return Grid;
}
static UStaticMeshComponent* Part(AActor* Owner,FVector P,FVector Size,FLinearColor Color,bool Round=false)
{
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(P);
    M->SetRelativeScale3D(Size/100.0);
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* Mat=M->CreateDynamicMaterialInstance(0,Base)) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    M->RegisterComponent();
    return M;
}
static void Die(ADiceActor* D)
{
    if(!D) return;
    D->SetActorEnableCollision(false);
    D->SetActorScale3D(FVector(2./3.));
    if(D->DiceMesh) D->DiceMesh->SetVisibility(false);
    Vegas::Attach(D);
}
static UTextRenderComponent* Stamp(ACrapsTableActor* T,FVector Location,const TCHAR* Text,float Height,FColor Color)
{
    auto* Label=NewObject<UTextRenderComponent>(T);
    Label->SetupAttachment(T->GetRootComponent());
    Label->SetRelativeLocation(Location);
    Label->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator());
    Label->SetHorizontalAlignment(EHTA_Center); Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetTextRenderColor(Color); Label->SetWorldSize(Height); Label->SetText(FText::FromString(Text));
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision); Label->SetCastShadow(false);
    Label->RegisterComponent(); return Label;
}
FLinearColor SeatColor(int Seat)
{
    static const FLinearColor Colors[]={{.04,.74,.97},{.98,.49,.06},{.67,.24,.91},{.14,.82,.43}};
    return Colors[FMath::Clamp(Seat,0,3)];
}
#include "RailGuests.inl"
void GuestStacks(ACrapsTableActor* T,const TArray<TObjectPtr<ACrapsTableManager>>& Guests,int Point,Crowd& Cast)
{
    if(!T) return;
    TArray<USceneComponent*> Old; T->GetComponents(Old);
    for(auto* C:Old) if(C->ComponentHasTag(TEXT("SeatBet"))) C->DestroyComponent();
    Cast.Clock=Cast.First?-1.25f:-1.48f; Cast.First=false;
    Patron* Moving=nullptr;
    bool Sound=false;
    float Start=0;
    auto Disk=[&](FVector Where,double Width,double Height,FLinearColor Tint){
        auto* M=Part(T,Where,FVector(Width,Width,Height),Tint,true);
        M->ComponentTags.Add(TEXT("SeatBet"));
        if(Moving){ Moving->Moves.Add(Motion{M,Where,Start,Sound}); Sound=false; M->SetVisibility(false); }
    };
    const int Values[]={4,5,6,8,9,10};
    FVector Puck(151,51,1.1);
    for(int i=0;i<6;i++) if(Point==Values[i]) Puck=FVector(129.1-15.8*i,35,1.1);
    Disk(Puck,9,1.8,Point?FLinearColor::White:FLinearColor(.013,.012,.017));
    auto* Face=Stamp(T,Puck+FVector(0,0,.94),Point?TEXT("ON"):TEXT("OFF"),3.3f,Point?FColor::Black:FColor::White);
    Face->ComponentTags.Add(TEXT("SeatBet"));
    for(int Seat=0;Seat<Guests.Num();Seat++){
        if(!Guests[Seat]) continue;
        auto& Guest=Cast.People[Seat]; Guest.Moves.Reset(); Guest.Count=0;
        TSet<Z> Seen;
        for(const auto& Slot:Layout()){
            Moving=nullptr;
            if(Seen.Contains(Slot.Zone)) continue;
            if(Slot.Zone==Z::PassLine||Slot.Zone==Z::DontPass) { if(Slot.W<Slot.H) continue; }
            if(FMath::Abs(Slot.X)>40 && ((Seat<2)!=(Slot.X>0))) continue;
            Seen.Add(Slot.Zone);
            float Risk=0;
            for(const auto& B:Guests[Seat]->ActiveBets) if(B.Zone==Slot.Zone) Risk+=B.Amount;
            if(Slot.Zone>=Z::Place4 && Slot.Zone<=Z::Place10){
                const int Index=int(Slot.Zone)-int(Z::Place4);
                for(int Dark=0;Dark<2;Dark++){
                    const Z Contract=Z(int(Dark?Z::DontComeOn4:Z::ComeOn4)+Index);
                    float Flat=0; for(const auto& B:Guests[Seat]->ActiveBets) if(B.Zone==Contract) Flat+=B.Amount;
                    if(Flat<=0) continue;
                    const FVector P(Slot.X+(Seat%2?3.5:-3.5),Slot.Y+(Dark?2.0:-6.6),.53);
                    Disk(P,4.6,.86,SeatColor(Seat));
                    Disk(P+FVector(0,0,.47),3.1,.09,Dark?FLinearColor::Black:FLinearColor::White);
                }
            }
            if(Risk<=0) continue;
            if(Risk>Guest.Prior.FindRef(Slot.Zone)){
                Moving=&Guest; Sound=true; Start=.34f*Seat+.68f*Guest.Count++;
            }
            const double X=Slot.X+FMath::Clamp((Seat%2==0?1.:-1.)*Slot.W*.31,-Slot.W*.5+2.4,Slot.W*.5-2.4);
            const double Y=Slot.Y+Slot.H*.5-2.6;
            const int Count=FMath::Clamp(FMath::CeilToInt(Risk/10.f),1,4);
            for(int n=0;n<Count;n++) Disk({X,Y,.52+n*.82},4.6,.78,SeatColor(Seat));
            Disk({X,Y,.14+Count*.82},2.9,.08,FLinearColor(.96,.86,.62));
        }
    }
}
void Build(ACrapsTableActor* T)
{
    if(!T) return;
    const FLinearColor Wood(.14,.041,.016),Leather(.026,.012,.009),Gold(.76,.43,.12),Felt(.008,.123,.087);
    auto* Oak=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    auto* Pad=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    for(int Side:{-1,1}){
        auto* Fill=NewObject<UPointLightComponent>(T); Fill->SetupAttachment(T->GetRootComponent());
        Fill->SetRelativeLocation(FVector(Side*84,-139,58)); Fill->SetIntensity(560.f);
        Fill->SetLightColor(FLinearColor(.79,.89,1)); Fill->SetAttenuationRadius(310);
        Fill->SetCastShadows(false); Fill->RegisterComponent();
    }
    auto* Sun=NewObject<UDirectionalLightComponent>(T);
    Sun->SetupAttachment(T->GetRootComponent());
    Sun->SetRelativeRotation(FRotator(-42,28,0));
    Sun->SetIntensity(8.f);
    Sun->SetLightColor(FLinearColor(1.f,.86f,.68f));
    Sun->SetCastShadows(true);
    Sun->RegisterComponent();
    auto* Sky=NewObject<USkyLightComponent>(T);
    Sky->SetupAttachment(T->GetRootComponent());
    Sky->SetIntensity(1.4f);
    Sky->SetLowerHemisphereColor(FLinearColor(.42f,.3f,.18f));
    Sky->bLowerHemisphereIsBlack=false;
    Sky->SetRealTimeCapture(false);
    Sky->RegisterComponent();
    Part(T,{0,0,-14},{345,185,25},Wood)->SetMaterial(0,Oak);
    Part(T,{0,0,-1},{326,166,1.9},Felt);
    auto* Cloth=Part(T,{0,0,0},{320,160,1},Felt);
    Cloth->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    Cloth->SetRelativeRotation(FRotator(0,180,0));
    if(auto* Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_CasinoCloth.M_CasinoCloth"))) Cloth->SetMaterial(0,Print);
    else UE_LOG(LogTemp,Error,TEXT("Missing casino cloth material"));
    for(int Side:{-1,1}){
        Part(T,FVector(Side*166,0,7),{11,174,19},Wood)->SetMaterial(0,Oak);
        Part(T,FVector(Side*160.6,0,7),{1,160,14},Leather)->SetMaterial(0,Pad);
        Part(T,FVector(Side*166,0,17),{14,176,4},Leather)->SetMaterial(0,Pad);
        Part(T,FVector(Side*159.5,0,16),{.65,164,1},Gold);
        Part(T,FVector(0,Side*85,4),{320,9,12},Wood)->SetMaterial(0,Oak);
        Part(T,FVector(0,Side*82,10),{320,.7,1},Gold);
        Part(T,FVector(0,Side*87,11),{324,7,4},Leather)->SetMaterial(0,Pad);
        for(int n=0;n<3;n++) Part(T,FVector(0,Side*(83.6+n*1.5),11),{318,.6,.6},Gold);
        for(int n=0;n<4;n++){
            const double X=Side*(37+n*36);
            Part(T,FVector(X,-87,13),{6.5,6.5,.4},Gold,true);
            Part(T,FVector(X,-87,13.25),{5.6,5.6,.24},Leather,true);
        }
    }
    Part(T,{0,93,10},{109,21,5},Wood)->SetMaterial(0,Oak);
    Part(T,{0,93,12.7},{106,19,.6},Leather)->SetMaterial(0,Pad);
    const FLinearColor Denoms[]={{.72,.024,.036},{.02,.15,.34},{.025,.31,.12},{.88,.81,.58},{.027,.018,.034}};
    const FLinearColor Spots[]={{.95,.9,.7},{.9,.9,.92},{.95,.82,.2},{.2,.08,.04},{.95,.9,.7}};
    for(int i=0;i<20;i++){
        const FVector Center((i-9.5)*5.1,93,13.4);
        const FLinearColor Body=Denoms[i/4], Spot=Spots[i/4];
        for(int n=0;n<8;n++){
            const FVector P=Center+FVector(0,0,n*.82f);
            Part(T,P,{4.6,4.6,.7},Body,true);
            if(n==7 || n==0){
                Part(T,P+FVector(0,0,n==7?.28f:-.28f),{2.2,2.2,.1},Spot,true);
                for(int s=0;s<6;s++){
                    const float A=s/6.f*2.f*PI;
                    Part(T,P+FVector(FMath::Cos(A)*2.0f,FMath::Sin(A)*2.0f,0),{.45,.8,.58},Spot);
                }
            }
        }
    }
    Die(T->DiceA); Die(T->DiceB); Throw(T,Toss::Pair{},1,1,1);
    Floor::Build(T);
}
void Stack(ACrapsTableManager& S,const TMap<ECrapsBetZone,int32>& Preferred)
{
    auto* T=S.TableActor; if(!T) return;
    TArray<UStaticMeshComponent*> Parts; T->GetComponents(Parts);
    for(auto* M:Parts) if(M->ComponentHasTag(TEXT("LiveChip"))) M->DestroyComponent();
    TMap<Z,float> Amounts;
    for(const auto& Bet:S.ActiveBets) Amounts.FindOrAdd(Bet.Zone)+=Bet.Amount;
    for(const auto& Pair:Amounts){
        const float Amount=Pair.Value;
        Z Target=Pair.Key; const bool Travel=Target>=Z::ComeOn4 && Target<=Z::DontComeOn10;
        if(Travel) Target=Z(int(Z::Place4)+(int(Target)-int(Z::ComeOn4))%6);
        const int* Choice=Preferred.Find(Travel?(Pair.Key<=Z::ComeOn10?Z::Come:Z::DontCome):Pair.Key);
        const int Index=Choice && !Travel?*Choice:Layout().IndexOfByPredicate([&](const Spot& L){
            return L.Zone==Target && (!Travel || !Choice || L.X*Layout()[*Choice].X>0);
        });
        if(!Layout().IsValidIndex(Index)) continue;
        const auto& Slot=Layout()[Index];
        const auto Color=Amount>=100?FLinearColor(.025,.021,.05):Amount>=25?FLinearColor(.02,.24,.83):FLinearColor(.84,.025,.038);
        const int Count=FMath::Clamp(FMath::CeilToInt(Amount/10.f),1,6);
        for(int n=0;n<Count;n++){
            const FVector P(Slot.X-Slot.W*.5+3,Slot.Y+(Travel?(Pair.Key<=Z::ComeOn10?6:-6):0),.47+n*.9);
            auto* Chip=Part(T,P,{4.8,4.8,.78},Color,true); Chip->ComponentTags.Add(TEXT("LiveChip"));
            auto* Ring=Part(T,P+FVector(0,0,.32),{2.3,2.3,.1},FLinearColor(.94,.78,.46),true); Ring->ComponentTags.Add(TEXT("LiveChip"));
            for(int s=0;s<6;s++){
                const float A=s/6.f*2.f*PI;
                auto* Spot=Part(T,P+FVector(FMath::Cos(A)*2.05f,FMath::Sin(A)*2.05f,0),{.5,.85,.62},FLinearColor(.95,.9,.72));
                Spot->ComponentTags.Add(TEXT("LiveChip"));
            }
        }
    }
}
void PlanThrow(ACrapsTableActor* T,Toss::Pair& Paths)
{
    TArray<FVector> Avoid;
    if(T){
        TArray<UStaticMeshComponent*> Meshes;T->GetComponents(Meshes);
        for(auto* M:Meshes) if(M->ComponentHasTag(TEXT("LiveChip"))||M->ComponentHasTag(TEXT("SeatBet"))) Avoid.Add(M->GetRelativeLocation());
    }
    const double Side=Paths.Dice[0].End.X+Paths.Dice[1].End.X>0?-1.:1.;
    Paths.Plan(Side,[](double Low,double High){return FMath::RandRange(Low,High);},[&](Toss::Pos P){
        for(const FVector& V:Avoid) if(FVector::DistSquared2D(V,FVector(P.X,P.Y,P.Z))<121) return false;
        return true;
    });
}
void Throw(ACrapsTableActor* T,const Toss::Pair& Paths,float Time,int A,int B)
{
    if(!T) return;
    for(int i=0;i<2;i++){
        auto* D=i?T->DiceB:T->DiceA; if(!D) continue;
        const auto& Track=Paths.Dice[i];
        const float t=FMath::Clamp(float(Time/Track.Duration),0.f,1.f);
        const float Side=i?1.f:-1.f;
        const auto Position=Track.At(Time);
        D->SetActorLocation(FVector(Position.X,Position.Y,Position.Z));
        if(t>=1) D->SnapToFaces(i?B:A,0);
        else {
            const FRotator Final[]={{0,0,0},{0,0,90},{-90,0,0},{90,0,0},{0,0,-90},{180,0,0}};
            const float Spin=(1.f-t)*(1.f-t)*1.5f+.5f*(1.f-t);
            D->SetActorRotation(FRotator(Spin*720,Side*Spin*180,Spin*540).Quaternion()*Final[(i?B:A)-1].Quaternion());
        }
    }
}
}

struct Swimmer {
    TWeakObjectPtr<USceneComponent> Root;
    FVector P,V;
    float Speed=30, Nerve=1, PreferZ=40, Phase=0;
};
static Swimmer School[12];
static int FishN=0;
namespace Pit {
void Room(ACrapsTableActor* T,int Index)
{
    if(!T) return;
    struct Finish { FLinearColor Wall,Trim,Carpet,Light,Cloth; };
    const Finish Set[]={
        {{.22,.052,.012},{.92,.46,.076},{.16,.019,.012},{1,.48,.14},{.009,.16,.07}},
        {{.21,.16,.11},{.86,.61,.29},{.12,.027,.065},{1,.79,.55},{.17,.018,.047}},
        {{.59,.48,.35},{.78,.49,.12},{.08,.015,.03},{1,.86,.69},{.032,.065,.15}},
        {{.012,.039,.05},{.18,.48,.39},{.013,.03,.065},{.12,.86,.74},{.008,.125,.096}}
    };
    const auto& F=Set[Index];
    TArray<USceneComponent*> Existing; T->GetComponents(Existing);
    for(auto* M:Existing){
        if(M->ComponentHasTag(TEXT("PitRoom"))) M->DestroyComponent();
        else if(M->ComponentHasTag(TEXT("PitFelt"))) if(auto* Mesh=Cast<UStaticMeshComponent>(M))
            if(auto* Mat=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0))) Mat->SetVectorParameterValue(TEXT("Color"),F.Cloth);
    }
    auto Shape=[&](FVector P,FVector Size,FLinearColor Tint,bool Round=false){
        auto* M=Part(T,P,Size,Tint,Round); M->ComponentTags.Add(TEXT("PitRoom")); M->SetCastShadow(false); return M;
    };
    auto Glow=[&](FVector P,FLinearColor C){
        auto* L=NewObject<UPointLightComponent>(T); L->SetupAttachment(T->GetRootComponent());
        L->SetRelativeLocation(P); L->SetLightColor(C); L->SetIntensity(950); L->SetAttenuationRadius(590);
        L->SetCastShadows(false); L->ComponentTags.Add(TEXT("PitRoom")); L->RegisterComponent();
    };
    const FLinearColor Onyx(.014,.009,.018),Glass(.74,.83,.88);
    Shape({0,0,-94},{1800,1800,8},F.Carpet);
    Shape({0,0,-55},{183,91,70},Onyx);
    Shape({0,632,116},{1720,22,420},F.Wall);
    Shape({0,100,326},{1800,1600,10},F.Wall);
    for(int s:{-1,1}){
        Shape(FVector(720*s,0,110),{20,1480,420},F.Wall);
        Glow(FVector(258*s,259,143),F.Light);
        for(int k=0;k<4;k++) Shape(FVector(s*(160+18*k),100,-89),{2,1250,1},F.Trim);
    }
    Glow({0,465,160},F.Light);
    // Batch repeating decor by primitive and finish, not per individual object.
    const FLinearColor Palette[]={
        F.Trim,{.83,.69,.48},{.008,.009,.014},{.23,.01,.035},{.012,.16,.46},
        {.01,.49,.34},{1,.46,.06},{.88,.054,.02},{.38,.04,.52},{.6,.84,1},
        {.092,.029,.008},{.014,.095,.045}
    };
    static_assert(UE_ARRAY_COUNT(Palette)==Interiors::FinishCount);
    constexpr int BatchCount=3*int(Interiors::FinishCount);
    TArray<FTransform> Batches[BatchCount];
    Interiors::Furnish(Index,[&](const Interiors::Piece& P){
        Batches[int(P.Shape)*int(Interiors::FinishCount)+int(P.Surface)].Emplace(
            FRotator(P.Pitch,P.Yaw,P.Roll).Quaternion(),FVector(P.X,P.Y,P.Z),FVector(P.W,P.D,P.H)/100.);
    });
    const TCHAR* Models[]={TEXT("/Engine/BasicShapes/Cube.Cube"),TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),TEXT("/Engine/BasicShapes/Sphere.Sphere")};
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    for(int n=0;n<BatchCount;n++){
        if(Batches[n].IsEmpty()) continue;
        auto* Batch=NewObject<UInstancedStaticMeshComponent>(T);
        Batch->SetupAttachment(T->GetRootComponent());
        Batch->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Models[n/int(Interiors::FinishCount)]));
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCastShadow(false);
        Batch->ComponentTags.Add(TEXT("PitRoom"));
        if(Base) if(auto* Mat=Batch->CreateDynamicMaterialInstance(0,Base))
            Mat->SetVectorParameterValue(TEXT("Color"),Palette[n%int(Interiors::FinishCount)]);
        Batch->AddInstances(Batches[n],false,false,false);
        Batch->RegisterComponent();
    }
    // Keep the foreground neutral so players can read the dice and chips.
    if(Index==0) Glow({0,475,52},FLinearColor(.04,.18,.42));
    if(Index==1) Glow({0,393,116},FLinearColor(1,.54,.42));
    if(Index==2) Glow({0,534,115},FLinearColor(.39,.55,1));
    if(Index==3) Glow({0,388,51},FLinearColor(.04,1,.6));
    for(int side:{-1,1}) for(int row=0;row<3;row++){
        const int X=side*(220+row*128);
        Shape(FVector(X,317,108),{48,48,400},Index==2?Glass:F.Wall,Index!=3);
        for(int z:{-68,112,263,286}) Shape(FVector(X,317,z),{62,62,9},F.Trim,Index!=3);
        if(Index==2){ // fluted shafts, stepped capitals
            for(int k=0;k<12;k++) Shape(FVector(X+24*FMath::Cos(k*PI/6),317+24*FMath::Sin(k*PI/6),102),{4,4,310},F.Wall,true);
            Shape(FVector(X,317,300),{82,82,18},Glass);
        }
        if(Index==0) for(int k:{-1,0,1}) Shape(FVector(X+k*11,291,81),{4,4,238},F.Light);
    }
    if(Index==3){ // layered marquee and stepped coves
        for(int k=0;k<7;k++){
            Shape(FVector(0,510-k*58,177+k*18),{1280,38,14},Onyx);
            Shape(FVector(0,490-k*58,177+k*18),{1280,3,5},k%2?FLinearColor(.57,.27,.054):F.Light);
        }
    }else if(Index!=1){
        const int Count=1;
        for(int j=0;j<Count;j++){
            const int X=Count==1?0:(j-1)*248;
            const float R=Index==2?112.f:82.f;
            Shape(FVector(X,274,268),{6,6,118},F.Trim,true);
            for(int Ring=1;Ring<=3;Ring++){
                float Radius=R*Ring/3.f;
                Shape(FVector(X,274,131+Ring*26),FVector(2*Radius,2*Radius,6),F.Trim,true);
                for(int k=0;k<16;k++){
                    const float Angle=2*PI*k/16;
                    Shape(FVector(X+Radius*FMath::Cos(Angle),274+Radius*FMath::Sin(Angle),120+Ring*26),FVector(5,5,24+8*(k%2)),k%2?Glass:F.Light,true);
                }
            }
            Glow(FVector(X,246,112),F.Light);
        }
        if(Index==2) for(int k=0;k<6;k++) Shape(FVector(0,274,310-k*10),FVector(260+54*k,260+54*k,8),k%2?F.Trim:F.Wall,true);
        if(Index==0) for(int k=0;k<9;k++) Shape(FVector(0,611,166+k*12),{1250,9,5},F.Trim);
    }
    const FLinearColor Motif[]={{.62,.08,.04},{.72,.5,.18},{.55,.12,.1},{.08,.28,.16}};
    for(int x=-7;x<=7;x++) for(int y=-4;y<=3;y++){
        if(FMath::Abs(x)<3 && y>-1 && y<2) continue;
        Shape(FVector(x*52.f,-30.f+y*48.f,-89.55f),{18,18,.28},(x+y)%2?Motif[Index]:F.Trim);
    }
    Shape({0,-170,-89.4},{220,70,.3},F.Trim);
    Shape({0,-170,-89.2},{160,36,.25},Motif[Index]);
    if(Index==0){
        FishN=12;
        const FLinearColor Scales[]={
            {.95,.55,.12},{.86,.82,.74},{.2,.45,.72},{.92,.78,.2},{.95,.95,.9},{.7,.22,.12}
        };
        for(int i=0;i<FishN;i++){
            auto& Mind=School[i];
            Mind.P=FVector(-100.f+float(i%4)*64.f, 532.f, 86.f+float(i%4)*9.f);
            Mind.V=FVector(i%2?1.f:-1.f, 0.f, 0.f)*(22.f+float(i%4)*8.f);
            Mind.Speed=22.f+float(i%5)*8.f;
            Mind.Nerve=.55f+float(i%4)*.35f;
            Mind.PreferZ=84.f+float(i%4)*8.f;
            Mind.Phase=float(i)*1.7f;
            auto* Root=NewObject<USceneComponent>(T);
            Root->SetupAttachment(T->GetRootComponent());
            Root->SetRelativeLocation(Mind.P);
            Root->ComponentTags.Add(TEXT("PitRoom"));
            Root->RegisterComponent();
            Mind.Root=Root;
            const TCHAR* Meshes[]={TEXT("/Engine/BasicShapes/Cube.Cube"),TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),TEXT("/Engine/BasicShapes/Sphere.Sphere")};
            auto Hitch=[&](FVector P,FVector Size,FLinearColor C,int Shape){
                auto* M=NewObject<UStaticMeshComponent>(T);
                M->SetupAttachment(Root);
                M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Meshes[Shape]));
                M->SetRelativeLocation(P);
                M->SetRelativeScale3D(Size/100.f);
                M->SetCastShadow(false);
                if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
                    if(auto* Mat=M->CreateDynamicMaterialInstance(0,Base)) Mat->SetVectorParameterValue(TEXT("Color"),C);
                M->ComponentTags.Add(TEXT("PitRoom"));
                M->RegisterComponent();
            };
            const FLinearColor Scale=Scales[i%6];
            Hitch({6,0,0},{46,16,20},Scale,2);
            Hitch({2,0,-3},{28,12,10},Scale*.65f+FLinearColor(.25,.2,.12),2);
            Hitch({-22,0,1},{12,2.4,22},Scale*.7f,0);
            Hitch({-30,0,7},{8,1.6,10},Scale*.55f,0);
            Hitch({-30,0,-5},{8,1.6,10},Scale*.55f,0);
            Hitch({4,0,12},{14,1.6,8},Scale*.8f,0);
            Hitch({16,-7,3},{3.4,3.4,3.4},FLinearColor(.02,.02,.02),2);
            Hitch({16,7,3},{3.4,3.4,3.4},FLinearColor(.02,.02,.02),2);
        }
    }else FishN=0;
}
void TickLife(float Dt){
    for(int i=0;i<FishN;i++){
        auto& F=School[i];
        if(!F.Root.IsValid()) continue;
        F.Phase+=Dt;
        FVector Wish(FMath::Sin(F.Phase*F.Nerve), FMath::Cos(F.Phase*F.Nerve*.73f), FMath::Sin(F.Phase*.55f+i));
        Wish.Z+=(F.PreferZ-F.P.Z)*.05f;
        if(F.P.X<-145||F.P.X>145) Wish.X=F.P.X<0?1.8f:-1.8f;
        if(F.P.Y<528||F.P.Y>538) Wish.Y=F.P.Y<533?1.4f:-1.4f;
        if(F.P.Z<70||F.P.Z>118) Wish.Z=F.P.Z<94?1.6f:-1.6f;
        for(int j=0;j<FishN;j++) if(j!=i && School[j].Root.IsValid()){
            const FVector D=F.P-School[j].P;
            if(D.SizeSquared()<220.f) Wish+=D.GetSafeNormal()*1.6f;
        }
        if((int(F.Phase*F.Nerve*3)%17)==0) Wish*=2.2f;
        F.V=FMath::Lerp(F.V, Wish.GetSafeNormal()*F.Speed, FMath::Clamp(Dt*2.4f,0.f,1.f));
        F.P+=F.V*Dt;
        F.Root->SetRelativeLocation(F.P);
        if(F.V.SizeSquared()>4.f) F.Root->SetRelativeRotation(F.V.Rotation());
    }
}
}
