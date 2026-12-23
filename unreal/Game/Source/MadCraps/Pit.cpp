#include "Pit.h"
#include "Components/TextRenderComponent.h"
#include "Interiors.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "DiceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
namespace Pit
{
using Z=ECrapsBetZone;
const TArray<Spot>& Layout()
{
    static const TArray<Spot> Grid={
        {Z::PassLine,0,-51,208,16,TEXT("PASS LINE"),TEXT("Even money   /   P")},
        {Z::DontPass,0,-34,208,14,TEXT("DON'T PASS"),TEXT("Bar 12   /   D")},
        {Z::Field,0,-15,208,20,TEXT("FIELD    2   3   4   9   10   11   12"),TEXT("2 pays double    /    12 pays triple    /    F")},
        {Z::Place4,85,42,32,26,TEXT("4"),TEXT("9 : 5")},
        {Z::Place5,51,42,32,26,TEXT("5"),TEXT("7 : 5")},
        {Z::Place6,17,42,32,26,TEXT("SIX"),TEXT("7 : 6")},
        {Z::Place8,-17,42,32,26,TEXT("8"),TEXT("7 : 6")},
        {Z::Place9,-51,42,32,26,TEXT("NINE"),TEXT("7 : 5")},
        {Z::Place10,-85,42,32,26,TEXT("10"),TEXT("9 : 5")},
        {Z::HardWay4,87,12,32,24,TEXT("2 + 2"),TEXT("7 : 1")},
        {Z::HardWay6,53,12,32,24,TEXT("3 + 3"),TEXT("9 : 1")},
        {Z::HardWay8,-53,12,32,24,TEXT("4 + 4"),TEXT("9 : 1")},
        {Z::HardWay10,-87,12,32,24,TEXT("5 + 5"),TEXT("7 : 1")}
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
    Part(D,FVector::ZeroVector,FVector(9),FLinearColor(.68,.006,.024));
    const FVector Normals[]={FVector(0,0,1),FVector(0,-1,0),FVector(-1,0,0),FVector(1,0,0),FVector(0,1,0),FVector(0,0,-1)};
    const int Masks[]={16,257,273,325,341,365};
    for(int Face=0;Face<6;Face++){
        const FVector N=Normals[Face];
        const FVector U=N.X==0?FVector::ForwardVector:FVector::RightVector;
        const FVector V=FVector::CrossProduct(N,U);
        for(int i=0;i<9;i++) if(Masks[Face]&(1<<i)){
            auto* Pip=Part(D,N*4.51+U*((i%3-1)*2.55)+V*((i/3-1)*2.55),FVector(1.47,1.47,.08),FLinearColor::White,true);
            Pip->SetRelativeRotation(FRotationMatrix::MakeFromZ(N).Rotator());
        }
    }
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
void ShowInk(ACrapsTableActor* T,bool Visible)
{
    if(!T) return;
    TArray<UTextRenderComponent*> Labels; T->GetComponents(Labels);
    for(auto* L:Labels) if(L->ComponentHasTag(TEXT("RailInk"))) L->SetVisibility(Visible);
}
FLinearColor SeatColor(int Seat)
{
    static const FLinearColor Colors[]={{.04,.74,.97},{.98,.49,.06},{.67,.24,.91},{.14,.82,.43}};
    return Colors[FMath::Clamp(Seat,0,3)];
}
void GuestStacks(ACrapsTableActor* T,const TArray<TObjectPtr<ACrapsTableManager>>& Guests,int Point)
{
    if(!T) return;
    TArray<USceneComponent*> Old; T->GetComponents(Old);
    for(auto* C:Old) if(C->ComponentHasTag(TEXT("SeatBet"))) C->DestroyComponent();
    auto Disk=[&](FVector Where,double Width,double Height,FLinearColor Tint){
        auto* M=Part(T,Where,FVector(Width,Width,Height),Tint,true);
        M->ComponentTags.Add(TEXT("SeatBet"));
    };
    const int Values[]={4,5,6,8,9,10};
    FVector Puck(100,60,1.1);
    for(int i=0;i<6;i++) if(Point==Values[i]) Puck.X=Layout()[i+3].X;
    Disk(Puck,9,1.8,Point?FLinearColor::White:FLinearColor(.013,.012,.017));
    auto* Face=Stamp(T,Puck+FVector(0,0,.94),Point?TEXT("ON"):TEXT("OFF"),3.3f,Point?FColor::Black:FColor::White);
    Face->ComponentTags.Add(TEXT("SeatBet"));
    for(int Seat=0;Seat<Guests.Num();Seat++){
        if(!Guests[Seat]) continue;
        for(const auto& Slot:Layout()){
            float Risk=0;
            for(const auto& B:Guests[Seat]->ActiveBets) if(B.Zone==Slot.Zone) Risk+=B.Amount;
            if(Risk<=0) continue;
            const bool Long=Slot.W>100;
            const double X=Slot.X+(Long?Slot.W*.5-6-Seat*6.8:10.5-Seat*5.2);
            const double Y=Slot.Y+(Long?0:Slot.H*.5-3.2);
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
    Part(T,{0,0,-14},{236,146,24},Wood);
    Part(T,{0,0,-1},{222,132,2},Felt)->ComponentTags.Add(TEXT("PitFelt"));
    for(int Side:{-1,1}){
        Part(T,FVector(Side*114,0,3),{9,146,13},Leather);
        Part(T,FVector(Side*110,0,10),{1,144,1},Gold);
        Part(T,FVector(0,Side*69,2),{220,8,10},Wood);
        Part(T,FVector(0,Side*66,7),{220,1,1},Gold);
        Part(T,FVector(0,Side*71,8),{218,5,3},Leather);
    }
    for(const auto& S:Layout()){
        const FLinearColor Ink=S.Zone==Z::PassLine?Gold:FLinearColor(.53,.59,.38);
        auto* InkText=Stamp(T,{S.X,S.Y,.12},S.Name,S.W>100?6.f:7.f,FColor(253,225,163));
        InkText->ComponentTags.Add(TEXT("RailInk")); InkText->SetVisibility(false);
        for(int Side:{-1,1}){
            Part(T,{S.X,S.Y+Side*S.H*.5,.035},{S.W,.26,.05},Ink);
            Part(T,{S.X+Side*S.W*.5,S.Y,.035},{.26,S.H,.05},Ink);
        }
    }
    Die(T->DiceA); Die(T->DiceB); Throw(T,1,1,1);
}
void Stack(ACrapsTableManager& S)
{
    auto* T=S.TableActor; if(!T) return;
    TArray<UStaticMeshComponent*> Parts; T->GetComponents(Parts);
    for(auto* M:Parts) if(M->ComponentHasTag(TEXT("LiveChip"))) M->DestroyComponent();
    for(const auto& Slot:Layout()){
        float Amount=0;
        for(const auto& Bet:S.ActiveBets) if(Bet.Zone==Slot.Zone) Amount+=Bet.Amount;
        if(Amount<=0) continue;
        const auto Color=Amount>=100?FLinearColor(.025,.021,.05):Amount>=25?FLinearColor(.02,.24,.83):FLinearColor(.84,.025,.038);
        const int Count=FMath::Clamp(FMath::CeilToInt(Amount/10.f),1,6);
        for(int n=0;n<Count;n++){
            const FVector P(Slot.X-Slot.W*.5+5,Slot.Y,.55+n*1.1);
            auto* Chip=Part(T,P,{8,8,1},Color,true); Chip->ComponentTags.Add(TEXT("LiveChip"));
            auto* Ring=Part(T,P+FVector(0,0,.51),{5,5,.06},FLinearColor(.94,.78,.46),true); Ring->ComponentTags.Add(TEXT("LiveChip"));
        }
    }
}
void Throw(ACrapsTableActor* T,float Time,int A,int B)
{
    if(!T) return;
    for(int i=0;i<2;i++){
        auto* D=i?T->DiceB:T->DiceA; if(!D) continue;
        const float t=FMath::Clamp(Time*(i?1.f:1.045f),0.f,1.f);
        const float Side=i?1.f:-1.f;
        const float Start=Side*9.f;
        const float X=t<.72f?FMath::Lerp(Start,98.f,t/.72f):FMath::Lerp(98.f,Start,(t-.72f)/.28f);
        const float Height=FMath::Abs(FMath::Sin(5*PI*t))*24*(1-t);
        D->SetActorLocation(FVector(X,12+Side*8*FMath::Sin(PI*t),4.65+Height+3*(1-t)));
        if(t>=1) D->SnapToFaces(i?B:A,0);
        else {
            const FRotator Final[]={{0,0,0},{0,0,90},{-90,0,0},{90,0,0},{0,0,-90},{180,0,0}};
            const float Spin=(1.f-t)*(1.f-t)*1.5f+.5f*(1.f-t);
            D->SetActorRotation(FRotator(Spin*720,Side*Spin*180,Spin*540).Quaternion()*Final[(i?B:A)-1].Quaternion());
        }
    }
}
}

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
        L->SetRelativeLocation(P); L->SetLightColor(C); L->SetIntensity(2600); L->SetAttenuationRadius(590);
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
    if(Index==0) Glow({0,475,52},FLinearColor(.09,.58,1));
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
}
}
