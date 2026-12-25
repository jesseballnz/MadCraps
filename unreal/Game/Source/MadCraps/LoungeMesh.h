#pragma once
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
// One section per surface, not one component per seam or footrest. Local units: cm.
namespace Lounge {
struct Surface {
    TArray<FVector> Points,Normals;
    TArray<FVector2D> UV;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tri;
    template<class F> void Grid(int U,int V,F Pos){
        int Base=Points.Num();
        for(int j=0;j<=V;j++) for(int i=0;i<=U;i++){
            double a=double(i)/U,b=double(j)/V;
            FVector X=(Pos(a+.0001,b)-Pos(a-.0001,b)).GetSafeNormal();
            FVector Y=Pos(a,b+.0001)-Pos(a,b-.0001);
            Points.Add(Pos(a,b)); Normals.Add((X^Y).GetSafeNormal());
            UV.Emplace(a,1-b); Tangents.Emplace(X,false);
            if(i&&j){int d=Base+j*(U+1)+i,c=d-1,h=d-U-1,l=h-1; Tri.Append({l,c,h,h,c,d});}
        }
    }
    void Turn(FVector P,std::initializer_list<FVector2D> Profile,int Sides=32){
        TArray<FVector2D> Path; for(auto Q:Profile)Path.Add(Q);
        Grid(Sides,Path.Num()-1,[&](double u,double v){
            double f=v*(Path.Num()-1);int i=FMath::Clamp(int(f),0,Path.Num()-2);
            auto Q=Path[i]+(Path[i+1]-Path[i])*(f-i);
            return P+FVector(Q.X*cos(u*2*PI),Q.X*sin(u*2*PI),Q.Y);
        });
    }
    void Ring(FVector P,double R,double r){
        Grid(36,8,[&](double u,double v){ double w=R+r*cos(2*PI*v);return P+FVector(w*cos(2*PI*u),w*sin(2*PI*u),r*sin(2*PI*v)); });
    }
    // Rounded upholstery, optionally curved around the customer's back.
    void Pad(FVector P,FVector Radius,double Curve=0,double Lean=0,double Power=.42){
        auto Q=[&](double x){return FMath::Sign(x)*pow(FMath::Abs(x),Power);};
        Grid(24,12,[&](double u,double v){double a=2*PI*u,t=(v-.5)*3.14158;
            double y=Q(sin(a)*cos(t)),z=Q(sin(t));
            return P+FVector(Radius.X*Q(cos(a)*cos(t))-Curve*y*y+Lean*z,Radius.Y*y,Radius.Z*z);
        });
    }
    void Attach(AActor* Owner,FVector Origin,UMaterialInterface* Mat){
        if(!Mat||Points.IsEmpty())return;
        auto* Mesh=NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Owner->GetRootComponent()); Mesh->SetRelativeLocation(Origin);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCanEverAffectNavigation(false);
        Mesh->CreateMeshSection(0,Points,Tri,Normals,UV,TArray<FColor>(),Tangents,false);
        Mesh->SetMaterial(0,Mat);Mesh->RegisterComponent();
    }
};
inline void Stool(FVector P,Surface& Hide,Surface& Metal,Surface& Dark){
    Dark.Turn(P,{{.01,0},{20,0},{21,1},{20,2},{12,4},{6,6},{4,10},{3.8,65},{14,67},{.01,67}});
    Metal.Ring(P+FVector(0,0,2),19.5,.65); Metal.Ring(P+FVector(0,0,29),17,1.25);
    for(int i:{-1,1})Metal.Pad(P+FVector(0,i*9.,29),{1.1,8,1.1});
    Metal.Turn(P,{{4,6},{5,7},{4.6,12},{4,13},{4,60},{5,61},{6,64},{17,66},{18,68},{.01,68}});
    Hide.Turn(P,{{.01,67},{16,67},{20,68},{21,70},{21,74},{19,76},{14,76.6},{.01,76.3}});
    Metal.Ring(P+FVector(0,0,74),20.95,.42);
    for(int s:{-1,1}) Dark.Pad(P+FVector(15,13.*s,79),{1.7,1.6,14},0,2);
    Hide.Pad(P+FVector(21,0,96),{4.8,22,12},10,1.8);
    Metal.Pad(P+FVector(21,0,96),{4.94,22.15,.54},10);
}
}
