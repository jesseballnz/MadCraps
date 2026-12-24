#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"

namespace Aquarium {
struct Swimmer {
    TWeakObjectPtr<UProceduralMeshComponent> Body, Tail;
    double Distance=0, Time=0;
};
static Swimmer School[12];
static int Count=0;

static UProceduralMeshComponent* Part(AActor* Owner,USceneComponent* Parent){
    auto* M=NewObject<UProceduralMeshComponent>(Owner);
    M->SetupAttachment(Parent);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetCanEverAffectNavigation(false);
    M->SetCastShadow(false);
    M->ComponentTags.Add(TEXT("PitRoom"));
    return M;
}

struct Surface {
    TArray<FVector> Points,Normals;
    TArray<int32> Indices;
    void Finish(UProceduralMeshComponent* M,int Section,FLinearColor Color){
        M->CreateMeshSection(Section,Points,Indices,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
            if(auto* Mat=M->CreateDynamicMaterialInstance(Section,Base)) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    }
    // Thin membranes need a lit face on either side.
    void Fin(FVector A,FVector B,FVector C){
        const FVector N=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        const int K=Points.Num();
        Points.Append({A,B,C,A,B,C});
        Normals.Append({N,N,N,-N,-N,-N});
        Indices.Append({K,K+2,K+1,K+3,K+4,K+5});
    }
    // Elliptical cross sections from caudal stalk to snout, with smooth normals.
    void Loft(const TArray<FVector>& Rings,FVector Offset){
        constexpr int Sides=16;
        const int Start=Points.Num();
        for(int R=0;R<Rings.Num();++R){
            const FVector D=Rings[FMath::Min(R+1,Rings.Num()-1)]-Rings[FMath::Max(0,R-1)];
            const FVector Q=Rings[R];
            for(int J=0;J<Sides;++J){
                const double A=2.*PI*J/Sides, C=FMath::Cos(A), S=FMath::Sin(A);
                Points.Add(Offset+FVector(Q.X,Q.Y*C,Q.Z*S));
                const FVector Along(D.X,D.Y*C,D.Z*S), Around(0,-Q.Y*S,Q.Z*C);
                Normals.Add(FVector::CrossProduct(Around,Along).GetSafeNormal());
                if(R==0) continue;
                const int I=Start+R*Sides+J, Next=Start+R*Sides+(J+1)%Sides;
                Indices.Append({I-Sides,I,Next, I-Sides,Next,Next-Sides});
            }
        }
    }
};

static void Model(AActor* Owner,Swimmer& Fish,FLinearColor Tint,double Scale){
    auto* Body=Part(Owner,Owner->GetRootComponent());
    Body->SetRelativeScale3D(FVector(Scale));
    Surface Skin,Fins,Eyes,Fluke;
    Skin.Loft({{-8,.04,.06},{-7,.55,1},{-5,.85,1.45},{-2,1.65,3},{1,2.15,3.75},
               {3.5,2,3.35},{6,1.5,2.45},{7.6,.85,1.35},{8.5,.04,.06}},FVector::ZeroVector);
    Skin.Finish(Body,0,Tint);
    Fins.Fin({-4,0,1.6},{-2.7,0,5.55},{2,0,3.25});
    Fins.Fin({-5,0,-1.1},{-4.6,0,-3.85},{-.5,0,-2.8});
    for(int Side:{-1,1}){
        Fins.Fin({3,1.85*Side,.2},{1,1.8*Side,-1.6},{-2,3.5*Side,-2.25});
        Eyes.Loft({{-.68,.02,.02},{-.45,.36,.49},{0,.47,.65},{.45,.36,.49},{.68,.02,.02}},FVector(5.5,1.45*Side,.8));
        // Two lobes share the centre seam; their roots overlap the stalk at the pivot.
        Fluke.Fin({.65,0,0},{0,0,1.*Side},{-5,0,3.9*Side});
        Fluke.Fin({.65,0,0},{-5,0,3.9*Side},{-3.1,0,0});
    }
    Fins.Finish(Body,1,Tint*.72f);
    Eyes.Finish(Body,2,FLinearColor(.006,.009,.015));
    Body->RegisterComponent();
    auto* Tail=Part(Owner,Body);
    Tail->SetRelativeLocation(FVector(-7,0,0));
    Fluke.Finish(Tail,0,Tint*.82f);
    Tail->RegisterComponent();
    Fish.Body=Body;
    Fish.Tail=Tail;
}

// Distance along two straight runs joined by tangent semicircles. Opposing
// traffic passes at different depths, well forward of the backing at Y=539.
static void Tick(float Dt){
    for(int I=0;I<Count;++I){
        auto& Fish=School[I];
        if(!Fish.Body.IsValid()) continue;
        const int Lane=I/4;
        const double Half=134.-Lane*7., Radius=10., Arc=PI*Radius, Lap=4*Half+2*Arc;
        const double Speed=10.+Lane*1.35;
        Fish.Time+=Dt;
        Fish.Distance=FMath::Fmod(Fish.Distance+Speed*Dt,Lap);
        // Bounded variation cannot accumulate into bunching or overtaking.
        const double Beat=.24*Fish.Time+I*2.37;
        double D=FMath::Fmod(Fish.Distance+Lap+8.*FMath::Sin(Beat),Lap);
        const double Sign=D<2*Half+Arc?1.:-1.;
        if(Sign<0) D-=2*Half+Arc;
        const double Angle=FMath::Max(0.,D-2*Half)/Radius;
        const double X=D<2*Half?D-Half:Half+Radius*FMath::Sin(Angle);
        const double Wave=.19*Fish.Time+1.71*I;
        const FVector P(Sign*X,518.-Sign*Radius*FMath::Cos(Angle),45.+29.*Lane+6.*FMath::Sin(Wave));
        const double Rate=Speed+1.92*FMath::Cos(Beat);
        const FVector V(Sign*Rate*FMath::Cos(Angle),Sign*Rate*FMath::Sin(Angle),1.14*FMath::Cos(Wave));
        Fish.Body->SetRelativeLocationAndRotation(P,V.Rotation());
        if(Fish.Tail.IsValid()) Fish.Tail->SetRelativeRotation(FRotator(0,13.*FMath::Sin(Fish.Time*(5.6+.17*(I%5))+I),0));
    }
}

static void Populate(AActor* Owner){
    Count=Owner?UE_ARRAY_COUNT(School):0;
    const FLinearColor Scales[]={{.95,.55,.12},{.86,.82,.74},{.2,.45,.72},{.92,.78,.2},{.95,.95,.9},{.7,.22,.12}};
    for(int I=0;I<Count;++I){
        auto& Fish=School[I];
        const int Lane=I/4;
        const double Lap=4.*(134.-Lane*7.)+2.*PI*10.;
        Fish.Distance=Lap*(.034+.25*(I%4)+.083*Lane);
        Fish.Time=0;
        Model(Owner,Fish,Scales[I%6],.79+.055*((I*3)%5));
    }
    Tick(0);
}
}
