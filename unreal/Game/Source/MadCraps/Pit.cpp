#include "Pit.h"
#include "CrapsTableActor.h"
#include "CrapsTableManager.h"
#include "DiceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
        {Z::Place4,-85,42,32,26,TEXT("4"),TEXT("9 : 5")},
        {Z::Place5,-51,42,32,26,TEXT("5"),TEXT("7 : 5")},
        {Z::Place6,-17,42,32,26,TEXT("SIX"),TEXT("7 : 6")},
        {Z::Place8,17,42,32,26,TEXT("8"),TEXT("7 : 6")},
        {Z::Place9,51,42,32,26,TEXT("NINE"),TEXT("7 : 5")},
        {Z::Place10,85,42,32,26,TEXT("10"),TEXT("9 : 5")},
        {Z::HardWay4,-87,12,32,24,TEXT("2 + 2"),TEXT("7 : 1")},
        {Z::HardWay6,-53,12,32,24,TEXT("3 + 3"),TEXT("9 : 1")},
        {Z::HardWay8,53,12,32,24,TEXT("4 + 4"),TEXT("9 : 1")},
        {Z::HardWay10,87,12,32,24,TEXT("5 + 5"),TEXT("7 : 1")}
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
void Build(ACrapsTableActor* T)
{
    if(!T) return;
    const FLinearColor Wood(.14,.041,.016),Leather(.026,.012,.009),Gold(.76,.43,.12),Felt(.008,.123,.087);
    Part(T,{0,0,-14},{236,146,24},Wood);
    Part(T,{0,0,-1},{222,132,2},Felt);
    for(int Side:{-1,1}){
        Part(T,FVector(Side*114,0,3),{9,146,13},Leather);
        Part(T,FVector(Side*110,0,10),{1,144,1},Gold);
        Part(T,FVector(0,Side*69,2),{220,8,10},Wood);
        Part(T,FVector(0,Side*66,7),{220,1,1},Gold);
        Part(T,FVector(0,Side*71,8),{218,5,3},Leather);
    }
    for(const auto& S:Layout()){
        const FLinearColor Ink=S.Zone==Z::PassLine?Gold:FLinearColor(.53,.59,.38);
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
            const FVector P(Slot.X+Slot.W*.5-5,Slot.Y,.55+n*1.1);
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
