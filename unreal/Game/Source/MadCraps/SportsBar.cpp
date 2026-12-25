#include "SportsBar.h"
#include "BarTV.h"
#include "RaceFeed.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MediaTexture.h"
#include "Engine/Texture2D.h"
namespace SportsBar {
// Room is centimetres, floor top at Z=-90. Clear height 400 (13 ft). Plan 14.4 m x 9.6 m.
// A camera at the entrance looking +Y sees +X on its left. The bar is on -X so it cannot cross the screens.
static const FVector Origin(0,-1500,0);
static bool bInside=false; static bool bBuilt=false; static bool bStreamOpen=false;
static float Yaw=28, Pitch=6, Clock=0, BoardClock=9;
static TWeakObjectPtr<UTextRenderComponent> Head,Sub,Cond,StartT,Runners[6],FullLabel;
struct FScreen{ TWeakObjectPtr<UMaterialInstanceDynamic> M; int Ch; };
static TArray<FScreen> Screens;
static TArray<TWeakObjectPtr<UStaticMeshComponent>> SplitScr;
static TArray<TWeakObjectPtr<USceneComponent>> SplitBits, FullBits;
static TWeakObjectPtr<UStaticMeshComponent> FullScr;
static int FullIdx=-1, BigMode=0;
static AActor* Owner=nullptr;

static UStaticMeshComponent* Box(FVector P,FVector Size,FLinearColor C,UMaterialInterface* Mat=nullptr,bool Round=false,FRotator Rot=FRotator::ZeroRotator){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(Origin+P); M->SetRelativeRotation(Rot); M->SetRelativeScale3D(Size/100.0);
    M->SetCastShadow(true);   // Lumen and ray-traced shadows need the bar to actually cast
    if(Mat) M->SetMaterial(0,Mat);
    else if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* D=M->CreateDynamicMaterialInstance(0,Base)){
            D->SetVectorParameterValue(TEXT("Color"),C);
            D->SetScalarParameterValue(TEXT("Roughness"),0.55f);
            D->SetScalarParameterValue(TEXT("Metallic"),0.f);
        }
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
    L->SetRelativeLocation(Origin+P); L->SetLightColor(C); L->SetIntensity(Intensity); L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);   // the room is lit by the lamps; mesh shadows are enough, light shadows blacked the bar out
    L->RegisterComponent();
}
// 16:9 television. Group collects the bezel and the glass so a mode can hide both.
static UStaticMeshComponent* TV(FVector P,float W,float H,UMaterialInterface* Emissive,int Ch,TArray<TWeakObjectPtr<USceneComponent>>* Group,float FaceYaw=0){
    const FRotator Face(0,FaceYaw,0);
    const FVector Nudge=Face.RotateVector(FVector(0,-3.6,0));
    auto* Bezel=Box(P,{W+8,6,H+8},FLinearColor(.012,.012,.016),nullptr,false,Face);
    auto* S=Box(P+Nudge,{W,1.2,H},FLinearColor::Black,Emissive,false,Face);
    if(auto* D=S->CreateDynamicMaterialInstance(0,Emissive)) Screens.Add({D,Ch});
    if(Group){ Group->Add(Bezel); Group->Add(S); }
    return S;
}
// Walnut reads correctly only on panel-sized faces. A single wall-sized cube stretches the veneer across the room.
static void Wainscot(float Fixed,float From,float To,bool AlongY,UMaterialInterface* Walnut,float SkipA=-1e9,float SkipB=-1e9){
    const float PW=72.f, Gap=8.f;
    for(float T=From; T+PW<=To; T+=PW+Gap){
        const float C=T+PW*.5f;
        if(C>SkipA && C<SkipB) continue;
        if(AlongY){
            Box({Fixed,C,-38},{7,PW,92},FLinearColor(.04,.025,.015),Walnut);
            Box({Fixed,C,78},{6,PW,64},FLinearColor(.04,.025,.015),Walnut);
        }else{
            Box({C,Fixed,-38},{PW,7,92},FLinearColor(.04,.025,.015),Walnut);
            Box({C,Fixed,78},{PW,6,64},FLinearColor(.04,.025,.015),Walnut);
        }
    }
}

// ---------------- Darts: 301 against Rico. Board centre is 173 cm above the floor. ----------------
static const FVector BoardC(-704,-260,83);
static const float BoardR=40.f;
static bool bDarts=false; static int YouLeft=301, RicoLeft=301, Thrown=0, TurnStart=301; static float Flight=-1, Sway=0, PauseT=0;
struct FLate{float T; FString Clip;}; static TArray<FLate> Late;
static void Say(const TCHAR* Cat,float Delay){ Late.Add({Delay,FString::Printf(TEXT("guestdt_%s%d"),Cat,FMath::RandRange(0,3))}); }
static float ReplayT=-1; static TArray<FString> Cues; static TWeakObjectPtr<UStaticMeshComponent> LastDart; static FVector HitW;
static bool bOver=false; static FString Msg=TEXT("Space to throw"), LastRico;
static FVector FlyFrom,FlyTo; static TWeakObjectPtr<UStaticMeshComponent> Flying,Marker;
static TArray<TWeakObjectPtr<UStaticMeshComponent>> Stuck;
static TWeakObjectPtr<UTextRenderComponent> TxtYou,TxtRico,TxtMsg;
static const int Sector[20]={20,1,18,4,13,6,10,15,2,17,3,19,7,16,8,11,14,9,12,5};
static int ScoreAt(float U,float V,FString& Label){
    const float R=FMath::Sqrt(U*U+V*V)/BoardR;
    if(R>1.f){ Label=TEXT("miss"); return 0; }
    if(R<.037f){ Label=TEXT("Bullseye"); return 50; }
    if(R<.094f){ Label=TEXT("Outer bull"); return 25; }
    float Ang=FMath::RadiansToDegrees(FMath::Atan2(U,V)); if(Ang<0) Ang+=360.f;
    const int N=Sector[int(FMath::Fmod(Ang+9.f,360.f)/18.f)%20];
    if(R>.953f){ Label=FString::Printf(TEXT("Double %d"),N); return N*2; }
    if(R>.582f&&R<.629f){ Label=FString::Printf(TEXT("Triple %d"),N); return N*3; }
    Label=FString::FromInt(N); return N;
}
static UTexture2D* BoardTexture(){
    const int S=512; UTexture2D* T=UTexture2D::CreateTransient(S,S,PF_B8G8R8A8);
    TArray<FColor> Px; Px.SetNumUninitialized(S*S);
    for(int y=0;y<S;y++) for(int x=0;x<S;x++){
        const float U=-((x+.5f)/S*2-1), V=-(1-(y+.5f)/S*2), R=FMath::Sqrt(U*U+V*V);
        FColor C(22,14,10,255);
        if(R<=1.f){
            float Ang=FMath::RadiansToDegrees(FMath::Atan2(U,V)); if(Ang<0) Ang+=360.f;
            const float A=FMath::Fmod(Ang+9.f,360.f); const int K=int(A/18.f)%20; const float Fr=FMath::Fmod(A,18.f);
            const bool Odd=K&1; const bool Dbl=(R>.953f)||(R>.582f&&R<.629f);
            if(Dbl) C=Odd?FColor(24,130,62):FColor(200,30,34);
            else C=Odd?FColor(228,208,160):FColor(18,16,16);
            if(R<.094f) C=FColor(24,130,62);
            if(R<.037f) C=FColor(200,30,34);
            if(R>.094f&&(Fr<.35f||Fr>17.65f)) C=FColor(170,170,175);
            if(FMath::Abs(R-.953f)<.006f||FMath::Abs(R-.629f)<.006f||FMath::Abs(R-.582f)<.006f||FMath::Abs(R-.094f)<.006f||FMath::Abs(R-.037f)<.004f) C=FColor(170,170,175);
        }else if(R<1.15f) C=FColor(12,9,8,255);
        Px[y*S+x]=C;
    }
    void* D=T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(D,Px.GetData(),Px.Num()*4);
    T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); return T;
}
static void BuildDarts(UMaterialInterface* Emissive,UMaterialInterface* Walnut){
    Box(BoardC+FVector(-6,0,0),{12,108,108},FLinearColor(.02,.015,.012),Walnut);
    UStaticMesh* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* B=NewObject<UStaticMeshComponent>(Owner); B->SetupAttachment(Owner->GetRootComponent());
    B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetStaticMesh(Plane);
    B->SetRelativeLocation(Origin+BoardC+FVector(8,0,0)); B->SetRelativeRotation(FRotator(-90,0,0));
    B->SetRelativeScale3D(FVector(.8f,.8f,.8f)); B->SetCastShadow(false);
    if(auto* D=B->CreateDynamicMaterialInstance(0,Emissive)){ D->SetTextureParameterValue(TEXT("Texture"),BoardTexture()); }
    B->RegisterComponent();
    for(int k=0;k<20;k++){ const float A=FMath::DegreesToRadians(k*18.f);
        Ink(BoardC+FVector(10,-FMath::Sin(A)*BoardR*1.13f,FMath::Cos(A)*BoardR*1.13f),FRotator(0,0,0),FString::FromInt(Sector[k]),5.5f,FColor(240,240,240)); }
    Light(BoardC+FVector(80,0,30),FLinearColor(1,.95,.85),1400,240);
    const FVector Chalk=BoardC+FVector(0,-150,0);
    Box(Chalk+FVector(-4,0,0),{8,16,108},FLinearColor(.12,.07,.03),Walnut);
    Box(Chalk+FVector(2,0,0),{3,104,92},FLinearColor(.02,.035,.03));
    TxtYou=Ink(Chalk+FVector(6,0,24),FRotator(0,0,0),TEXT(""),8,FColor(250,250,250));
    TxtRico=Ink(Chalk+FVector(6,0,6),FRotator(0,0,0),TEXT(""),8,FColor(250,220,150));
    TxtMsg=Ink(Chalk+FVector(6,0,-16),FRotator(0,0,0),TEXT(""),5.5f,FColor(160,230,170));
    Box(BoardC+FVector(237,0,-172),{3,70,1.2},FLinearColor(.72,.55,.18));   // oche, 237 cm
    Marker=Box(BoardC+FVector(14,0,0),{.8,3.2,3.2},FLinearColor(1,.1,.05),nullptr,true); if(Marker.IsValid()) Marker->SetVisibility(false);
}
static void ClearDarts(){ for(auto& D:Stuck) if(D.IsValid()) D->DestroyComponent(); Stuck.Reset(); }
static void NewMatch(){ ClearDarts(); YouLeft=RicoLeft=TurnStart=301; Thrown=0; bOver=false; Msg=TEXT("Space to throw"); LastRico=TEXT(""); }
static void Refresh(){
    auto Set=[](TWeakObjectPtr<UTextRenderComponent>& C,const FString& T){ if(C.IsValid()) C->SetText(FText::FromString(T)); };
    Set(TxtYou,FString::Printf(TEXT("YOU   %d"),YouLeft)); Set(TxtRico,FString::Printf(TEXT("RICO  %d"),RicoLeft));
    Set(TxtMsg,LastRico.IsEmpty()?Msg:Msg+TEXT("  ")+LastRico);
}
static float Gauss(float Sd){ float S=0; for(int i=0;i<6;i++) S+=FMath::FRandRange(-1.f,1.f); return S*Sd*.55f; }
static void RicoTurn(){
    int Start=RicoLeft, Left=RicoLeft; FString Log;
    for(int i=0;i<3;i++){
        float U=Gauss(9.5f),V=Gauss(9.5f); FString L; const bool Aim20=Left>60;
        if(!Aim20&&Left<=40&&Left%2==0){ /* aim at the double */ }
        const int P=ScoreAt(U,V+(Aim20?BoardR*.6f:0),L);
        if(Left-P<0||Left-P==1) { Log=TEXT("Rico busts"); Left=Start; break; }
        Left-=P; if(Left==0){ break; }
    }
    if(Left==0){ RicoLeft=0; bOver=true; Msg=TEXT("Rico checks out. You lose"); LastRico=TEXT(""); }
    else { RicoLeft=Left; LastRico=Log.IsEmpty()?FString::Printf(TEXT("Rico scored %d"),Start-Left):Log; }
}
void Build(AActor* Root){
    if(bBuilt||!Root) return; bBuilt=true; Owner=Root;
    UMaterialInterface* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    UMaterialInterface* Leather=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    UMaterialInterface* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_CasinoCloth.M_CasinoCloth"));
    UMaterialInterface* Emissive=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    UMaterialInterface* Shape=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    const FLinearColor Paint(.055,.032,.024), Brass(.78,.58,.2), Carpet(.09,.012,.02);
    // A finish the ray tracer can actually see. BasicShapeMaterial takes Roughness, Metallic and Specular.
    auto Finish=[&](UStaticMeshComponent* M,float Rough,float Metal,float Spec=0.5f){
        if(!M||!Shape) return;
        if(auto* D=M->CreateDynamicMaterialInstance(0,Shape)){
            D->SetScalarParameterValue(TEXT("Roughness"),Rough);
            D->SetScalarParameterValue(TEXT("Metallic"),Metal);
            D->SetScalarParameterValue(TEXT("Specular"),Spec);
        }
    };
    // Shell. Painted walls, walnut only on panel-sized faces, carpet repeat 22 cm not 1 m.
    Box({0,0,-96},{1440,960,12},Carpet,Cloth);   // the craps cloth, not a flat red slab
    for(int k=-32;k<=32;k++) Box({k*22.f,0,-89.55f},{8,940,.3},FLinearColor(.14,.02,.03));
    for(int k=-21;k<=21;k++) Box({0,k*22.f,-89.4f},{1420,8,.3},FLinearColor(.055,.008,.014));
    Box({0,472,110},{1440,16,400},Paint);
    Box({-712,0,110},{16,960,400},Paint);
    Box({712,0,110},{16,960,400},Paint);
    Box({0,-472,110},{1440,16,400},Paint);
    Box({0,-470,-20},{150,8,230},FLinearColor(.02,.012,.01));          // doorway, 150 x 220
    Box({0,0,316},{1440,960,12},FLinearColor(.03,.02,.018));
    Box({0,430,286},{1440,100,48},FLinearColor(.025,.016,.014));       // soffit over the video wall
    Wainscot(-704,-420,440,true,Walnut,-120,400);   // open behind the bar shelves
    Wainscot(464,-680,-600,false,Walnut);
    Wainscot(464,640,700,false,Walnut);
    for(int k=0;k<3;k++) Box({704,-430+k*130.f,-28},{6,100,100},FLinearColor(.04,.025,.015),Walnut);   // low panels, clear of the booth backs
    Finish(Box({-704,0,12},{4,860,3},Brass),0.22f,1.f,0.8f);
    Finish(Box({704,0,12},{4,860,3},Brass),0.22f,1.f,0.8f);
    Ink({0,-458,130},FRotator(0,90,0),TEXT("THE CASINO"),12,FColor(255,210,120));
    // Video wall. Every picture is 16:9. The pair is 32:9. Single mode is one 16:9 in the same frame, not a stretched portrait.
    const float SW=208.f, SH=117.f;   // 208/117 = 1.778
    Box({20,466,178},{456,8,146},FLinearColor(.01,.01,.012));
    Box({20,462,178},{440,4,132},FLinearColor(.0,.0,.0));
    SplitScr.Add(TV({132,458,178},SW,SH,Emissive,1,&SplitBits));
    SplitScr.Add(TV({-92,458,178},SW,SH,Emissive,2,&SplitBits));
    SplitBits.Add(Box({20,457,178},{6,2,SH},Brass));
    auto* PlateL=Box({132,452,108},{52,2,14},FLinearColor(.01,.01,.012));
    auto* PlateR=Box({-92,452,108},{52,2,14},FLinearColor(.01,.01,.012));
    auto* LabL=Ink({132,448,108},FRotator(0,-90,0),TEXT("TS1"),8,FColor(255,214,130));
    auto* LabR=Ink({-92,448,108},FRotator(0,-90,0),TEXT("TS2"),8,FColor(255,214,130));
    SplitBits.Add(PlateL); SplitBits.Add(PlateR); SplitBits.Add(LabL); SplitBits.Add(LabR);
    FullScr=TV({20,458,178},SW,SH,Emissive,1,&FullBits); FullIdx=Screens.Num()-1; FullScr->SetVisibility(false);
    for(auto& W:FullBits) if(W.IsValid()) W->SetVisibility(false);
    auto* PlateF=Box({20,452,108},{52,2,14},FLinearColor(.01,.01,.012)); PlateF->SetVisibility(false); FullBits.Add(PlateF);
    FullLabel=Ink({20,448,108},FRotator(0,-90,0),TEXT("TS1"),8,FColor(255,214,130)); FullLabel->SetVisibility(false); FullBits.Add(FullLabel);
    Ink({20,376,286},FRotator(0,-90,0),TEXT("SPORTS BAR"),20,FColor(255,78,128));   // on the soffit, clear of the pictures
    Box({20,384,286},{240,4,28},FLinearColor(.03,.01,.02));
    // Race board under the pictures. Text sits in front of the panel (Y 448 vs panel face 453) or the panel hides it.
    Box({20,456,52},{440,6,78},FLinearColor(.012,.02,.028));
    Box({20,460,52},{452,4,86},Brass);
    // Same facing as the TS1 and TS2 plates, which read correctly from the entrance.
    Head=Ink({20,448,78},FRotator(0,-90,0),TEXT("BETMAN TV"),16,FColor(255,210,120));
    Sub=Ink({20,448,56},FRotator(0,-90,0),TEXT("Race information loading"),11,FColor(240,240,240));
    Cond=Ink({20,448,40},FRotator(0,-90,0),TEXT(""),9,FColor(160,200,255));
    StartT=Ink({20,448,26},FRotator(0,-90,0),TEXT(""),9,FColor(160,255,170));
    for(int i=0;i<6;i++) Runners[i]=Ink({i<3?-150:150,448,12-(i%3)*12.f},FRotator(0,-90,0),TEXT(""),8,FColor(235,235,235));
    BarTV::Start(Owner,1); BarTV::Start(Owner,2); bStreamOpen=true;
    // Feature tank on the back wall, long axis along X so the existing school stays inside the glass.
    // Water column Z 90-220. Fish offset in Pit.cpp must match this centre.
    {
        const float CX=-430, CY=448, CZ=155;
        Box({CX,CY,CZ-78},{330,46,16},Paint,Walnut);                              // base under the full tank
        Finish(Box({CX,CY,CZ-68},{322,42,4},Brass),0.2f,1.f,0.85f);
        auto* Water=Box({CX,CY+16,CZ},{304,6,140},FLinearColor(.02,.16,.24));
        if(auto* D=Water->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),FLinearColor(.02,.16,.24)); D->SetScalarParameterValue(TEXT("Roughness"),0.35f); }
        auto* EndL=Box({CX-156,CY,CZ},{8,40,140},FLinearColor(.02,.12,.18));
        if(auto* D=EndL->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),FLinearColor(.02,.12,.18)); D->SetScalarParameterValue(TEXT("Roughness"),0.3f); }
        auto* EndR=Box({CX+156,CY,CZ},{8,40,140},FLinearColor(.02,.12,.18));
        if(auto* D=EndR->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),FLinearColor(.02,.12,.18)); D->SetScalarParameterValue(TEXT("Roughness"),0.3f); }
        Box({CX,CY,CZ-64},{300,36,8},FLinearColor(.72,.62,.4));
        Box({CX-100,CY,CZ-50},{40,24,20},FLinearColor(.16,.14,.12));
        Box({CX+80,CY+2,CZ-48},{48,26,24},FLinearColor(.14,.12,.11));
        const FLinearColor Cor[4]={FLinearColor(.85,.28,.22),FLinearColor(.9,.5,.18),FLinearColor(.55,.22,.62),FLinearColor(.2,.55,.42)};
        for(int k=0;k<6;k++){
            const float X=CX-110+k*42.f, H=16.f+(k%3)*7.f;
            Box({X,CY,CZ-60+H*.5f},{6,6,H},Cor[k%4],nullptr,true);
        }
        Box({CX,CY,CZ+66},{308,40,3},FLinearColor(.08,.16,.24),Emissive);
        Light({CX,CY-30,CZ+10},FLinearColor(.45,.7,.95),700,240);
    }
    // Bar: 107 cm to the top, 62 cm deep, stools at 76 cm. It sits on the side wall, out of the screen sightline.
    Box({-630,160,-39},{62,500,102},Paint,Walnut);
    Box({-630,160,14.5},{76,516,5},Paint,Walnut);
    Box({-596,160,16},{8,500,4},FLinearColor(.16,.04,.03),Leather);
    Finish(Box({-592,160,-68},{5,490,4},Brass),0.2f,1.f,0.85f);
    for(int k=0;k<7;k++){
        const float Y=-40.f+k*62.f;
        Finish(Box({-575,Y,-55.5},{9,9,69},Brass,nullptr,true),0.25f,1.f,0.8f);
        Finish(Box({-575,Y,-70},{28,28,2},Brass,nullptr,true),0.25f,1.f,0.8f);
        Box({-575,Y,-17.5},{36,36,7},FLinearColor(.18,.045,.03),Leather,true);
        Finish(Box({-575,Y,-12},{30,30,2},Brass,nullptr,true),0.25f,1.f,0.8f);
    }
    for(int s=0;s<2;s++){
        const float Z=s?92.f:48.f;
        Box({-700,160,Z},{16,420,4},Paint,Walnut);
        const FLinearColor Bottle[4]={FLinearColor(.62,.38,.08),FLinearColor(.08,.32,.14),FLinearColor(.55,.08,.1),FLinearColor(.75,.7,.55)};
        for(int k=0;k<12;k++){
            const FVector B(-692,160-190+k*34.f,Z+16);
            auto* Body=Box(B,{6.5,6.5,24},Bottle[k%4],nullptr,true);
            if(auto* D=Body->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),Bottle[k%4]); D->SetScalarParameterValue(TEXT("Roughness"),0.18f); D->SetScalarParameterValue(TEXT("Specular"),0.8f); }
            auto* Neck=Box(B+FVector(0,0,16),{2.4,2.4,8},Bottle[k%4],nullptr,true);
            if(auto* D=Neck->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),Bottle[k%4]); D->SetScalarParameterValue(TEXT("Roughness"),0.3f); }
        }
    }
    Box({-698,160,158},{6,260,28},FLinearColor(.05,.01,.02));                 // between the bottles and the lights
    Ink({-692,160,158},FRotator(0,0,0),TEXT("SPORTS BAR"),16,FColor(255,70,120));
    Light({-640,160,250},FLinearColor(1,.55,.4),2400,420);
    for(int i=0;i<4;i++){
        const float Y=-10.f+i*110.f;
        Finish(Box({-610,Y,268},{2.2,2.2,64},Brass,nullptr,true),0.2f,1.f,0.85f);
        Box({-610,Y,234},{24,24,3},FLinearColor(1,.82,.5),Emissive,true);
        Light({-610,Y,200},FLinearColor(1,.82,.62),2200,340);
    }
    // Booths. Seat top 46 cm, table top 76 cm, back 110 cm. Not crates.
    for(int k=0;k<4;k++){
        const float Y=-140.f+k*150.f;
        Box({668,Y,-8},{10,132,150},FLinearColor(.15,.035,.03),Leather);
        Box({646,Y,-62},{36,128,12},FLinearColor(.16,.04,.03),Leather);
        Box({600,Y,-48},{64,64,8},Paint,Walnut);
        Finish(Box({600,Y,-69},{6,6,42},Brass,nullptr,true),0.25f,1.f,0.8f);
    }
    TV({688,-300,200},200,112,Emissive,1,nullptr,90.f);   // 16:9, bottom 234 cm above the floor, clear of the booths
    Box({682,-300,140},{214,4,8},Brass,nullptr,false,FRotator(0,90,0));
    Ink({676,-300,140},FRotator(0,180,0),TEXT("TRACKSIDE"),7,FColor(255,214,130));
    // Two high-tops so the floor is a room, not a void. Top at 107 cm.
    for(int k=0;k<2;k++){
        const float Y=20.f+k*170.f;
        Finish(Box({210,Y,-20},{8,8,140},Brass,nullptr,true),0.22f,1.f,0.85f);
        Box({210,Y,15},{68,68,4},Paint,Walnut);
        Finish(Box({210,Y,-68},{36,36,2},Brass,nullptr,true),0.22f,1.f,0.85f);
    }
    Light({20,200,250},FLinearColor(1,.86,.68),5200,900);
    Light({-200,0,260},FLinearColor(.72,.8,1),1800,640);
    Light({400,300,250},FLinearColor(1,.74,.5),1600,560);
    Light({-500,160,160},FLinearColor(1,.8,.6),1600,420);   // over the counter, so the walnut reads
    BuildDarts(Emissive,Walnut);
}
bool Inside(){ return bInside; }
void Toggle(){ bDarts=false; bInside=!bInside; if(bInside){ Yaw=28; Pitch=6; } }
void Leave(){ bInside=false; bDarts=false; }
bool Darts(){ return bDarts; }
void DartsToggle(){ bDarts=!bDarts; if(bDarts&&(bOver||Thrown==0)) NewMatch(); if(Marker.IsValid()) Marker->SetVisibility(bDarts); Refresh(); }
static FVector Hit;
bool Replaying(){ return bDarts&&ReplayT>=0; }
bool TakeCue(FString& C){ if(Cues.IsEmpty()) return false; C=Cues[0]; Cues.RemoveAt(0); return true; }
void Throw(){
    if(!bDarts||Flight>=0||PauseT>0||ReplayT>=0) return;
    if(bOver){ NewMatch(); Refresh(); return; }
    Hit=FVector(0,FMath::Sin(Clock*1.7f)*30.f+Gauss(2.2f),FMath::Sin(Clock*2.3f+1.f)*24.f+Gauss(2.2f));
    FlyFrom=Origin+BoardC+FVector(230,0,-48); FlyTo=Origin+BoardC+FVector(12,Hit.Y,Hit.Z); Flight=0;
    auto* D=Box({0,0,0},{16,1.4,1.4},FLinearColor(.75,.75,.8)); Flying=D; Stuck.Add(D);
}
FVector Eye(){
    if(bDarts&&ReplayT>=0) return HitW+FVector(70,-85,8);
    if(bDarts) return Origin+BoardC+FVector(230,0,-18);
    return Origin+FVector(20,-210,68);
}
FVector Aim(){
    if(bDarts&&ReplayT>=0) return HitW+FVector(-30,0,0);
    if(bDarts) return Origin+BoardC;
    return Eye()+FRotator(Pitch,Yaw+90,0).Vector()*520.f;
}
void Look(float dY,float dP){ Yaw=FMath::Clamp(Yaw+dY,-110.f,110.f); Pitch=FMath::Clamp(Pitch+dP,-18.f,22.f); }
void LookAt(float Y,float P){ Yaw=Y; Pitch=P; }
void Channel(){
    BigMode=(BigMode+1)%3; const bool Split=BigMode==0;
    if(FullScr.IsValid()) FullScr->SetVisibility(!Split);
    for(auto& W:SplitScr) if(W.IsValid()) W->SetVisibility(Split);
    for(auto& W:SplitBits) if(W.IsValid()) W->SetVisibility(Split);
    for(auto& W:FullBits) if(W.IsValid()) W->SetVisibility(!Split);
    if(Screens.IsValidIndex(FullIdx)) Screens[FullIdx].Ch=BigMode==2?2:1;
    if(FullLabel.IsValid()) FullLabel->SetText(FText::FromString(BigMode==2?TEXT("TS2"):TEXT("TS1")));
    BarTV::Hear(BigMode==2?2:1);
}
FString Hint(){ if(bDarts) return TEXT("Space  throw (stop the red dot)   /   D  back to bar   /   B  leave bar   /   301 double-out not required   /   M  sound"); return TEXT("Esc  back to floor   /   B  leave bar   /   Arrows  look   /   D  darts   /   T  big screen: split, TS1, TS2   /   N  next race   /   M  sound   /   F1  hide"); }
void Tick(float Dt){
    if(!bBuilt) return;
    Clock+=Dt; BoardClock+=Dt;
    for(int i=Late.Num()-1;i>=0;i--){ Late[i].T-=Dt; if(Late[i].T<=0){ Cues.Add(Late[i].Clip); Late.RemoveAt(i); } }
    if(bDarts){
        if(Marker.IsValid()&&ReplayT<0){ Marker->SetRelativeLocation(Origin+BoardC+FVector(14,FMath::Sin(Clock*1.7f)*30.f,FMath::Sin(Clock*2.3f+1.f)*24.f)); Marker->SetVisibility(Flight<0&&PauseT<=0&&!bOver); }
        if(ReplayT>=0&&Marker.IsValid()) Marker->SetVisibility(false);
        if(PauseT>0){ PauseT-=Dt; if(PauseT<=0&&!bOver){ RicoTurn(); if(bOver) Cues.Add(TEXT("dt_ricowin")); else Msg=TEXT("Your turn"); Thrown=0; TurnStart=YouLeft; Refresh(); } }
        if(ReplayT>=0){
            ReplayT+=Dt; const float T=FMath::Clamp(ReplayT/.55f,0.f,1.f);
            if(LastDart.IsValid()){ FVector P=FMath::Lerp(FlyFrom,FlyTo,T); P.Z+=FMath::Sin(T*PI)*14.f; if(T>=1.f) P=FlyTo-FVector(2,0,0); LastDart->SetRelativeLocation(P); }
            if(ReplayT>1.7f){ ReplayT=-1; if(Thrown>=3&&!bOver){ PauseT=1.6f; LastRico=TEXT("Rico steps up"); Cues.Add(TEXT("dt_rico")); Say(TEXT("rico"),2.2f); } }
        }
        if(Flight>=0){
            Flight+=Dt/.35f;
            if(Flying.IsValid()){
                const float T=FMath::Min(Flight,1.f); FVector P=FMath::Lerp(FlyFrom,FlyTo,T); P.Z+=FMath::Sin(T*PI)*14.f;
                Flying->SetRelativeLocation(P);
            }
            if(Flight>=1.f){
                Flight=-1; FString L; const int Pts=ScoreAt(-Hit.Y,Hit.Z,L); Thrown++;
                if(Flying.IsValid()){ Flying->SetRelativeLocation(FlyTo-FVector(2,0,0)); LastDart=Flying; }
                Cues.Add(TEXT("sfx:knock"));
                const int After=YouLeft-Pts; bool Bust=false;
                if(After<0||After==1){ Bust=true; YouLeft=TurnStart; Msg=FString::Printf(TEXT("%s: BUST"),*L); Thrown=3; Cues.Add(TEXT("dt_bust")); }
                else { YouLeft=After; Msg=FString::Printf(TEXT("%s  %d"),*L,Pts);
                    if(After==0){ bOver=true; Msg=TEXT("GAME SHOT! You win. Space = rematch"); Cues.Add(TEXT("dt_shot")); }
                    else Cues.Add(Pts==50?TEXT("dt_bull"):Pts==25?TEXT("dt_outer"):Pts==0?TEXT("dt_miss"):FString::Printf(TEXT("dt_%d"),Pts)); }
                (void)Bust; HitW=FlyTo; ReplayT=0;
                if(After==0) Say(TEXT("shot"),1.4f); else if(Bust) Say(TEXT("bust"),1.2f);
                else if(Pts==50) Say(TEXT("bull"),1.3f); else if(L.StartsWith(TEXT("Triple"))) Say(TEXT("tre"),1.3f);
                else if(L.StartsWith(TEXT("Double"))) Say(TEXT("dbl"),1.3f); else if(Pts==0) Say(TEXT("miss"),1.0f);
                else if(Pts>=40) Say(TEXT("big"),1.3f); else if(Pts<=5) Say(TEXT("low"),1.2f);
                Refresh();
            }
        }
    }
    BarTV::Tick(Dt);
    for(auto& S:Screens) if(S.M.IsValid()) if(UMediaTexture* Tex=BarTV::Texture(S.Ch)) S.M->SetTextureParameterValue(TEXT("Texture"),Tex);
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
