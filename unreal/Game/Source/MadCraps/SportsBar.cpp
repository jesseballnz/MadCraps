#include "SportsBar.h"
#include "BarTV.h"
#include "RaceFeed.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MediaTexture.h"
namespace SportsBar {
static const FVector Origin(0,-1500,0);          // far from the casino shell, like the poker and roulette rooms
static bool bInside=false; static bool bBuilt=false; static bool bStreamOpen=false;
static float Yaw=0, Pitch=-4, Clock=0, BoardClock=9;
static TWeakObjectPtr<UTextRenderComponent> Head,Sub,Cond,StartT,Runners[6],Clockwall;
static TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Screens;
static AActor* Owner=nullptr;

static UStaticMeshComponent* Box(FVector P,FVector Size,FLinearColor C,UMaterialInterface* Mat=nullptr,bool Round=false){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(Origin+P); M->SetRelativeScale3D(Size/100.0); M->SetCastShadow(false);
    if(Mat) M->SetMaterial(0,Mat);
    else if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* D=M->CreateDynamicMaterialInstance(0,Base)) D->SetVectorParameterValue(TEXT("Color"),C);
    M->RegisterComponent();
    return M;
}
static UTextRenderComponent* Ink(FVector P,FRotator R,const FString& T,float Size,FColor C,bool Left=false){
    auto* L=NewObject<UTextRenderComponent>(Owner);
    L->SetupAttachment(Owner->GetRootComponent());
    L->SetRelativeLocation(Origin+P); L->SetRelativeRotation(R);
    L->SetHorizontalAlignment(Left?EHTA_Left:EHTA_Center); L->SetVerticalAlignment(EVRTA_TextCenter);
    L->SetTextRenderColor(C); L->SetWorldSize(Size); L->SetText(FText::FromString(T));
    L->SetCollisionEnabled(ECollisionEnabled::NoCollision); L->SetCastShadow(false);
    L->RegisterComponent();
    return L;
}
static void Light(FVector P,FLinearColor C,float Intensity=2600,float Radius=700){
    auto* L=NewObject<UPointLightComponent>(Owner); L->SetupAttachment(Owner->GetRootComponent());
    L->SetRelativeLocation(Origin+P); L->SetLightColor(C); L->SetIntensity(Intensity); L->SetAttenuationRadius(Radius); L->SetCastShadows(false);
    L->RegisterComponent();
}
// A television: black bezel plus a screen that shows the live Trackside texture.
static void TV(FVector P,float W,float H,UMaterialInterface* Emissive){
    Box(P,{W+6,4,H+6},FLinearColor(.01,.01,.012));
    auto* S=Box(P+FVector(0,-2.6,0),{W,.8,H},FLinearColor::Black,Emissive);
    if(auto* D=S->CreateDynamicMaterialInstance(0,Emissive)){ Screens.Add(D); }
}
void Build(AActor* Root){
    if(bBuilt||!Root) return; bBuilt=true; Owner=Root;
    UMaterialInterface* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    UMaterialInterface* Leather=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    UMaterialInterface* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_CasinoCloth.M_CasinoCloth"));
    UMaterialInterface* Emissive=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    const FLinearColor Dark(.02,.015,.015),Brass(.78,.55,.16),Green(.01,.13,.07);
    // Shell: 1100 wide, 900 deep, 330 high. Door side faces the casino (-Y).
    Box({0,0,-94},{1100,900,8},FLinearColor(.075,.008,.015));               // carpet
    for(int k=-5;k<=5;k++) Box({k*100.,0,-89.6},{44,880,.3},FLinearColor(.12,.02,.03));   // woven stripes
    for(int k=-4;k<=4;k++) Box({0,k*100.,-89.5},{1080,22,.3},FLinearColor(.10,.012,.022));
    Box({0,450,60},{1100,20,330},Dark,Walnut);                              // back wall panelling
    Box({-550,0,60},{20,900,330},Dark,Walnut);
    Box({550,0,60},{20,900,330},Dark,Walnut);
    Box({0,0,225},{1100,900,10},FLinearColor(.03,.02,.02));                // ceiling
    Box({0,-450,60},{1100,20,330},Dark,Walnut);
    Box({0,-449,-40},{240,6,150},FLinearColor(.015,.01,.01));              // doorway back to the casino
    Ink({0,-438,120},FRotator(0,90,0),TEXT("THE CASINO"),14,FColor(255,210,120));
    Box({0,449,-30},{1100,6,18},Brass);                                     // brass rail along the wall
    // Bar counter (left wall to centre), varnished walnut with leather arm rail.
    Box({-300,160,-42},{420,70,96},Dark,Walnut);
    Box({-300,160,10},{440,90,8},Dark,Walnut);
    Box({-300,125,14},{430,24,6},FLinearColor(.18,.05,.03),Leather);
    Box({-300,320,70},{420,18,240},Dark,Walnut);                           // back bar
    for(int k=0;k<14;k++) Box({-480+k*28,310,40+(k%3)*30},{7,7,26},FLinearColor(.7+.02*k,.45,.1),nullptr,true); // bottles
    for(int k=0;k<7;k++){ Box({-470+k*55,92,-40},{26,26,6},Brass,nullptr,true); Box({-470+k*55,92,-62},{4,4,60},Brass,nullptr,true); Box({-470+k*55,92,-26},{30,30,10},FLinearColor(.25,.04,.03),Leather,true); }
    // Tables and chairs in the middle: leather booths down the right wall.
    for(int k=0;k<4;k++){
        Box({440,-150+k*140,-55},{110,80,34},FLinearColor(.2,.04,.03),Leather);
        Box({490,-150+k*140,-20},{12,100,90},FLinearColor(.2,.04,.03),Leather);
        Box({380,-150+k*140,-50},{70,70,8},Dark,Walnut);
    }
    // Screens: two TVs on the back wall, one big screen, plus the BETMAN race board.
    TV({-400,436,80},210,118,Emissive);
    TV({400,436,80},210,118,Emissive);
    TV({0,436,40},400,225,Emissive);
    Box({0,442,-80},{410,10,10},Brass);
    Ink({0,-448,10},FRotator(0,90,0),TEXT(""),1,FColor::White);
    // BETMAN race board: native text, fed by RaceFeed. Information only; no odds.
    Box({0,432,177},{700,3,60},FLinearColor(.01,.02,.03));
    Head=Ink({-330,424,190},FRotator(0,-90,0),TEXT("BETMAN TV"),16,FColor(255,210,120),true);
    Sub=Ink({-330,424,166},FRotator(0,-90,0),TEXT(""),11,FColor(240,240,240),true);
    Cond=Ink({100,424,190},FRotator(0,-90,0),TEXT(""),10,FColor(160,200,255),true);
    StartT=Ink({100,424,166},FRotator(0,-90,0),TEXT(""),10,FColor(160,255,170),true);
    Light({0,380,150},FLinearColor(1,.75,.45),3200,900);
    Light({-300,100,120},FLinearColor(1,.62,.3),2400,700);
    Light({300,0,150},FLinearColor(.5,.62,1),1800,800);
    // The race list: runners 1-6 on a second board under the TVs.
    Box({0,432,-52},{700,3,52},FLinearColor(.01,.02,.03));
    for(int i=0;i<6;i++) Runners[i]=Ink({-330+(i%3)*230,424,-40-(i/3)*22},FRotator(0,-90,0),TEXT(""),9,FColor(235,235,235),true);
    // Neon sign and mounted shirts and pennants along the left wall.
    Box({-536,-20,120},{4,300,50},FLinearColor(.0,.0,.0));
    Ink({-531,-20,120},FRotator(0,0,0),TEXT("SPORTS BAR"),30,FColor(255,70,110));
    Light({-500,-20,120},FLinearColor(1,.15,.35),2200,520);
}
bool Inside(){ return bInside; }
void Toggle(){ bInside=!bInside; if(bInside){ Yaw=0; Pitch=-4; } }
void Leave(){ bInside=false; }
FVector Eye(){ return Origin+FVector(0,-380,95); }
FVector Aim(){
    const FRotator R(Pitch,Yaw+90,0);
    return Eye()+R.Vector()*400.;
}
void Look(float dY,float dP){ Yaw=FMath::Clamp(Yaw+dY,-70.f,70.f); Pitch=FMath::Clamp(Pitch+dP,-25.f,25.f); }
FString Hint(){ return TEXT("Esc  back to floor   /   B  leave bar   /   Arrows  look   /   N  next race   /   M  sound   /   F1  hide"); }
void Tick(float Dt){
    if(!bBuilt) return;
    Clock+=Dt; BoardClock+=Dt;
    if(bInside&&!bStreamOpen){ bStreamOpen=true; if(!BarTV::Playing()) BarTV::Start(Owner,1); }
    if(UMediaTexture* Tex=BarTV::Texture()) for(auto& S:Screens) if(S.IsValid()) S->SetTextureParameterValue(TEXT("Texture"),Tex);
    if(BoardClock>=1.f){
        BoardClock=0;
        const auto& B=RaceFeed::Board();
        auto Set=[](TWeakObjectPtr<UTextRenderComponent>& C,const FString& T){ if(C.IsValid()) C->SetText(FText::FromString(T)); };
        if(!B.bValid){
            Set(Sub,B.Message); Set(Cond,TEXT("")); Set(StartT,TEXT(""));
            for(auto& R:Runners) Set(R,TEXT(""));
        }else{
            Set(Head,FString::Printf(TEXT("BETMAN TV   %s"),*B.Heading)); Set(Sub,B.Description);
            Set(Cond,B.Conditions); Set(StartT,B.StartAndStatus);
            for(int i=0;i<6;i++) Set(Runners[i],i<B.Runners.Num()?FString::Printf(TEXT("%d  %s%s"),B.Runners[i].Number,*B.Runners[i].Name,B.Runners[i].Unconfirmed?TEXT(" ?"):TEXT("")):FString());
        }
    }
}
}
