#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"

namespace Aquarium {
struct Swimmer {
    TWeakObjectPtr<UProceduralMeshComponent> Body, Tail;
    double Distance=0, Time=0; int Lane=0; FVector Off=FVector::ZeroVector;
};
static Swimmer School[24];
static int Count=0;
static constexpr double TankFloor=150.;   // fish swim above the slot cabinets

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

struct Kind { FLinearColor Body, Band; double W,H,Dorsal,Anal; int Spines; bool Stripes; double Size; };
static const Kind Kinds[6]={
    {{.95,.32,.04},{.97,.97,.94},1,1,1,.9,0,true,.8},        // clownfish
    {{.88,.84,.5},{.1,.1,.12},.55,1.9,2.6,2.4,0,true,1.0},   // angelfish
    {{.05,.25,.9},{.02,.02,.08},.6,1.6,1.1,1.0,0,false,1.0}, // blue tang
    {{.72,.1,.08},{.96,.94,.9},1,1.15,.6,.6,9,true,1.15},    // lionfish
    {{.96,.95,.9},{.02,.02,.03},.55,1.8,3.2,1.3,0,true,1.0}, // moorish idol
    {{.02,.5,.62},{.95,.45,.05},1,.8,1.2,1.1,0,true,.95}};   // mandarin fish
static const double Hull[9][3]={{-8,.04,.06},{-7,.55,1},{-5,.85,1.45},{-2,1.65,3},{1,2.15,3.75},{3.5,2,3.35},{6,1.5,2.45},{7.6,.85,1.35},{8.5,.04,.06}};
static FVector HullAt(double X,double W,double H){
    for(int i=0;i<8;i++) if(X>=Hull[i][0]&&X<=Hull[i+1][0]){
        const double T=(X-Hull[i][0])/(Hull[i+1][0]-Hull[i][0]);
        return FVector(X,W*FMath::Lerp(Hull[i][1],Hull[i+1][1],T),H*FMath::Lerp(Hull[i][2],Hull[i+1][2],T));
    }
    return FVector(X,.05,.05);
}
static void Model(AActor* Owner,Swimmer& Fish,int Species,double Jitter){
    const Kind& K=Kinds[Species%6];
    auto* Body=Part(Owner,Owner->GetRootComponent());
    Body->SetRelativeScale3D(FVector(K.Size*Jitter));
    Surface Skin,Fins,Eyes,Fluke,Bands;
    TArray<FVector> Rings; for(int i=0;i<9;i++) Rings.Add(FVector(Hull[i][0],Hull[i][1]*K.W,Hull[i][2]*K.H));
    Skin.Loft(Rings,FVector::ZeroVector);
    Skin.Finish(Body,0,K.Body);
    if(K.Stripes){
        const double Starts[]={-2.6,2.2}; const double Wd=Species==1||Species==4?1.0:.9;
        for(int B=0;B<2;B++){
            TArray<FVector> R; for(int j=0;j<4;j++){ FVector Q=HullAt(Starts[B]+j*Wd/3.,K.W,K.H); Q.Y*=1.04; Q.Z*=1.04; R.Add(Q); }
            Bands.Loft(R,FVector::ZeroVector);
        }
        if(Species==3||Species==5) for(int B=0;B<3;B++){   // lionfish and mandarin: extra stripes
            TArray<FVector> R; for(int j=0;j<4;j++){ FVector Q=HullAt(-5.+B*3.2+j*.4,K.W,K.H); Q.Y*=1.04; Q.Z*=1.04; R.Add(Q); }
            Bands.Loft(R,FVector::ZeroVector);
        }
        Bands.Finish(Body,3,K.Band);
    }
    const double Top=3.75*K.H;
    Fins.Fin({-4,0,1.6*K.H},{-2.7,0,Top+1.8*K.Dorsal},{2,0,Top*.85});
    if(Species==4) Fins.Fin({-2.7,0,Top+1.8*K.Dorsal},{-7.5,0,Top+5.5},{-1.5,0,Top*.9});   // trailing banner
    Fins.Fin({-5,0,-1.1*K.H},{-4.6,0,-Top*.9-1.2*K.Anal},{-.5,0,-Top*.7});
    for(int J=0;J<K.Spines;J++){   // lionfish plumes
        const double X=-4.5+J*.95;
        Fins.Fin({X,0,Top*.8},{X-2.4,0,Top+6.5+(J%3)},{X+.6,0,Top*.9});
        Fins.Fin({X,K.W*2.,0},{X-3.2,K.W*7.5,-1.5+(J%3)},{X+.7,K.W*2.,-.4});
        Fins.Fin({X,-K.W*2.,0},{X-3.2,-K.W*7.5,-1.5+(J%3)},{X+.7,-K.W*2.,-.4});
    }
    for(int Side:{-1,1}){
        Fins.Fin({3,1.85*Side*K.W,.2},{1,1.8*Side*K.W,-1.6},{-2,3.5*Side*K.W,-2.25});
        Eyes.Loft({{-.68,.02,.02},{-.45,.36,.49},{0,.47,.65},{.45,.36,.49},{.68,.02,.02}},FVector(5.5,1.45*Side*K.W,.8*K.H));
        Fluke.Fin({.65,0,0},{0,0,1.*Side},{-5,0,3.9*Side*FMath::Max(1.,K.H*.8)});
        Fluke.Fin({.65,0,0},{-5,0,3.9*Side*FMath::Max(1.,K.H*.8)},{-3.1,0,0});
    }
    Fins.Finish(Body,1,K.Body*.8f+K.Band*.2f);
    Eyes.Finish(Body,2,FLinearColor(.006,.009,.015));
    Body->RegisterComponent();
    auto* Tail=Part(Owner,Body);
    Tail->SetRelativeLocation(FVector(-7,0,0));
    Fluke.Finish(Tail,0,Species==2?FLinearColor(.95,.8,.05):K.Body*.85f);
    Tail->RegisterComponent();
    Fish.Body=Body;
    Fish.Tail=Tail;
}

// Distance along two straight runs joined by tangent semicircles. Opposing
// traffic passes at different depths, well forward of the backing at Y=539.
static void Tick(float Dt){
    for(int I=0;I<24;++I){
        auto& Fish=School[I];
        if(!Fish.Body.IsValid()) continue;
        if(I<12&&I>=Count) continue;
        const int Lane=Fish.Lane;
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
        const FVector P(Sign*X,518.-Sign*Radius*FMath::Cos(Angle),TankFloor+48.*Lane+7.*FMath::Sin(Wave));
        const double Rate=Speed+1.92*FMath::Cos(Beat);
        const FVector V(Sign*Rate*FMath::Cos(Angle),Sign*Rate*FMath::Sin(Angle),1.14*FMath::Cos(Wave));
        Fish.Body->SetRelativeLocationAndRotation(P+Fish.Off,V.Rotation());
        if(Fish.Tail.IsValid()) Fish.Tail->SetRelativeRotation(FRotator(0,13.*FMath::Sin(Fish.Time*(5.6+.17*(I%5))+I),0));
    }
}

static void Fill(AActor* Owner,int First,const FVector& Off){
    for(int J=0;J<12;++J){
        auto& Fish=School[First+J];
        Fish.Lane=J/4; Fish.Off=Off;
        const double Lap=4.*(134.-Fish.Lane*7.)+2.*PI*10.;
        Fish.Distance=Lap*(.034+.25*(J%4)+.083*Fish.Lane);
        Fish.Time=0;
        Model(Owner,Fish,J%6,.9+.055*((J*3)%5));
    }
}
static void Populate(AActor* Owner){
    Count=Owner?12:0;
    if(Owner) Fill(Owner,0,FVector::ZeroVector);
    Tick(0);
}
// Second school for the sports-bar tank; made once, kept across venue rebuilds.
static void PopulateBar(AActor* Owner,const FVector& Off){
    if(!Owner||School[12].Body.IsValid()) return;
    Fill(Owner,12,Off);
    Tick(0);
}
}
