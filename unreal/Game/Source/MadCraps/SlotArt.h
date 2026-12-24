#pragma once
#include "Engine/Texture2D.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Slots.h"
namespace SlotArt {
// One shared, hand-drawn atlas. Coordinates are in hundredths of a ticket.
inline UMaterialInstanceDynamic* Print(AActor* Owner){
    constexpr int D=160;
    auto* Tex=UTexture2D::CreateTransient(D*3,D*3,PF_B8G8R8A8);
    Tex->SRGB=true; Tex->Filter=TF_Bilinear;
    auto& Bulk=Tex->GetPlatformData()->Mips[0].BulkData;
    auto* Pixels=static_cast<FColor*>(Bulk.Lock(LOCK_READ_WRITE));
    for(int s=0;s<9;s++)for(int j=0;j<D;j++)for(int i=0;i<D;i++){
        double x=100-(i+.5)*100/D,y=(j+.5)*100/D;
        constexpr int Ink=0x321831,Gold=0xffbc24,Leaf=0x079352,White=0xfff6d9;
        int c=0xffefce;
        auto Oval=[&](double a,double b,double w,double h,int fill,double tilt=0.){
            if(FMath::Square((x-a)/w)+FMath::Square((y-b-tilt*(x-a))/h)<=1)c=fill;
        };
        auto Line=[&](double a,double b,double u,double v,double r,int fill){
            double dx=u-a,dy=v-b,t=FMath::Clamp(((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy),0.,1.);
            Oval(a+t*dx,b+t*dy,r,r,fill);
        };
        auto Shine=[&](double a,double b){Oval(a,b,5,3,White,-.55);Oval(a+7,b-4,2,2,White);};
        auto Stem=[&](){Line(48,36,58,13,3,Ink);Oval(39,20,15,7,Ink,.4);Oval(39,19,13,5,Leaf,.4);Line(31,16,44,21,1,0xc4ff69);};
        Oval(50,86,32,4,0xd5ac89);
        switch(s){
        case Slots::Wild:
            for(int k:{3,0}){
                int tint=k?Ink:Gold;
                for(int a:{18,50,82}){Line(a,a==50?17:32,25+.5*a,68,8+k,tint);Oval(a,a==50?17:32,7+k,7+k,tint);}
                Line(32,59,68,59,11+k,tint);Line(30,76,70,76,5+k,tint);
            }
            Oval(50,56,8,10,Ink);Oval(50,55,6,8,0xeb1745);Shine(48,52);break;
        case Slots::Seven:
            for(int k:{12,9,6}){int tint=k==12?Ink:k==9?Gold:0xe71331;
                Line(27,33,27,23,k,tint);Line(27,23,75,23,k,tint);Line(75,23,45,78,k,tint);Line(43,51,71,51,k-3,tint);}
            Line(30,19,66,19,1.5,White);break;
        case Slots::Bar:
            if(x>6&&x<94&&y>24&&y<76)c=Ink;
            if(x>9&&x<91&&y>27&&y<73)c=Gold;
            if(x>12&&x<88&&y>31&&y<69)c=Ink;
            for(int a:{21,65}){Line(a,38,a,62,2.6,White);Line(a,38,a+11,38,2.6,White);Line(a,50,a+11,50,2.6,White);Line(a+12,39,a+12,49,2.6,White);}
            Line(33,50,33,62,2.6,White);Line(21,62,33,62,2.6,White);Line(68,50,79,62,2.6,White);
            Line(41,62,49,38,2.6,White);Line(49,38,57,62,2.6,White);Line(44,54,55,54,2.6,White);break;
        case Slots::Bell:
            Oval(50,19,9,10,Ink);Oval(50,19,5,6,Gold);Oval(50,76,11,12,Ink);Oval(50,76,8,9,Gold);
            for(int k:{3,0}){int tint=k?Ink:Gold;Oval(50,49,24+k,28+k,tint);Line(24,67,76,67,7+k,tint);}
            Oval(64,49,6,17,0xd76c10,-.4);Line(25,65,74,65,2,White);Shine(39,33);break;
        case Slots::Cherry:
            Line(28,61,55,18,3,Ink);Line(55,18,70,65,3,Ink);Stem();
            for(int a:{31,68}){int b=a==31?60:68;Oval(a,b,21,20,Ink);Oval(a,b,18,17,0xac0031);Oval(a-2,b-4,15,12,0xfa1640);Shine(a-7,b-8);}break;
        case Slots::Scatter:{
            double d=FMath::Abs(x-50)+FMath::Abs(y-50);
            if(d<46)c=Ink;
            if(d<41)c=0x006eaa;
            if(d<35)c=0x27deff;
            if(d<34&&y<49)c=0xcaffff;
            Line(19,50,81,50,1.5,Ink);Line(50,15,35,50,1,White);Line(35,50,50,84,1,White);Line(65,50,50,84,1,White);break;}
        default:{
            bool lemon=s==Slots::Lemon,plum=s==Slots::Plum;
            double w=lemon?36:29,h=lemon?23:29,t=lemon?-.28:0.;
            Oval(50,56,w+3,h+3,Ink,t);Oval(50,56,w,h,plum?0x580e85:lemon?0xe09700:0xdc4604,t);
            Oval(47,51,w-4,h-5,plum?0xaf37cf:lemon?0xffeb16:0xff9212,t);Stem();Shine(34,45);
            if(plum)Line(53,32,64,55,2,0x79109b);
            break;}
        }
        double light=.99-.12*FMath::Square((x-50)/50)-.06*y/100;
        Pixels[(s/3*D+j)*3*D+s%3*D+i]=FColor((c>>16)*light,((c>>8)&255)*light,(c&255)*light);
    }
    Bulk.Unlock();Tex->UpdateResource();
    auto* Mat=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Suiting.M_Suiting")),Owner);
    if(Mat){Mat->SetTextureParameterValue(TEXT("Weave"),Tex);Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::White);}
    return Mat;
}
struct Window {
    TWeakObjectPtr<UProceduralMeshComponent> Face;
    TArray<FVector> P,N; TArray<int32> I; TArray<FVector2D> UV;
    void Make(AActor* Owner,FVector Center,UMaterialInterface* Mat){
        auto* Mesh=NewObject<UProceduralMeshComponent>(Owner);Face=Mesh;
        Mesh->SetupAttachment(Owner->GetRootComponent());Mesh->SetRelativeLocation(Center);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCastShadow(false);
        Mesh->ComponentTags.Add(TEXT("SlotBank"));Mesh->SetMaterial(0,Mat);Mesh->RegisterComponent();
    }
    void Tile(int sym,double x,double row,double pitch,double height){
        double a=FMath::Max(-1.5,row-.5),b=FMath::Min(1.5,row+.5),w=pitch*.48;
        int n=P.Num();
        for(int k=0;k<4;k++){
            double v=k<2?a:b,u=k==0||k==3?0.:1.;
            P.Add(FVector(x+(2*u-1)*w,0,-v*height));N.Add(FVector(0,-1,0));
            UV.Add(FVector2D((sym%3+.005+.99*u)/3,(sym/3+.005+.99*(v-row+.5))/3));
        }
        I.Append({n,n+1,n+2,n,n+2,n+3});
    }
    void Flush(){
        if(!Face.IsValid())return;
        if(!Face->GetNumSections())Face->CreateMeshSection(0,P,I,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        else Face->UpdateMeshSection(0,P,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>());
        P.Reset();I.Reset();N.Reset();UV.Reset();
    }
};
}
