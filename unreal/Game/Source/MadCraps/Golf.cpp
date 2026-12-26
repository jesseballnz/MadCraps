#include "Golf.h"
#include "GolfCore.h"
#include "SportsBar.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "MaterialEditingLibrary.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "ImageCore.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "ShaderCompiler.h"
#include "Engine/Canvas.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Actor.h"
#include <cmath>

namespace Golf {
namespace {
const FVector Bar0(0,-1500,0);
const FVector Course0(220000,-280000,0);   // metres become centimetres; far from the casino
const float BayX=470.f;
AActor* Owner=nullptr;
UMaterial* Lit=nullptr;          // unlit texture * vertex light
UMaterial* Masked=nullptr;
UMaterialInterface* WhiteLit=nullptr;
UMaterialInterface* FairM=nullptr,*RoughM=nullptr,*SandM=nullptr,*WaterM=nullptr,*BarkM=nullptr,*LeafM=nullptr,*PlainM=nullptr,*BallM=nullptr;
UTexture2D* WhiteTex=nullptr;
UTextureRenderTarget2D* ScreenRT=nullptr;
TWeakObjectPtr<USceneCaptureComponent2D> Capture;
TWeakObjectPtr<UTextRenderComponent> THole,TClub,TResult,TCalla,TPing;
TWeakObjectPtr<UProceduralMeshComponent> AimMesh,TrailMesh,FlagMesh;
TWeakObjectPtr<UStaticMeshComponent> PinStick;
TArray<TWeakObjectPtr<UPrimitiveComponent>> CourseParts;
TArray<TWeakObjectPtr<UProceduralMeshComponent>> ShelfBalls;
TArray<TWeakObjectPtr<UStaticMeshComponent>> Rack;
TArray<FVector> RackHome;
TWeakObjectPtr<UInstancedStaticMeshComponent> Trunks,Leaves;
GolfCore::Course Course;
bool bCourse=false,bActive=false,bBayView=true,bRound=false,bFlightShot=false,bGreenShot=false,bBayShot=false,bTeeShot=false;
int HoleI=0,ClubIdx=0,SetIdx=0,BallIdx=0,Strokes=0;
const int Holes[3]={7,8,18};
double AimAng=0,Meter=0.8,Clock=0,HoleWait=0,AirTime=0;
FString HoleLine,ClubLine,ResultLine;
enum class Frame { None,Bay,Tee,Chase,Green };
Frame ReviewFrame=Frame::None;
const bool bReview=FParse::Param(FCommandLine::Get(),TEXT("GolfReview"));

FVector W(const GolfCore::V3& P){ return Course0+FVector(P.s*100.0,P.f*100.0,P.z*100.0); }
FVector W(double f,double s,double z){ return Course0+FVector(s*100.0,f*100.0,z*100.0); }

void Quiet(UPrimitiveComponent* M,bool bRoom){
    if(!M) return;
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetCanEverAffectNavigation(false);
    if(bRoom) return;
    M->SetCastShadow(false);
    M->SetAffectDynamicIndirectLighting(false);
    M->SetAffectIndirectLightingWhileHidden(false);
    M->SetVisibleInRayTracing(false);
    M->SetEmissiveLightSource(false);
}
UStaticMeshComponent* Box(FVector Local,FVector Size,UMaterialInterface* Mat,FLinearColor Color=FLinearColor::White,bool Round=false){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(Bar0+Local); M->SetRelativeScale3D(Size/100.f);
    M->SetCastShadow(true);
    if(Mat) M->SetMaterial(0,Mat);
    if(auto* D=M->CreateDynamicMaterialInstance(0,Mat?Mat:LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))){
        D->SetVectorParameterValue(TEXT("Color"),Color);
        D->SetScalarParameterValue(TEXT("Roughness"),0.55f);
        D->SetScalarParameterValue(TEXT("Metallic"),0.f);
    }
    Quiet(M,true); M->RegisterComponent(); return M;
}
UTextRenderComponent* Ink(FVector Local,const FString& T,float Size,FColor C,FRotator R=FRotator(0,90,0)){
    auto* L=NewObject<UTextRenderComponent>(Owner);
    L->SetupAttachment(Owner->GetRootComponent());
    L->SetRelativeLocation(Bar0+Local); L->SetRelativeRotation(R);
    L->SetHorizontalAlignment(EHTA_Center); L->SetVerticalAlignment(EVRTA_TextCenter);
    L->SetTextRenderColor(C); L->SetWorldSize(Size); L->SetText(FText::FromString(T));
    L->SetCastShadow(false); L->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    L->RegisterComponent(); return L;
}
UTexture2D* TexFrom(const uint8* Bgra,int W,int H,bool bSRGB){
    UTexture2D* T=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
    if(!T) return nullptr;
    T->SRGB=bSRGB; T->AddressX=TA_Wrap; T->AddressY=TA_Wrap; T->Filter=TF_Trilinear; T->NeverStream=true;
    void* D=T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(D,Bgra,size_t(W)*H*4);
    T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); return T;
}
UTexture2D* LoadTex(const TCHAR* Path,bool bSRGB){
    TArray<uint8> File;
    if(!FFileHelper::LoadFileToArray(File,*(FPaths::ProjectContentDir()/TEXT("Golf")/Path))){ UE_LOG(LogTemp,Warning,TEXT("Golf texture missing %s"),Path); return nullptr; }
    IImageWrapperModule& Mod=FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    const bool bPng=FString(Path).EndsWith(TEXT(".png"));
    TSharedPtr<IImageWrapper> Wrp=Mod.CreateImageWrapper(bPng?EImageFormat::PNG:EImageFormat::JPEG);
    if(!Wrp.IsValid()||!Wrp->SetCompressed(File.GetData(),File.Num())) return nullptr;
    FImage Img,Out;
    if(!Wrp->GetRawImage(Img)) return nullptr;
    Img.CopyTo(Out,ERawImageFormat::BGRA8,bSRGB?EGammaSpace::sRGB:EGammaSpace::Linear);
    if(Out.RawData.Num()<int64(Out.SizeX)*Out.SizeY*4) return nullptr;
    return TexFrom(Out.RawData.GetData(),Out.SizeX,Out.SizeY,bSRGB);
}
UTexture2D* WaterTex(){
    const int N=512; TArray<uint8> Px; Px.SetNumUninitialized(N*N*4);
    for(int y=0;y<N;y++) for(int x=0;x<N;x++){
        const float n=sinf(x*0.075f)+sinf(y*0.11f+x*0.03f)+0.6f*sinf((x+y)*0.021f);
        const float c=FMath::Clamp(0.5f+0.28f*n,0.f,1.f);
        const int i=(y*N+x)*4;
        Px[i]=uint8(52+c*70); Px[i+1]=uint8(78+c*90); Px[i+2]=uint8(18+c*30); Px[i+3]=255; // B,G,R
    }
    return TexFrom(Px.GetData(),N,N,true);
}
UMaterial* MakeMat(bool bMask){
#if WITH_EDITOR
    if(!FModuleManager::Get().LoadModule(TEXT("MaterialEditor"))){ UE_LOG(LogTemp,Warning,TEXT("Golf material editor missing")); return nullptr; }
    UMaterial* M=NewObject<UMaterial>(GetTransientPackage(),NAME_None,RF_Transient);
    M->SetShadingModel(MSM_Unlit); M->TwoSided=true; M->BlendMode=bMask?BLEND_Masked:BLEND_Opaque;
    if(bMask) M->OpacityMaskClipValue=0.45f;
    auto* Tex=Cast<UMaterialExpressionTextureSampleParameter2D>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionTextureSampleParameter2D::StaticClass(),-600,0));
    auto* Use=Cast<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionScalarParameter::StaticClass(),-600,280));
    auto* Gain=Cast<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionScalarParameter::StaticClass(),-600,420));
    auto* VC=Cast<UMaterialExpressionVertexColor>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionVertexColor::StaticClass(),-600,160));
    auto* Lerp=Cast<UMaterialExpressionLinearInterpolate>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionLinearInterpolate::StaticClass(),-280,160));
    auto* Mul=Cast<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionMultiply::StaticClass(),-40,40));
    auto* Mul2=Cast<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionMultiply::StaticClass(),160,40));
    if(!Tex||!Use||!Gain||!VC||!Lerp||!Mul||!Mul2) return nullptr;
    Tex->ParameterName=TEXT("Base"); Tex->SamplerType=SAMPLERTYPE_Color; if(WhiteTex) Tex->Texture=WhiteTex;
    Use->ParameterName=TEXT("UseVC"); Use->DefaultValue=1.f;
    Gain->ParameterName=TEXT("Gain"); Gain->DefaultValue=1.6f;
    Lerp->ConstA=1.f;
    UMaterialEditingLibrary::ConnectMaterialExpressions(VC,TEXT("RGB"),Lerp,TEXT("B"));
    UMaterialEditingLibrary::ConnectMaterialExpressions(Use,TEXT(""),Lerp,TEXT("Alpha"));
    UMaterialEditingLibrary::ConnectMaterialExpressions(Tex,TEXT("RGB"),Mul,TEXT("A"));
    UMaterialEditingLibrary::ConnectMaterialExpressions(Lerp,TEXT(""),Mul,TEXT("B"));
    UMaterialEditingLibrary::ConnectMaterialExpressions(Mul,TEXT(""),Mul2,TEXT("A"));
    UMaterialEditingLibrary::ConnectMaterialExpressions(Gain,TEXT(""),Mul2,TEXT("B"));
    UMaterialEditingLibrary::ConnectMaterialProperty(Mul2,TEXT(""),EMaterialProperty::MP_EmissiveColor);
    if(bMask){
        auto* Mk=Cast<UMaterialExpressionTextureSampleParameter2D>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionTextureSampleParameter2D::StaticClass(),-600,-220));
        if(!Mk) return nullptr;
        Mk->ParameterName=TEXT("Mask"); Mk->SamplerType=SAMPLERTYPE_LinearColor; Mk->Texture=WhiteTex;
        UMaterialEditingLibrary::ConnectMaterialProperty(Mk,TEXT("R"),EMaterialProperty::MP_OpacityMask);
    }
    bool Need=false;
    UMaterialEditingLibrary::SetMaterialUsage(M,MATUSAGE_InstancedStaticMeshes,Need);
    UMaterialEditingLibrary::SetMaterialUsage(M,MATUSAGE_StaticMesh,Need);
    const TArray<FString> Err=UMaterialEditingLibrary::RecompileMaterial(M);
    for(const FString& E:Err) UE_LOG(LogTemp,Warning,TEXT("Golf material: %s"),*E);
    UE_LOG(LogTemp,Display,TEXT("Golf material %s compiled, notes %d"),bMask?TEXT("masked"):TEXT("opaque"),Err.Num());
    return M;
#else
    return nullptr;
#endif
}
UMaterialInstanceDynamic* Mid(UMaterial* Parent,UTexture* Tex,float UseVC,float Gain,UTexture* Mask=nullptr){
    if(!Parent) return nullptr;
    auto* D=UMaterialInstanceDynamic::Create(Parent,Owner);
    if(Tex) D->SetTextureParameterValue(TEXT("Base"),Tex);
    D->SetScalarParameterValue(TEXT("UseVC"),UseVC);
    D->SetScalarParameterValue(TEXT("Gain"),Gain);
    if(Mask) D->SetTextureParameterValue(TEXT("Mask"),Mask);
    return D;
}
void MakeBall(UProceduralMeshComponent* Mesh,float R,int Dimples,FColor Base,FColor Stripe,UMaterialInterface* Mat){
    TArray<FVector> P,N; TArray<FVector2D> UV; TArray<FColor> C; TArray<int32> I; TArray<FProcMeshTangent> Tan;
    TArray<FVector> Dent; Dent.Reserve(Dimples);
    const double Gold=3.14159265358979*(3.0-std::sqrt(5.0));
    for(int n=0;n<Dimples;n++){
        const double y=1.0-(n+0.5)/Dimples*2.0, r=std::sqrt(FMath::Max(0.0,1.0-y*y)), th=n*Gold;
        Dent.Add(FVector(std::cos(th)*r,y,std::sin(th)*r));
    }
    const int U=28,V=18;
    auto At=[&](int u,int v){
        const double a=2*PI*u/U, b=PI*v/V;
        FVector D(std::sin(b)*std::cos(a),std::cos(b),std::sin(b)*std::sin(a));
        float Pit=0;
        for(const FVector& Q:Dent){ const float d=1.f-FVector::DotProduct(D,Q); Pit=FMath::Max(Pit,FMath::Exp(-d*d*420.f)); }
        const FVector X=D*(R*(1.f-0.055f*Pit));
        const bool Band=FMath::Abs(D.Y)<0.14f;
        return TPair<FVector,FColor>(X,Band?Stripe:FColor(uint8(Base.R*(1.f-0.45f*Pit)),uint8(Base.G*(1.f-0.45f*Pit)),uint8(Base.B*(1.f-0.45f*Pit))));
    };
    for(int v=0;v<=V;v++) for(int u=0;u<=U;u++){
        auto A=At(u,v); P.Add(A.Key); N.Add(A.Key.GetSafeNormal()); UV.Add(FVector2D(float(u)/U,float(v)/V)); C.Add(A.Value); Tan.Add(FProcMeshTangent(1,0,0));
    }
    for(int v=0;v<V;v++) for(int u=0;u<U;u++){
        const int a=v*(U+1)+u; I.Append({a,a+1,a+U+2, a,a+U+2,a+U+1});
    }
    Mesh->CreateMeshSection(0,P,I,N,UV,C,Tan,false); if(Mat) Mesh->SetMaterial(0,Mat);
}
UProceduralMeshComponent* BallMesh(FVector Local,float R,FColor Base,FColor Stripe,UMaterialInterface* Mat){
    auto* M=NewObject<UProceduralMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent()); M->SetRelativeLocation(Local);
    Quiet(M,Mat==BallM?false:true); M->RegisterComponent();
    MakeBall(M,R,Mat==BallM?220:160,Base,Stripe,Mat); return M;
}
struct Chunk{ TArray<FVector> P,N; TArray<FVector2D> UV; TArray<FColor> C; TArray<int32> I; TArray<FProcMeshTangent> T;
    void Quad(FVector A,FVector B,FVector D,FVector E,FVector2D UA,FVector2D UB,FVector2D UD,FVector2D UE,FColor CA,FColor CB,FColor CD,FColor CE){
        const int b=P.Num(); FVector No=FVector::CrossProduct(B-A,D-A).GetSafeNormal(); if(No.IsNearlyZero()) No=FVector::UpVector;
        P.Append({A,B,E,D}); N.Append({No,No,No,No}); UV.Append({UA,UB,UE,UD}); C.Append({CA,CB,CE,CD});
        T.Append({FProcMeshTangent(1,0,0),FProcMeshTangent(1,0,0),FProcMeshTangent(1,0,0),FProcMeshTangent(1,0,0)});
        I.Append({b,b+1,b+2, b,b+2,b+3});
    }
    UProceduralMeshComponent* Commit(UMaterialInterface* Mat,FVector At,bool bRoom){
        if(P.Num()<3||!Mat) return nullptr;
        auto* M=NewObject<UProceduralMeshComponent>(Owner);
        M->SetupAttachment(Owner->GetRootComponent()); M->SetRelativeLocation(At);
        Quiet(M,bRoom); M->CreateMeshSection(0,P,I,N,UV,C,T,false); M->SetMaterial(0,Mat); M->RegisterComponent();
        return M;
    }
};
FColor Shade(double f,double s,float Gain){
    const double z=Course.Height(f,s);
    FVector No(float(Course.Height(f,s-0.6)-Course.Height(f,s+0.6)), float(Course.Height(f-0.6,s)-Course.Height(f+0.6,s)), 1.2f);
    No.Normalize();
    const FVector Sun=FVector(-0.35f,0.42f,0.84f).GetSafeNormal();
    const float L=FMath::Clamp(0.30f+0.78f*FMath::Max(0.f,FVector::DotProduct(No,Sun))+0.10f*FMath::Max(0.f,No.Z),0.f,1.f)*Gain;
    const float J=0.94f+0.06f*FMath::Frac(sinf(float(f)*0.73f+float(s)*1.7f)*43758.f);
    const uint8 B=uint8(FMath::Clamp(L*J*255.f,0.f,255.f)); return FColor(B,B,B);
}
int LieOf(double f,double s){ return int(Course.ClassAt(f,s)); }
float GainOf(int L){
    switch(L){ case 2: return 1.12f; case 1: return 0.98f; case 4: return 0.9f; case 3: return 0.86f; case 7: return 0.78f; case 9: return 0.62f; case 8: return 0.7f; case 5: return 1.05f; default: return 1.f; }
}
void ClearCourse(){
    for(auto& P:CourseParts) if(P.IsValid()) P->DestroyComponent();
    CourseParts.Reset();
    if(Trunks.IsValid()) Trunks->ClearInstances();
    if(Leaves.IsValid()) Leaves->ClearInstances();
}
double LineDist(double f,double s){
    double Best=1e9;
    for(size_t i=0;i+1<Course.Line.size();i++){
        const double af=Course.Line[i].f,as=Course.Line[i].s,bf=Course.Line[i+1].f,bs=Course.Line[i+1].s;
        const double df=bf-af,ds=bs-as,L2=df*df+ds*ds; if(L2<1e-4) continue;
        const double t=FMath::Clamp(( (f-af)*df+(s-as)*ds)/L2,0.0,1.0);
        Best=FMath::Min(Best,std::hypot(f-af-df*t,s-as-ds*t));
    }
    return Best;
}
void AddTree(float f,float s,float R,float H){
    if(!Trunks.IsValid()) return;
    const float z=float(Course.Height(f,s));
    const FVector Base(s*100.f,f*100.f,z*100.f);
    Trunks->AddInstance(FTransform(FRotator::ZeroRotator,Base+FVector(0,0,H*50.f),FVector(R*0.22f,R*0.22f,H)));
    if(!Leaves.IsValid()) return;
    const FVector Crown=Base+FVector(0,0,H*78.f);
    for(int k=0;k<3;k++)
        Leaves->AddInstance(FTransform(FRotator(90.f,k*60.f,0.f),Crown,FVector(R*1.7f,H*0.55f,1.f)));
}
void BuildWorld(){
    ClearCourse(); if(!bCourse||!PlainM) return;
    const int Step=Course.Number==7?1:2;
    Chunk Turf,Rough,Sand,Water,House;
    const double f0=Course.F0,s0=Course.S0;
    for(int j=0;j<Course.NS-Step;j+=Step) for(int i=0;i<Course.NF-Step;i+=Step){
        const double f=f0+(i+0.5*Step)*Course.Cell, s=s0+(j+0.5*Step)*Course.Cell;
        const int L=LieOf(f,s);
        auto Corner=[&](int di,int dj){
            const double ff=f0+(i+di)*Course.Cell, ss=s0+(j+dj)*Course.Cell;
            return W(ff,ss,Course.Height(ff,ss))-Course0;
        };
        const FVector A=Corner(0,0),B=Corner(Step,0),D=Corner(0,Step),E=Corner(Step,Step);
        auto Uv=[&](const FVector& Q){ return FVector2D(Q.Y*0.01f/2.4f,Q.X*0.01f/2.4f); };
        auto Col=[&](int di,int dj){ const double ff=f0+(i+di)*Course.Cell, ss=s0+(j+dj)*Course.Cell; return Shade(ff,ss,GainOf(LieOf(ff,ss))); };
        Chunk* Dest=&Rough;
        if(L==6) Dest=&Water; else if(L==5||L==8) Dest=&Sand; else if(L==1||L==2||L==3||L==4) Dest=&Turf;
        if(L==2){ // mowing rings, a lighter and darker pass of the same grass
            auto Ring=[&](int di,int dj){ auto C=Col(di,dj); const double ff=f0+(i+di)*Course.Cell, ss=s0+(j+dj)*Course.Cell;
                const float w=0.90f+0.10f*sinf(float(std::hypot(ff-Course.Pin.f,ss-Course.Pin.s))*3.4f);
                return FColor(uint8(C.R*w),uint8(C.G*w),uint8(C.B*w)); };
            Dest->Quad(A,B,D,E,Uv(A),Uv(B),Uv(D),Uv(E),Ring(0,0),Ring(Step,0),Ring(0,Step),Ring(Step,Step));
        }else Dest->Quad(A,B,D,E,Uv(A),Uv(B),Uv(D),Uv(E),Col(0,0),Col(Step,0),Col(0,Step),Col(Step,Step));
    }
    auto Keep=[&](UProceduralMeshComponent* M){ if(M) CourseParts.Add(M); };
    Keep(Turf.Commit(FairM,Course0,false)); Keep(Rough.Commit(RoughM,Course0,false));
    Keep(Sand.Commit(SandM,Course0,false)); Keep(Water.Commit(WaterM,Course0,false));
    for(const auto& Bld:Course.Buildings){
        if(Bld.size()<3) continue;
        double mf=1e9,xf=-1e9,ms=1e9,xs=-1e9;
        for(auto& Q:Bld){ mf=FMath::Min(mf,Q.f); xf=FMath::Max(xf,Q.f); ms=FMath::Min(ms,Q.s); xs=FMath::Max(xs,Q.s); }
        const double f=(mf+xf)*0.5,s=(ms+xs)*0.5, z=Course.Height(f,s), H=5.5;
        const FVector C=W(f,s,z)-Course0, Ext((xs-ms)*50.0,(xf-mf)*50.0,H*50.0);
        const FColor Wall=Shade(f,s,0.85f);
        const FVector X(Ext.X,0,0),Y(0,Ext.Y,0),Z(0,0,Ext.Z);
        House.Quad(C-X-Y,C+X-Y,C-X-Y+Z*2,C+X-Y+Z*2,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wall,Wall,Wall,Wall);
        House.Quad(C-X+Y,C-X-Y,C-X+Y+Z*2,C-X-Y+Z*2,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wall,Wall,Wall,Wall);
        House.Quad(C+X+Y,C-X+Y,C+X+Y+Z*2,C-X+Y+Z*2,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wall,Wall,Wall,Wall);
        House.Quad(C+X-Y,C+X+Y,C+X-Y+Z*2,C+X+Y+Z*2,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wall,Wall,Wall,Wall);
        House.Quad(C-X-Y+Z*2,C+X-Y+Z*2,C-X+Y+Z*2,C+X+Y+Z*2,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wall,Wall,Wall,Wall);
    }
    Keep(House.Commit(PlainM,Course0,false));
    int Planted=0;
    for(const auto& T:Course.Trees){ AddTree(T.f,T.s,T.r,T.h); Planted++; }
    FRandomStream Rng(7000+Course.Number);
    for(int j=4;j<Course.NS-4 && Planted<110;j+=16) for(int i=4;i<Course.NF-4 && Planted<110;i+=16){
        const double f=Course.F0+(i+Rng.RandRange(0,6))*Course.Cell, s=Course.S0+(j+Rng.RandRange(0,6))*Course.Cell;
        const int L=LieOf(f,s); if(L!=0 && L!=7 && L!=9) continue;
        if(LineDist(f,s)<20.0 || Course.Height(f,s)<2.0) continue;
        const float K=0.75f+Rng.FRand()*0.5f;
        AddTree(float(f),float(s),3.2f*K,9.5f*K); Planted++;
    }
    const GolfCore::V3 Cup=Course.Cup();
    if(PinStick.IsValid()){
        PinStick->SetWorldLocation(W(Cup)+FVector(0,0,110));
        PinStick->SetWorldScale3D(FVector(0.03f,0.03f,2.2f));
    }
    Chunk Flag;
    const FVector Fl=W(Cup)-Course0+FVector(0,0,197);
    const FColor Red(230,35,25);
    Flag.Quad(Fl,Fl+FVector(46,0,0),Fl+FVector(0,0,28),Fl+FVector(46,0,28),FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Red,Red,Red,Red);
    if(auto* M=Flag.Commit(PlainM,Course0,false)){ FlagMesh=M; CourseParts.Add(M); }
    if(THole.IsValid()){}
    UE_LOG(LogTemp,Display,TEXT("Golf hole %d mesh turf %d rough %d sand %d water %d trees %d"),Course.Number,Turf.P.Num()/4,Rough.P.Num()/4,Sand.P.Num()/4,Water.P.Num()/4,Planted);
}
void RefreshText(){
    const GolfCore::ClubSet& S=GolfCore::Sets()[SetIdx];
    const GolfCore::Ball2& B=GolfCore::Balls()[BallIdx];
    const GolfCore::Club& K=GolfCore::Bag()[ClubIdx];
    HoleLine=FString::Printf(TEXT("PEBBLE BEACH    HOLE %d    PAR %d    %d YD    STROKE %d"),Course.Number,Course.Par,Course.CardYards,Strokes+1);
    ClubLine=FString::Printf(TEXT("%s  %s    /    %s    /    %s %s"),ANSI_TO_TCHAR(S.Brand),ANSI_TO_TCHAR(S.Model),ANSI_TO_TCHAR(K.Name),ANSI_TO_TCHAR(B.Brand),ANSI_TO_TCHAR(B.Model));
    if(THole.IsValid()) THole->SetText(FText::FromString(HoleLine));
    if(TClub.IsValid()) TClub->SetText(FText::FromString(ClubLine));
    if(TResult.IsValid()) TResult->SetText(FText::FromString(ResultLine.IsEmpty()?FString(TEXT("TEE SHOT")):ResultLine));
    if(TCalla.IsValid()) TCalla->SetText(FText::FromString(FString::Printf(TEXT("CALLAWAY  %s"),SetIdx<2?ANSI_TO_TCHAR(S.Model):TEXT("ELYTE"))));
    if(TPing.IsValid()) TPing->SetText(FText::FromString(FString::Printf(TEXT("PING  %s"),SetIdx>=2?ANSI_TO_TCHAR(S.Model):TEXT("G440"))));
}
void RefreshRack(){
    const int Show[]={0,6,11,13};
    int Best=0,Bd=99; for(int i=0;i<4;i++){ const int d=FMath::Abs(Show[i]-ClubIdx); if(d<Bd){Bd=d;Best=i;} }
    const bool Callaway=SetIdx<2;
    for(int i=0;i<Rack.Num() && i<RackHome.Num();i++) if(Rack[i].IsValid()){
        const int Slot=i%4, Side=i/4;
        const bool On=Slot==Best && Side==(Callaway?0:1);
        Rack[i]->SetRelativeLocation(RackHome[i]+FVector(0,On?14.f:0.f,0));
    }
    const FVector Shelf[]={ {BayX+78,-404,-78},{BayX+104,-404,-78},{BayX+130,-404,-78},{BayX+156,-404,-78} };
    const FVector Tee(BayX,-372,-80);
    for(int i=0;i<ShelfBalls.Num() && i<4;i++) if(ShelfBalls[i].IsValid())
        ShelfBalls[i]->SetRelativeLocation(Bar0+(i==BallIdx?Tee:Shelf[i]));
}
bool LoadHole(int Number){
    TArray<uint8> Bytes;
    const FString Path=FPaths::ProjectContentDir()/FString::Printf(TEXT("Golf/pebble%d.golf"),Number);
    if(!FFileHelper::LoadFileToArray(Bytes,*Path) || !Course.Parse(Bytes.GetData(),Bytes.Num())){
        UE_LOG(LogTemp,Warning,TEXT("Golf failed to read %s"),*Path); bCourse=false; return false;
    }
    bCourse=true;
    GolfCore::V3 Tee=Course.TeeSpot();
    GolfCore::Shot Fresh; Fresh.P=Tee; Fresh.Moving=false;
    // replace the live ball only through the caller
    UE_LOG(LogTemp,Display,TEXT("Golf loaded hole %d par %d card %d  tee %.1fm pin %.1f,%.1f"),Course.Number,Course.Par,Course.CardYards,Tee.z,Course.Pin.f,Course.Pin.s);
    return true;
}
GolfCore::Shot Live;
void UpdateAim(); void UpdateTrail(); extern TArray<FVector> Trail;
void ArmTee(){
    Live=GolfCore::Shot{}; Live.P=Course.TeeSpot(); Live.Moving=false;
    const auto& S=GolfCore::Sets()[SetIdx]; const auto& B=GolfCore::Balls()[BallIdx];
    ClubIdx=GolfCore::Suggest(Course,S,B,Live.P);
    AimAng=std::atan2(Course.Pin.s-Live.P.s,Course.Pin.f-Live.P.f);
    Strokes=0; AirTime=0; Trail.Reset(); UpdateTrail(); UpdateAim(); ResultLine=TEXT("TEE SHOT");
    RefreshText(); RefreshRack();
}
void UpdateAim(){
    if(!AimMesh.IsValid()||!bCourse) return;
    Chunk C; const int N=36;
    for(int i=0;i<N;i++){
        auto PAt=[&](int k,float side){
            const double d=2.0+k*1.15, f=Live.P.f+std::cos(AimAng)*d, s=Live.P.s+std::sin(AimAng)*d+side;
            return W(f,s,Course.Height(f,s)+0.04)-Course0;
        };
        const FColor Y=FColor(40,210,255);
        C.Quad(PAt(i,-0.08f),PAt(i,0.08f),PAt(i+1,-0.08f),PAt(i+1,0.08f),FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Y,Y,Y,Y);
    }
    AimMesh->CreateMeshSection(0,C.P,C.I,C.N,C.UV,C.C,C.T,false);
    if(PlainM) AimMesh->SetMaterial(0,PlainM);
}
TArray<FVector> Trail;
void UpdateTrail(){
    if(!TrailMesh.IsValid()) return;
    Chunk C;
    for(int i=1;i<Trail.Num();i++){
        const FVector A=Trail[i-1]-Course0, B=Trail[i]-Course0, Side=FVector::CrossProduct(B-A,FVector::UpVector).GetSafeNormal()*3.5f;
        const FColor Wht(220,230,240);
        C.Quad(A-Side,A+Side,B-Side,B+Side,FVector2D(0,0),FVector2D(1,0),FVector2D(0,1),FVector2D(1,1),Wht,Wht,Wht,Wht);
    }
    if(C.P.Num()) TrailMesh->CreateMeshSection(0,C.P,C.I,C.N,C.UV,C.C,C.T,false);
}
TWeakObjectPtr<UProceduralMeshComponent> FlyBall;
void SyncBall(){
    if(!FlyBall.IsValid()||!bCourse) return;
    const float R=2.14f;
    FlyBall->SetWorldLocation(W(Live.P)+FVector(0,0,R));
    FlyBall->SetVisibility(true);
}
void OnRest(GolfCore::Event E){
    Live.Moving=false;
    const double Carry=Live.Bounces?std::hypot(Live.CarryF-Live.From.f,Live.CarryS-Live.From.s):std::hypot(Live.P.f-Live.From.f,Live.P.s-Live.From.s);
    const FString What=E==GolfCore::Event::Holed?TEXT("HOLED"):E==GolfCore::Event::Splash?TEXT("WATER"):E==GolfCore::Event::Out?TEXT("OUT"):ANSI_TO_TCHAR(GolfCore::LieName(Course.LieAt(Live.P.f,Live.P.s)));
    Strokes++;
    if(E==GolfCore::Event::Holed){
        ResultLine=FString::Printf(TEXT("HOLED    %d    CARRY %.0f M  /  %.0f YD"),Strokes,Carry,Carry*GolfCore::Yd);
        if(!bReview) HoleWait=2.4;
    }else if(E==GolfCore::Event::Splash||E==GolfCore::Event::Out){
        Strokes++;
        Live.P=GolfCore::Drop(Course,Live,E); Live.P.z=Course.Height(Live.P.f,Live.P.s);
        ResultLine=FString::Printf(TEXT("%s    DROP    CARRY %.0f M    STROKE %d"),*What,Carry,Strokes);
    }else{
        ResultLine=FString::Printf(TEXT("CARRY %.0f M  /  %.0f YD    %s"),Carry,Carry*GolfCore::Yd,*What);
    }
    const auto& S=GolfCore::Sets()[SetIdx]; const auto& B=GolfCore::Balls()[BallIdx];
    ClubIdx=GolfCore::Suggest(Course,S,B,Live.P);
    AimAng=std::atan2(Course.Pin.s-Live.P.s,Course.Pin.f-Live.P.f);
    UE_LOG(LogTemp,Display,TEXT("Golf rest %s carry %.1f lie %s strokes %d"),*What,Carry,ANSI_TO_TCHAR(GolfCore::LieName(Course.LieAt(Live.P.f,Live.P.s))),Strokes);
    RefreshText(); RefreshRack(); UpdateAim();
}
void Fire(double Power,double Error){
    if(!bCourse||Live.Moving) return;
    const auto& S=GolfCore::Sets()[SetIdx]; const auto& B=GolfCore::Balls()[BallIdx];
    const GolfCore::Lie L=Course.LieAt(Live.P.f,Live.P.s);
    Trail.Reset(); AirTime=0; Live.P.z=Course.Height(Live.P.f,Live.P.s);
    if(ClubIdx==GolfCore::Putter || L==GolfCore::Lie::Green){

        GolfCore::Putt(Live,Power,AimAng,Error,GolfCore::PuttRange(Course,Live.P));
    }else GolfCore::Fire(Course,Live,GolfCore::Impact(S,B,ClubIdx,Power,Error,L),AimAng);
    bBayView=false; ReviewFrame= bReview && ReviewFrame!=Frame::None ? Frame::Chase : ReviewFrame;
    UE_LOG(LogTemp,Display,TEXT("Golf swing %s power %.2f aim %.1f deg"),ANSI_TO_TCHAR(GolfCore::Bag()[ClubIdx].Name),Power,FMath::RadiansToDegrees(AimAng));
}
void PlacePutt(){
    const GolfCore::V3 Cup=Course.Cup();
    double dx=-Cup.f, dy=-Cup.s, L=std::hypot(dx,dy); if(L<1){ dx=1; dy=0; L=1; }
    bool Found=Course.LieAt(Live.P.f,Live.P.s)==GolfCore::Lie::Green && GolfCore::Distance(Live.P,Cup)<16;
    if(!Found) for(double d=3.5; d<18; d+=0.4){
        const double f=Cup.f+dx/L*d, s=Cup.s+dy/L*d;
        if(Course.ClassAt(f,s)==GolfCore::Lie::Green){ Live.P={f,s,Course.Height(f,s)}; Found=true; break; }
    }
    Live.Moving=false; Live.Rolling=false; ClubIdx=GolfCore::Putter;
    AimAng=std::atan2(Cup.s-Live.P.s,Cup.f-Live.P.f);
    ResultLine=TEXT("PUTTING GREEN");
    RefreshText(); RefreshRack(); UpdateAim(); SyncBall();
}
bool ShadersBusy(){ return GShaderCompilingManager && GShaderCompilingManager->IsCompiling(); }
void BehindBall(FVector& Eye,FRotator& Aim,float& Fov,bool bChase){
    if(bChase && Live.Moving){
        const FVector P=W(Live.P)+FVector(0,0,30);
        FVector V(Live.V.s,Live.V.f,Live.V.z); if(V.SizeSquared()<0.05f) V=FVector(std::sin(AimAng),std::cos(AimAng),0.15f);
        V.Normalize();
        Eye=P-V*160.f+FVector(0,0,70.f);
        Aim=(P+V*120.f-Eye).Rotation(); Fov=58.f; return;
    }
    const double Back=ClubIdx==GolfCore::Putter?4.2:12.0;
    const double f=Live.P.f-std::cos(AimAng)*Back, s=Live.P.s-std::sin(AimAng)*Back*0.25+ (ClubIdx==GolfCore::Putter?0.8:2.4);
    const double z=FMath::Max(Course.Height(f,s), Live.P.z)+(ClubIdx==GolfCore::Putter?1.35:2.8);
    Eye=W(f,s,z);
    const double LookD=ClubIdx==GolfCore::Putter?FMath::Min(8.0,GolfCore::Distance(Live.P,Course.Cup())):FMath::Min(55.0,FMath::Max(18.0,Course.Pin.f*0.45));
    const double lf=Live.P.f+std::cos(AimAng)*LookD, ls=Live.P.s+std::sin(AimAng)*LookD;
    const FVector At=W(lf,ls,Course.Height(lf,ls)+(ClubIdx==GolfCore::Putter?0.15:1.0));
    Aim=(At-Eye).Rotation(); Fov=ClubIdx==GolfCore::Putter?34.f:50.f;
}
void BayBeauty(FVector& Eye,FRotator& Aim,float& Fov){
    Eye=Bar0+FVector(BayX+30,-250,28);
    Aim=((Bar0+FVector(BayX+20,-430,8))-Eye).Rotation();
    Fov=56.f;
}
void Stand(FVector& Eye,FRotator& Aim,float& Fov){
    Eye=Bar0+FVector(BayX,-290,62);
    Aim=((Bar0+FVector(BayX,-452,150))-Eye).Rotation();
    Fov=62.f;
}
} // namespace

void Build(AActor* Root){
    if(!Root||Owner) return; Owner=Root;
    uint8 White[16*4]; for(int i=0;i<16;i++){ White[i*4]=255; White[i*4+1]=255; White[i*4+2]=255; White[i*4+3]=255; }
    WhiteTex=TexFrom(White,4,4,true);
    Lit=MakeMat(false); Masked=MakeMat(true);
    auto* Emissive=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    auto* Shape=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    auto* Steel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_SatinSteel.M_SatinSteel"));
    auto* Dark=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Gunmetal.M_Gunmetal"));
    auto* Brass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass"));
    if(!Steel) Steel=Dark; if(!Walnut) Walnut=Shape; if(!Brass) Brass=Shape;
    UTexture* Grass=LoadTex(TEXT("Grass005_1K-JPG_Color.jpg"),true);
    UTexture* Long=LoadTex(TEXT("Grass001_1K-JPG_Color.jpg"),true);
    UTexture* Soil=LoadTex(TEXT("Ground054_1K-JPG_Color.jpg"),true);
    UTexture* Bark=LoadTex(TEXT("Bark012_1K-JPG_Color.jpg"),true);
    UTexture* Leaf=LoadTex(TEXT("LeafSet019_1K-JPG_Color.jpg"),true);
    UTexture* LeafA=LoadTex(TEXT("LeafSet019_1K-JPG_Opacity.jpg"),false);
    UTexture* Sky=LoadTex(TEXT("sky.png"),true);
    UTexture* Sea=WaterTex();
    if(!Grass) Grass=WhiteTex; if(!Long) Long=WhiteTex; if(!Soil) Soil=WhiteTex; if(!Bark) Bark=WhiteTex; if(!Leaf) Leaf=WhiteTex; if(!LeafA) LeafA=WhiteTex;
    FairM=Mid(Lit,Grass,1,1.65f); RoughM=Mid(Lit,Long,1,1.35f); SandM=Mid(Lit,Soil,1,1.45f); WaterM=Mid(Lit,Sea,1,1.15f);
    BarkM=Mid(Lit,Bark,0,1.25f); LeafM=Mid(Masked,Leaf,0,1.35f,LeafA); PlainM=Mid(Lit,WhiteTex,1,1.4f); BallM=Mid(Lit,WhiteTex,1,1.7f);
    if(!FairM){ UE_LOG(LogTemp,Warning,TEXT("Golf unlit material failed, course will use the emissive fallback")); }
    // Bay, on the dark wall (bar-local Y=-472). Screen, mat, two racks, four balls.
    Box({BayX,-449,158},{300,8,176},Dark,FLinearColor::Black);
    Box({BayX,-442,158},{276,3,154},nullptr,FLinearColor(0.01f,0.02f,0.03f));
    auto* Glass=Box({BayX,-440,158},{268,1.2f,148},Emissive,FLinearColor::White);
    ScreenRT=NewObject<UTextureRenderTarget2D>(Owner);
    ScreenRT->ClearColor=FLinearColor(0.45f,0.62f,0.78f);
    ScreenRT->InitCustomFormat(960,540,PF_B8G8R8A8,false); ScreenRT->UpdateResourceImmediate(true);
    if(Emissive) if(auto* D=Glass->CreateDynamicMaterialInstance(0,Emissive)) D->SetTextureParameterValue(TEXT("Texture"),ScreenRT);
    Capture=NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Owner->GetRootComponent());
    Capture->TextureTarget=ScreenRT; Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->bCaptureEveryFrame=false; Capture->bCaptureOnMovement=false; Capture->FOVAngle=50.f;
    Capture->PostProcessBlendWeight=1.f;
    Capture->PostProcessSettings.bOverride_AutoExposureMethod=true;
    Capture->PostProcessSettings.AutoExposureMethod=EAutoExposureMethod::AEM_Manual;
    Capture->PostProcessSettings.bOverride_AutoExposureBias=true;
    Capture->PostProcessSettings.AutoExposureBias=0.6f;
    Capture->ShowFlags.SetFog(false); Capture->ShowFlags.SetAtmosphere(false);
    Capture->RegisterComponent();
    Box({BayX,-330,-89.2f},{168,230,1.6f},Shape,FLinearColor(0.02f,0.025f,0.02f));
    Box({BayX,-330,-87.6f},{148,210,1.5f},Shape,FLinearColor(0.04f,0.16f,0.05f));
    Box({BayX,-372,-86.2f},{14,14,0.6f},Shape,FLinearColor(0.75f,0.7f,0.55f)); // tee peg base
    THole=Ink({BayX,-447,252},TEXT("PEBBLE BEACH"),11,FColor(255,214,140));
    TClub=Ink({BayX,-447,232},TEXT(""),7.5f,FColor(236,228,210));
    TResult=Ink({BayX,-447,214},TEXT(""),8,FColor(190,230,190));
    Ink({BayX,-447,62},TEXT("OPENSTREETMAP CONTRIBUTORS, ODbL 1.0  /  USGS 3DEP"),7.2f,FColor(210,196,160));
    // Club racks: Callaway on the left of the mat, Ping on the right. Driver, 7-iron, sand wedge, putter.
    const TCHAR* Names[]={TEXT("DRIVER"),TEXT("7 IRON"),TEXT("SAND WEDGE"),TEXT("PUTTER")};
    for(int side=0;side<2;side++){
        const float X=BayX+(side?118.f:-210.f);
        Box({X+42,-456,-20},{150,10,150},Walnut,FLinearColor(0.25f,0.12f,0.05f));
        auto* Title=Ink({X+42,-448,78},side?TEXT("PING  G440"):TEXT("CALLAWAY  ELYTE"),7.4f,FColor(255,214,140));
        if(side) TPing=Title; else TCalla=Title;
        for(int i=0;i<4;i++){
            const float cx=X+i*28.f;
            const bool Putter=i==3, Wood=i==0;
            auto* Shaft=Box({cx,-450,10},{1.5f,1.5f,Putter?78.f:118.f},Steel,FLinearColor(0.7f,0.72f,0.74f),true);
            auto* Grip=Box({cx,-450,Putter?36:48},{2.6f,2.6f,22},Shape,FLinearColor(0.08f,0.07f,0.06f),true);
            auto* Head=Box({cx,-450,Putter?-24:64},{Wood?10.f:7.f,Wood?4.f:2.2f,Wood?6.f:4.5f},Wood?Walnut:Steel,Wood?FLinearColor(0.35f,0.16f,0.05f):FLinearColor(0.75f,0.76f,0.78f));
            Ink({cx,-442,Putter?-8:48},Names[i],3.6f,FColor(245,236,214));
            for(UStaticMeshComponent* Part:{Shaft,Grip,Head}){ Rack.Add(Part); RackHome.Add(Part->GetRelativeLocation()); }
        }
    }
    const FColor Bases[]={FColor(245,245,242),FColor(236,236,232),FColor(250,236,170),FColor(230,240,236)};
    const FColor Stripes[]={FColor(180,40,48),FColor(20,70,160),FColor(40,40,40),FColor(40,120,70)};
    UMaterialInterface* ShelfMat=Shape?Shape:BallM;
    for(int i=0;i<4;i++){
        auto* B=BallMesh(Bar0+FVector(BayX+78+i*26,-404,-78),7.2f,Bases[i],Stripes[i],ShelfMat);
        if(Shape) if(auto* D=B->CreateDynamicMaterialInstance(0,Shape)){
            D->SetVectorParameterValue(TEXT("Color"),FLinearColor(Bases[i])); D->SetScalarParameterValue(TEXT("Roughness"),0.28f); D->SetScalarParameterValue(TEXT("Metallic"),0.02f);
        }
        ShelfBalls.Add(B);
        Ink({BayX+78+i*26.f,-392,-62},FString(ANSI_TO_TCHAR(GolfCore::Balls()[i].Brand)),3.4f,FColor(230,220,190));
    }
    FlyBall=BallMesh(Course0,2.14f,Bases[0],Stripes[0],BallM);
    AimMesh=NewObject<UProceduralMeshComponent>(Owner); AimMesh->SetupAttachment(Owner->GetRootComponent()); AimMesh->SetRelativeLocation(Course0); Quiet(AimMesh.Get(),false); AimMesh->RegisterComponent();
    TrailMesh=NewObject<UProceduralMeshComponent>(Owner); TrailMesh->SetupAttachment(Owner->GetRootComponent()); TrailMesh->SetRelativeLocation(Course0); Quiet(TrailMesh.Get(),false); TrailMesh->RegisterComponent(); if(PlainM) TrailMesh->SetMaterial(0,PlainM);
    auto* Cyl=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    Trunks=NewObject<UInstancedStaticMeshComponent>(Owner); Trunks->SetupAttachment(Owner->GetRootComponent()); Trunks->SetRelativeLocation(Course0); Trunks->SetStaticMesh(Cyl); if(BarkM) Trunks->SetMaterial(0,BarkM); Quiet(Trunks.Get(),false); Trunks->RegisterComponent();
    Leaves=NewObject<UInstancedStaticMeshComponent>(Owner); Leaves->SetupAttachment(Owner->GetRootComponent()); Leaves->SetRelativeLocation(Course0); Leaves->SetStaticMesh(Plane); if(LeafM) Leaves->SetMaterial(0,LeafM); Quiet(Leaves.Get(),false); Leaves->RegisterComponent();
    PinStick=NewObject<UStaticMeshComponent>(Owner); PinStick->SetupAttachment(Owner->GetRootComponent()); PinStick->SetStaticMesh(Cyl); if(PlainM) PinStick->SetMaterial(0,PlainM); Quiet(PinStick.Get(),false); PinStick->RegisterComponent();
    // Sky dome, small enough that it cannot reach the casino, and not an emissive light source.
    if(Sky && Emissive){
        Chunk Dome; const int U=40,V=20; const float Rad=82000.f;
        for(int v=0;v<=V;v++) for(int u=0;u<=U;u++){
            const float a=2*PI*u/U, b=PI*v/V;
            Dome.P.Add(FVector(std::sin(b)*std::cos(a),std::sin(b)*std::sin(a),std::cos(b))*Rad);
            Dome.N.Add(FVector::ZeroVector); Dome.UV.Add(FVector2D(float(u)/U,float(v)/V)); Dome.C.Add(FColor::White); Dome.T.Add(FProcMeshTangent(1,0,0));
        }
        for(int v=0;v<V;v++) for(int u=0;u<U;u++){ const int a=v*(U+1)+u; Dome.I.Append({a,a+U+1,a+1, a+1,a+U+1,a+U+2}); }
        auto* SkyM=UMaterialInstanceDynamic::Create(Emissive,Owner); SkyM->SetTextureParameterValue(TEXT("Texture"),Sky);
        Dome.Commit(SkyM,Course0+FVector(0,20000,0),false);
    }
    if(LoadHole(Holes[0])){ BuildWorld(); ArmTee(); UpdateAim(); SyncBall(); }
    RefreshRack();
    UE_LOG(LogTemp,Display,TEXT("Golf bay ready review=%d"),bReview?1:0);
}
void Tick(float Dt){
    if(!Owner) return;
    Clock+=Dt; Meter=0.01+0.99*(0.5+0.5*std::sin(Clock*1.95));
    if(bCourse && Live.Moving){
        const int Steps=FMath::Clamp(int(Dt*120.0),1,bReview?5:200);
        for(int i=0;i<Steps && Live.Moving;i++){
            const GolfCore::Event E=GolfCore::Step(Course,Live,1.0/120.0);
            AirTime+=1.0/120.0;
            if((i&3)==0) Trail.Add(W(Live.P)+FVector(0,0,6));
            if(GolfCore::Final(E)){ OnRest(E); break; }
        }
        if(Trail.Num()>24) Trail.RemoveAt(0,Trail.Num()-24,EAllowShrinking::No);
        UpdateTrail();
    }
    if(HoleWait>0 && !bReview){
        HoleWait-=Dt;
        if(HoleWait<=0){
            HoleI++;
            if(HoleI<3 && LoadHole(Holes[HoleI])){ BuildWorld(); ArmTee(); }
            else { bRound=false; ResultLine=TEXT("ROUND COMPLETE    /    SPACE TO REPLAY"); RefreshText(); HoleI=2; }
        }
    }
    if(!bCourse) return;
    SyncBall();
    static double LastCapture=-1;
    if(Capture.IsValid() && SportsBar::Inside() && !SportsBar::Remote() && Clock-LastCapture>(bActive && bBayView ? 0.066 : 2.0)){
        LastCapture=Clock;
        FVector Eye; FRotator Aim; float Fov=50;
        BehindBall(Eye,Aim,Fov,Live.Moving);
        Capture->SetWorldLocation(Eye); Capture->SetWorldRotation(Aim); Capture->FOVAngle=Fov;
        Capture->CaptureScene();
    }
    if(!bReview) return;
    static double T0=-1; if(T0<0) T0=FPlatformTime::Seconds();
    const double T=FPlatformTime::Seconds()-T0;
    static double Mark=-1;
    auto Shot=[&](bool& Done,const TCHAR* Name){ if(Done) return; Done=true; Mark=T;
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);
        UE_LOG(LogTemp,Display,TEXT("Golf shot %s at %.1fs air %.2f"),Name,T,AirTime);
    };
    if(ReviewFrame==Frame::None && ((T>1.0 && !ShadersBusy()) || T>25)){
        if(!SportsBar::Inside()) SportsBar::Toggle();
        ReviewFrame=Frame::Bay; Mark=T; if(Capture.IsValid()) Capture->CaptureScene();
    }
    if(ReviewFrame==Frame::Bay && T>Mark+1.6) Shot(bBayShot,TEXT("GolfBay.png"));
    if(ReviewFrame==Frame::Bay && bBayShot && T>Mark+0.4){ ReviewFrame=Frame::Tee; Mark=T; Enter(); bBayView=false; }
    if(ReviewFrame==Frame::Tee && T>Mark+1.4) Shot(bTeeShot,TEXT("GolfTee.png"));
    if(ReviewFrame==Frame::Tee && bTeeShot && T>Mark+0.35 && !Live.Moving){ Fire(0.9,0); ReviewFrame=Frame::Chase; Mark=T; }
    if(ReviewFrame==Frame::Chase && Live.Moving && AirTime>0.7 && AirTime<4.0) Shot(bFlightShot,TEXT("GolfFlight.png"));
    if(ReviewFrame==Frame::Chase && !Live.Moving && (bFlightShot || T>Mark+9)){ PlacePutt(); ReviewFrame=Frame::Green; Mark=T; }
    if(ReviewFrame==Frame::Green && T>Mark+1.2) Shot(bGreenShot,TEXT("GolfGreen.png"));
    if(ReviewFrame==Frame::Green && bGreenShot && T>Mark+1.6){ UE_LOG(LogTemp,Display,TEXT("Golf review done")); FPlatformMisc::RequestExit(false); }
}
void Enter(){ if(!bCourse) return; bActive=true; bBayView=true; if(HoleI==0) bRound=true; RefreshText(); }
void Leave(){ bActive=false; bBayView=true; if(!bReview) ReviewFrame=Frame::None; }
bool Active(){ return bActive; }
bool Snap(){ return bActive||ReviewFrame!=Frame::None; }
bool Camera(FVector& Eye,FRotator& Aim,float& Fov){
    if(ReviewFrame==Frame::Bay){ BayBeauty(Eye,Aim,Fov); return true; }
    if(ReviewFrame==Frame::Tee){ BehindBall(Eye,Aim,Fov,false); return true; }
    if(ReviewFrame==Frame::Chase){ BehindBall(Eye,Aim,Fov,true); return true; }
    if(ReviewFrame==Frame::Green){ ClubIdx=GolfCore::Putter; BehindBall(Eye,Aim,Fov,false); return true; }
    if(!bActive) return false;
    if(bBayView && !Live.Moving){ Stand(Eye,Aim,Fov); return true; }
    BehindBall(Eye,Aim,Fov,Live.Moving); return true;
}
FString Hint(){ return TEXT("Left right  aim    /    Up down  club    /    1-4  ball    /    Q E  Callaway or Ping    /    C  bay or course    /    Space  hit    /    Esc  bar"); }
void Draw(AHUD* Hud,UCanvas* Canvas){
    if(!Hud||!Canvas) return;
    const float W=Canvas->SizeX,H=Canvas->SizeY,K=FMath::Min(W/1440.f,H/810.f);
    auto Label=[&](const FString& S,float X,float Y,float Sc,FLinearColor C){ float TW,TH; Hud->GetTextSize(S,TW,TH,nullptr,Sc*K); Hud->DrawText(S,C,X-TW*.5f,Y,nullptr,Sc*K); };
    Hud->DrawRect(FLinearColor(0.004f,0.008f,0.012f,0.8f),W*.5f-460*K,16*K,920*K,92*K);
    Label(HoleLine,W*.5f,24*K,1.05f,FLinearColor(1,.72,.28f));
    Label(ClubLine,W*.5f,50*K,0.95f,FLinearColor(.94,.9,.78f));
    Label(ResultLine,W*.5f,74*K,0.95f,FLinearColor(.45f,1,.7f));
    Label(TEXT("Map © OpenStreetMap contributors  /  ODbL  ·  USGS 3DEP"),W*.5f,H-59*K,.8f,FLinearColor::White);
    if(!Live.Moving){
        Label(FString::Printf(TEXT("%.1f yd to pin   /   %.0f%% power"), GolfCore::Distance(Live.P,Course.Cup())*GolfCore::Yd,Meter*100),W*.5f,134*K,1.f,FLinearColor::White);
        Hud->DrawRect(FLinearColor(0.02f,0.02f,0.02f,0.8f),W*.5f-160*K,116*K,320*K,12*K);
        Hud->DrawRect(FLinearColor(1,.72f,.28f,0.95f),W*.5f-160*K,116*K,320*K*float(Meter),12*K);
    }
}
void AimHold(float Axis,float Dt){ if(!Live.Moving && Axis!=0){AimAng+=double(Axis)*0.45*Dt; UpdateAim();} }
void Club(int Dir){ if(Live.Moving) return; ClubIdx=(ClubIdx+Dir+GolfCore::ClubCount)%GolfCore::ClubCount; RefreshText(); RefreshRack(); }
void Brand(int Dir){ if(Live.Moving) return; SetIdx=(SetIdx+Dir+4)%4; RefreshText(); RefreshRack(); }
void Ball(int Index){ if(Live.Moving||Index<0||Index>3) return; BallIdx=Index; RefreshText(); RefreshRack(); }
void Swing(){ if(!bActive||Live.Moving||HoleWait>0) return; if(!bRound){ HoleI=0; if(LoadHole(7)){BuildWorld(); ArmTee(); bRound=true;} return;} Fire(Meter,0); }
void ToggleView(){ bBayView=!bBayView; }
} // namespace Golf
