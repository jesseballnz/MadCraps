#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
// Casino die: flat faces, rounded edges, circular flat-bottom pips.
// Opposite faces sum to 7. +Z is 1 at rest, matching ADiceActor::SnapToFaces.
namespace Vegas {
inline void Attach(AActor* Die){
    if(!Die) return;
    const FVector FaceN[6]={FVector(0,0,1),FVector(0,-1,0),FVector(-1,0,0),FVector(1,0,0),FVector(0,1,0),FVector(0,0,-1)};
    const int Masks[6]={16,257,273,325,341,365};
    const FVector Half(4.56f,4.33f,4.48f);
    const float Bevel=0.52f;
    auto Axes=[&](FVector N, FVector& U, FVector& V){
        U=(FMath::Abs(N.Z)>0.5f?FVector(1,0,0):FVector(0,0,1)).GetSafeNormal();
        U=(U-N*FVector::DotProduct(U,N)).GetSafeNormal();
        V=FVector::CrossProduct(N,U);
    };
    TArray<FVector> Verts, Normals; TArray<int32> Tris; TArray<FVector2D> UV; TArray<FColor> Color; TArray<FProcMeshTangent> Tangents;
    auto Push=[&](TArray<FVector>& P,TArray<FVector>& N,TArray<FVector2D>& Q,TArray<FColor>& C,TArray<FProcMeshTangent>& T,FVector Point,FVector Normal,FColor Tint){
        P.Add(Point); N.Add(Normal); Q.Add(FVector2D(.5f,.5f)); C.Add(Tint); T.Add(FProcMeshTangent(FVector(1,0,0),false));
        return P.Num()-1;
    };
    auto Face=[&](TArray<int32>& Out,const TArray<FVector>& P,int A,int B,int C,FVector Expect){
        const FVector Cr=FVector::CrossProduct(P[B]-P[A],P[C]-P[A]);
        if(FVector::DotProduct(Cr,Expect)<0) Out.Append({A,C,B}); else Out.Append({A,B,C});
    };
    const FColor Resin(176,6,12,148);
    for(int Axis=0; Axis<3; ++Axis) for(int Sign:{-1,1}){
        const int A1=(Axis+1)%3, A2=(Axis+2)%3;
        FVector N=FVector::ZeroVector; N[Axis]=float(Sign);
        FVector U=FVector::ZeroVector; U[A1]=1;
        FVector V=FVector::ZeroVector; V[A2]=1;
        const float Hu=Half[A1]-Bevel, Hv=Half[A2]-Bevel;
        const FVector C=N*Half[Axis];
        const int I0=Push(Verts,Normals,UV,Color,Tangents,C-U*Hu-V*Hv,N,Resin);
        const int I1=Push(Verts,Normals,UV,Color,Tangents,C+U*Hu-V*Hv,N,Resin);
        const int I2=Push(Verts,Normals,UV,Color,Tangents,C+U*Hu+V*Hv,N,Resin);
        const int I3=Push(Verts,Normals,UV,Color,Tangents,C-U*Hu+V*Hv,N,Resin);
        Face(Tris,Verts,I0,I1,I2,N); Face(Tris,Verts,I0,I2,I3,N);
    }
    constexpr int Seg=10;
    for(int Axis=0; Axis<3; ++Axis){
        const int A1=(Axis+1)%3, A2=(Axis+2)%3;
        for(int S1:{-1,1}) for(int S2:{-1,1}){
            int Id[Seg+1][2];
            for(int S=0; S<=Seg; ++S){
                const float T=S/float(Seg)*HALF_PI;
                FVector Radial=FVector::ZeroVector;
                Radial[A1]=S1*FMath::Cos(T); Radial[A2]=S2*FMath::Sin(T);
                for(int End=0; End<2; ++End){
                    FVector Center=FVector::ZeroVector;
                    Center[A1]=S1*(Half[A1]-Bevel); Center[A2]=S2*(Half[A2]-Bevel);
                    Center[Axis]=(End?1.f:-1.f)*(Half[Axis]-Bevel);
                    Id[S][End]=Push(Verts,Normals,UV,Color,Tangents,Center+Radial*Bevel,Radial,Resin);
                }
            }
            for(int S=0; S<Seg; ++S){
                Face(Tris,Verts,Id[S][0],Id[S][1],Id[S+1][1],Normals[Id[S][0]]);
                Face(Tris,Verts,Id[S][0],Id[S+1][1],Id[S+1][0],Normals[Id[S][0]]);
            }
        }
    }
    for(int Sx:{-1,1}) for(int Sy:{-1,1}) for(int Sz:{-1,1}){
        const FVector Center(Sx*(Half.X-Bevel),Sy*(Half.Y-Bevel),Sz*(Half.Z-Bevel));
        int Id[Seg+1][Seg+1];
        for(int I=0; I<=Seg; ++I) for(int J=0; J<=Seg; ++J){
            const float U=I/float(Seg)*HALF_PI, V=J/float(Seg)*HALF_PI;
            const FVector Radial(Sx*FMath::Sin(U)*FMath::Cos(V),Sy*FMath::Sin(U)*FMath::Sin(V),Sz*FMath::Cos(U));
            Id[I][J]=Push(Verts,Normals,UV,Color,Tangents,Center+Radial*Bevel,Radial,Resin);
        }
        for(int I=0; I<Seg; ++I) for(int J=0; J<Seg; ++J){
            Face(Tris,Verts,Id[I][J],Id[I+1][J],Id[I+1][J+1],Normals[Id[I][J]]);
            Face(Tris,Verts,Id[I][J],Id[I+1][J+1],Id[I][J+1],Normals[Id[I][J]]);
        }
    }
    auto* Mesh=NewObject<UProceduralMeshComponent>(Die);
    Mesh->SetupAttachment(Die->GetRootComponent());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->SetTranslucentSortPriority(2);
    Mesh->SetVisibleInRayTracing(true);
    Mesh->bAffectDynamicIndirectLighting=true;
    Mesh->bAffectDistanceFieldLighting=true;
    Mesh->CreateMeshSection(0,Verts,Tris,Normals,UV,Color,Tangents,false);
    if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_VegasDie.M_VegasDie"))) Mesh->SetMaterial(0,Mat);
    Mesh->RegisterComponent();
    auto* PaintMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_PipPaint.M_PipPaint"));
    auto* Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    int Spots=0;
    for(int FaceId=0; FaceId<6 && Cylinder; ++FaceId){
        FVector U,V; Axes(FaceN[FaceId],U,V);
        const float Hn=FMath::Abs(FVector::DotProduct(FaceN[FaceId],Half));
        for(int Pip=0; Pip<9; ++Pip) if(Masks[FaceId]&(1<<Pip)){
            const FVector Spot=U*((Pip%3-1)*2.05f)+V*((Pip/3-1)*2.05f);
            auto* Disc=NewObject<UStaticMeshComponent>(Die);
            Disc->SetupAttachment(Die->GetRootComponent());
            Disc->SetStaticMesh(Cylinder);
            Disc->SetRelativeLocation(FaceN[FaceId]*(Hn+0.04f)+Spot);
            Disc->SetRelativeRotation(FRotationMatrix::MakeFromZ(FaceN[FaceId]).Rotator());
            Disc->SetRelativeScale3D(FVector(0.74f/50.f,0.74f/50.f,0.05f/100.f));
            Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Disc->SetCastShadow(false);
            if(PaintMat) Disc->SetMaterial(0,PaintMat);
            else if(Basic) if(auto* White=Disc->CreateDynamicMaterialInstance(0,Basic))
                White->SetVectorParameterValue(TEXT("Color"),FLinearColor(0.97f,0.95f,0.91f));
            Disc->RegisterComponent();
            ++Spots;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("PIP_PAINT spots=%d paint=%d"),Spots,PaintMat!=nullptr);
}
}
