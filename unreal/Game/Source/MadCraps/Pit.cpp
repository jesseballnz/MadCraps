#include "Pit.h"
#include "Components/TextRenderComponent.h"
#include "Interiors.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "DiceActor.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "VegasDie.h"
#include "Aquarium.h"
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
#include "TableShell.inl"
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
    FVector Puck(146.,17.,1.1);
    for(int i=0;i<6;i++) if(Point==Values[i]) for(const auto& Slot:Layout()) if(Slot.Zone==Z(int(Z::Place4)+i) && Slot.X>0){ Puck=FVector(Slot.X,Slot.Y,1.1); break; }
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
                    const FVector P(Slot.X+(Seat%2?3.5:-3.5),Slot.Y+(Dark?2.7:-2.7),.53);
                    Disk(P,4.6,.86,SeatColor(Seat));
                    Disk(P+FVector(0,0,.47),3.1,.09,Dark?FLinearColor::Black:FLinearColor::White);
                }
            }
            if(Risk<=0) continue;
            if(Risk>Guest.Prior.FindRef(Slot.Zone)){
                Moving=&Guest; Sound=true; Start=.34f*Seat+.68f*Guest.Count++;
            }
            const double X=Slot.X+FMath::Clamp((Seat%2==0?1.:-1.)*Slot.W*.31,-Slot.W*.5+2.5,Slot.W*.5-2.5);
            const double Y=Slot.Y+FMath::Clamp(Slot.H*.5-2.6,-Slot.H*.5+2.5,Slot.H*.5-2.5);
            const int Count=FMath::Clamp(FMath::CeilToInt(Risk/10.f),1,4);
            for(int n=0;n<Count;n++) Disk({X,Y,.52+n*.82},4.6,.78,SeatColor(Seat));
            Disk({X,Y,.14+Count*.82},2.9,.08,FLinearColor(.96,.86,.62));
        }
    }
}
void Build(ACrapsTableActor* T)
{
    if(!T) return;
    const FLinearColor Wood(.14,.041,.016),Leather(.026,.012,.009),Felt(.008,.123,.087);
    auto* Oak=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    auto* Pad=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    for(int Side:{-1,1}){
        auto* Fill=NewObject<UPointLightComponent>(T); Fill->SetupAttachment(T->GetRootComponent());
        Fill->SetRelativeLocation(FVector(Side*142,-32,92)); Fill->SetIntensity(950.f);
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
    auto Stadium=[&](UMaterialInterface* Mat,FLinearColor Tint,double Z){
        const double R=57, CX=137.5;
        TArray<FVector> P,Nm; TArray<FVector2D> UV; TArray<int32> Idx; TArray<int32> Ring;
        auto Add=[&](double X,double Y){
            P.Add(FVector(X,Y,Z)); Nm.Add(FVector(0,0,1));
            UV.Add(FVector2D((194.5-X)/389.,(57.-Y)/114.));
            return P.Num()-1;
        };
        auto Arc=[&](double Ox,double A0,double A1,int N){
            for(int i=0;i<N;i++){
                const double A=FMath::DegreesToRadians(A0+(A1-A0)*i/double(N));
                Ring.Add(Add(Ox+R*FMath::Cos(A),R*FMath::Sin(A)));
            }
        };
        const int Centre=Add(0,0);
        Arc(CX,-90,90,32); Ring.Add(Add(CX,R));
        Arc(-CX,90,270,32); Ring.Add(Add(-CX,-R));
        for(int i=0;i<Ring.Num();i++) Idx.Append({Centre,Ring[(i+1)%Ring.Num()],Ring[i]});
        auto* M=NewObject<UProceduralMeshComponent>(T);
        M->SetupAttachment(T->GetRootComponent());
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->CreateMeshSection(0,P,Idx,Nm,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        if(Mat) M->SetMaterial(0,Mat);
        else if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))){
            auto* D=UMaterialInstanceDynamic::Create(Base,M); D->SetVectorParameterValue(TEXT("Color"),Tint); M->SetMaterial(0,D);
        }
        M->RegisterComponent();
    };
    Stadium(nullptr,Felt,-0.55);
    if(auto* Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_CasinoCloth.M_CasinoCloth"))) Stadium(Print,Felt,0.12);
    else UE_LOG(LogTemp,Error,TEXT("Missing casino cloth material"));
    Shell(T,Oak,Pad);
    const double BankY=69.5;
    Part(T,{0,BankY,10},{109,21,5},Wood)->SetMaterial(0,Oak);
    Part(T,{0,BankY,12.7},{106,19,.6},Leather)->SetMaterial(0,Pad);
    const FLinearColor Denoms[]={{.72,.024,.036},{.02,.15,.34},{.025,.31,.12},{.88,.81,.58},{.027,.018,.034}};
    const FLinearColor Spots[]={{.95,.9,.7},{.9,.9,.92},{.95,.82,.2},{.2,.08,.04},{.95,.9,.7}};
    for(int i=0;i<20;i++){
        const FVector Center((i-9.5)*5.1,69.5,13.4);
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
    TArray<USceneComponent*> Parts; T->GetComponents(Parts);
    for(auto* M:Parts) if(M->ComponentHasTag(TEXT("LiveChip"))) M->DestroyComponent();
    TMap<Z,TArray<float>> Amounts;
    for(const auto& Bet:S.ActiveBets) Amounts.FindOrAdd(Bet.Zone).Add(Bet.Amount);
    for(const auto& Pair:Amounts){
        Z Target=Pair.Key; const bool Travel=Target>=Z::ComeOn4 && Target<=Z::DontComeOn10;
        if(Travel) Target=Z(int(Z::Place4)+(int(Target)-int(Z::ComeOn4))%6);
        const int* Choice=Preferred.Find(Travel?(Pair.Key<=Z::ComeOn10?Z::Come:Z::DontCome):Pair.Key);
        const int Index=Choice && !Travel?*Choice:Layout().IndexOfByPredicate([&](const Spot& L){
            return L.Zone==Target && (!Travel || !Choice || L.X*Layout()[*Choice].X>0);
        });
        if(!Layout().IsValidIndex(Index)) continue;
        const auto& Slot=Layout()[Index];
        const FLinearColor Ivory(.97,.91,.73),Gold(.86,.53,.13),Ink(.019,.009,.035);
        for(int n=0;n<Pair.Value.Num();n++){
            const float Value=Pair.Value[n];
            const auto Color=Value>=500?FLinearColor(.33,.025,.68):Value>=100?Ink:Value>=25?FLinearColor(.012,.34,.114):Value>=10?FLinearColor(.015,.143,.63):Value>=5?FLinearColor(.76,.013,.027):FLinearColor(.86,.85,.80);
            const double In=FMath::Min(3.,Slot.W*.5);
            const FVector P(Slot.X-Slot.W*.5+In,Slot.Y+FMath::Clamp(Travel?(Pair.Key<=Z::ComeOn10?4.:-4.):0.,-Slot.H*.5+2.5,Slot.H*.5-2.5),.39+n*.72);
            auto Piece=[&](FVector Offset,FVector Size,FLinearColor C,bool Round=true){
                auto* M=Part(T,P+Offset,Size,C,Round);M->ComponentTags.Add(TEXT("LiveChip"));return M;
            };
            Piece({0,0,0},{4.82,4.82,.62},Color);Piece({0,0,.30},{4.7,4.7,.08},Color);
            for(int j=0;j<8;j++){
                const double Angle=j*45.+n*11.,A=FMath::DegreesToRadians(Angle);
                Piece({2.095*cos(A),2.095*sin(A),0},{.62,.65,.69},Value<5?FLinearColor(.02,.12,.5):j%2?Ivory:Gold,false)->SetRelativeRotation(FRotator(0,Angle,0));
            }
            if(n+1<Pair.Value.Num())continue;
            Piece({0,0,.35},{3.45,3.45,.035},Gold);Piece({0,0,.375},{3.24,3.24,.03},Ink);Piece({0,0,.4},{2.96,2.96,.03},Ivory);
            const FString Text=FString::Printf(TEXT("$%.0f"),Value);
            auto* Face=Stamp(T,P+FVector(0,0,.44),*Text,Value>=100?.91f:1.14f,FColor(28,10,42));
            Face->ComponentTags.Add(TEXT("LiveChip"));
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
    Shape({0,0,-55},{300,88,70},Onyx);
    const double BackY[]={632,780,700,880}, Ceil[]={336,540,440,380};
    const double B=BackY[Index], C=Ceil[Index], Mid=(B-300)*.5, Span=B+300;
    Shape({0,B,(C-94)*.5},{1720,22,C+94},F.Wall);
    Shape({0,Mid,C},{1800,Span,10},F.Wall);
    for(int s:{-1,1}){
        Shape(FVector(720*s,Mid,(C-94)*.5),{20,Span,C+94},F.Wall);
        Glow(FVector(258*s,259,Index==1?260:143),F.Light);
        for(int k=0;k<4;k++) Shape(FVector(s*(160+18*k),100,-89),{2,1250,1},F.Trim);
    }
    Glow({0,465,Index==1?300:160},F.Light);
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
        const auto Fin=Interiors::Finish(n%int(Interiors::FinishCount));
        // Real scanned surfaces where a finish is wood or fabric: panelling, seats, carpet.
        UMaterialInterface* Scan=Fin==Interiors::Brass?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass"))
            :Fin==Interiors::Walnut?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"))
            :(Fin==Interiors::Wine||Fin==Interiors::Violet||Fin==Interiors::Jade)?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail")):nullptr;
        if(Scan) Batch->SetMaterial(0,Scan);
        else if(Base) if(auto* Mat=Batch->CreateDynamicMaterialInstance(0,Base))
            Mat->SetVectorParameterValue(TEXT("Color"),Palette[n%int(Interiors::FinishCount)]);
        Batch->AddInstances(Batches[n],false,false,false);
        Batch->RegisterComponent();
    }
    // Keep the foreground neutral so players can read the dice and chips.
    if(Index==0) Glow({0,475,52},FLinearColor(.04,.18,.42));
    if(Index==1) Glow({0,393,116},FLinearColor(1,.54,.42));
    if(Index==2) Glow({0,534,115},FLinearColor(.39,.55,1));
    if(Index==3) Glow({0,388,51},FLinearColor(.04,1,.6));
    if(Index==3){ // layered marquee and stepped coves
        for(int k=0;k<7;k++){
            Shape(FVector(0,510-k*58,177+k*18),{1280,38,14},Onyx);
            Shape(FVector(0,490-k*58,177+k*18),{1280,3,5},k%2?FLinearColor(.57,.27,.054):F.Light);
        }
    }else if(Index==0){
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
        if(Index==0) for(int k=0;k<9;k++) Shape(FVector(0,611,166+k*12),{1250,9,5},F.Trim);
    }
    const FLinearColor Motif[]={{.62,.08,.04},{.72,.5,.18},{.55,.12,.1},{.08,.28,.16}};
    if(Index==0){
        for(int x=-7;x<=7;x++) for(int y=-4;y<=3;y++){
            if(FMath::Abs(x)<3 && y>-1 && y<2) continue;
            Shape(FVector(x*52.f,-30.f+y*48.f,-89.55f),{18,18,.28},(x+y)%2?Motif[0]:F.Trim);
        }
    }else if(Index==1){
        for(int k=0;k<7;k++) Shape(FVector(0,330,-89.6+k*.04),FVector(780-k*104,780-k*104,.3),k%2?F.Trim:Motif[1],true);
    }else if(Index==2){
        for(int x=-9;x<=9;x++) for(int y=-3;y<=12;y++)
            if((x+y)%2) Shape(FVector(x*80.f,y*80.f,-89.6f),{80,80,.3},FLinearColor(.64,.6,.5));
    }else{
        for(int x=-6;x<=6;x++) Shape(FVector(x*104.f,300,-89.6f),{9,1100,.3},x%2?F.Light:F.Trim);
    }
    Shape({0,-170,-89.4},{220,70,.3},F.Trim);
    Shape({0,-170,-89.2},{160,36,.25},Motif[Index]);
    Aquarium::Populate(Index==0?T:nullptr);
}
void TickLife(float Dt){
    Aquarium::Tick(Dt);
}
}
