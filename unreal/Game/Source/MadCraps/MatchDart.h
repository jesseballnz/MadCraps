#pragma once
#include "LoungeMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
namespace MatchDart {
// Positive local X points from the tip toward the thrower. Dimensions in cm.
inline UProceduralMeshComponent* Make(AActor* Owner,bool Red){
    Lounge::Surface Alloy,Grip,Plume,Stripe,Tip;
    Tip.Turn(FVector::ZeroVector,{{.006,0},{.096,.55},{.11,2.65},{.23,2.8}},20);
    Alloy.Turn(FVector::ZeroVector,{{.23,2.8},{.37,3.25},{.37,7.1},{.27,7.6},{.13,7.85}},24);
    for(int i=0;i<14;i++) Grip.Ring({0,0,3.41+i*.26},.369,.041);
    for(double z:{3.26,5.1,7.18}) Stripe.Ring({0,0,z},.378,.055);
    Grip.Turn(FVector::ZeroVector,{{.25,7.58},{.26,7.91},{.14,10.8},{.12,14.97},{.01,15.1}},16);
    Alloy.Ring({0,0,8},.235,.05);Alloy.Ring({0,0,10.82},.145,.046);
    for(int k=0;k<4;k++){
        const double A=PI*(.125+.5*k);
        auto Vane=[&](double u,double v,double Thickness){
            const double W=1.56*pow(FMath::Max(.001,sin(PI*u)),.58)*(.76+.45*u);
            const double R=.085+v*W*(1.-.045*pow(v,5)*FMath::Square(sin(u*PI*26))), Z=10.55+4.45*u+v*.5;
            const double B=A+.075*v*sin(u*PI)+Thickness/R;
            return FVector(R*cos(B),R*sin(B),Z);
        };
        for(int Side:{-1,1}){
            auto Patch=[&](Lounge::Surface& M,double Lo,double Hi,int Steps){
                M.Grid(Steps,5,[&](double a,double b){return Vane(Lo+(Hi-Lo)*(Side>0?a:1-a),b,Side*.016);});
            };
            Patch(Plume,0,.54,40);Patch(Stripe,.54,.62,3);Patch(Plume,.62,.83,16);Patch(Stripe,.83,.9,3);Patch(Plume,.9,1,4);
            for(int n=1;n<18;n++) Stripe.Grid(2,4,[&](double a,double b){return Vane(n*.05+(Side>0?a:1-a)*.004,b,Side*.023);});
        }
    }
    auto* Mesh=NewObject<UProceduralMeshComponent>(Owner);Mesh->SetupAttachment(Owner->GetRootComponent());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCanEverAffectNavigation(false);
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto Tint=[&](FLinearColor C){auto* D=UMaterialInstanceDynamic::Create(Base,Owner);D->SetVectorParameterValue(TEXT("Color"),C);return D;};
    auto Section=[&](int I,Lounge::Surface& S,UMaterialInterface* M){
        // Cyclic permutation preserves handedness and winds the point along X.
        auto Axis=[](FVector V){return FVector(V.Z,V.X,V.Y);};
        for(auto& V:S.Points)V=Axis(V);for(auto& N:S.Normals)N=Axis(N);
        Mesh->CreateMeshSection(I,S.Points,S.Tri,S.Normals,S.UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);Mesh->SetMaterial(I,M);
    };
    Section(0,Alloy,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass")));
    Section(1,Grip,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Gunmetal.M_Gunmetal")));
    Section(2,Plume,Tint(Red?FLinearColor(.65,.014,.025):FLinearColor(.015,.12,.54)));
    Section(3,Stripe,Tint(FLinearColor(.96,.88,.68)));
    Section(4,Tip,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_SatinSteel.M_SatinSteel")));
    Mesh->RegisterComponent();return Mesh;
}
inline void Pose(UProceduralMeshComponent* Mesh,FVector P,double T){
    Mesh->SetRelativeLocationAndRotation(P,FRotator(4.-9.*cos(T*PI),0,90*T));
}
}
