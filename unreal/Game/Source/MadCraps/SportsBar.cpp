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
#include "Engine/Texture2D.h"
namespace SportsBar {
static const FVector Origin(0,-1500,0);          // far from the casino shell, like the poker and roulette rooms
static bool bInside=false; static bool bBuilt=false; static bool bStreamOpen=false;
static float Yaw=0, Pitch=-4, Clock=0, BoardClock=9;
static TWeakObjectPtr<UTextRenderComponent> Head,Sub,Cond,StartT,Runners[6],Clockwall;
struct FScreen{ TWeakObjectPtr<UMaterialInstanceDynamic> M; int Ch; };
static TArray<FScreen> Screens; static TArray<TWeakObjectPtr<UStaticMeshComponent>> SplitScr; static TWeakObjectPtr<UStaticMeshComponent> FullScr; static int FullIdx=-1, BigMode=0;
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
static UStaticMeshComponent* TV(FVector P,float W,float H,UMaterialInterface* Emissive,int Ch=1){
    Box(P,{W+6,4,H+6},FLinearColor(.01,.01,.012));
    auto* S=Box(P+FVector(0,-2.6,0),{W,.8,H},FLinearColor::Black,Emissive);
    if(auto* D=S->CreateDynamicMaterialInstance(0,Emissive)){ Screens.Add({D,Ch}); }
    return S;
}

// ---------------- Darts: 301 against Rico. Aim marker sways; Space throws. ----------------
static const FVector BoardC(-536,-250,40);      // board centre on the left wall
static const float BoardR=40.f;                   // board radius, cm (real 22.5, enlarged to read from the oche)
static bool bDarts=false; static int YouLeft=301, RicoLeft=301, Thrown=0, TurnStart=301; static float Flight=-1, Sway=0, PauseT=0;
struct FLate{float T; FString Clip;}; static TArray<FLate> Late;
static void Say(const TCHAR* Cat,float Delay){ Late.Add({Delay,FString::Printf(TEXT("guestdt_%s%d"),Cat,FMath::RandRange(0,3))}); }
static float ReplayT=-1; static TArray<FString> Cues; static TWeakObjectPtr<UStaticMeshComponent> LastDart; static FVector HitW;
static bool bOver=false; static FString Msg=TEXT("Space to throw"), LastRico;
static FVector FlyFrom,FlyTo; static TWeakObjectPtr<UStaticMeshComponent> Flying,Marker;
static TArray<TWeakObjectPtr<UStaticMeshComponent>> Stuck;
static TWeakObjectPtr<UTextRenderComponent> TxtYou,TxtRico,TxtMsg;
static const int Sector[20]={20,1,18,4,13,6,10,15,2,17,3,19,7,16,8,11,14,9,12,5};
static int ScoreAt(float U,float V,FString& Label){          // U right, V up, cm from centre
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
        FColor C(22,14,10,255);                                   // surround
        if(R<=1.f){
            float Ang=FMath::RadiansToDegrees(FMath::Atan2(U,V)); if(Ang<0) Ang+=360.f;
            const float A=FMath::Fmod(Ang+9.f,360.f); const int K=int(A/18.f)%20; const float Fr=FMath::Fmod(A,18.f);
            const bool Odd=K&1; const bool Dbl=(R>.953f)||(R>.582f&&R<.629f);
            if(Dbl) C=Odd?FColor(24,130,62):FColor(200,30,34);
            else C=Odd?FColor(228,208,160):FColor(18,16,16);
            if(R<.094f) C=FColor(24,130,62);
            if(R<.037f) C=FColor(200,30,34);
            if(R>.094f&&(Fr<.35f||Fr>17.65f)) C=FColor(170,170,175);     // sector wires
            if(FMath::Abs(R-.953f)<.006f||FMath::Abs(R-.629f)<.006f||FMath::Abs(R-.582f)<.006f||FMath::Abs(R-.094f)<.006f||FMath::Abs(R-.037f)<.004f) C=FColor(170,170,175);
        }else if(R<1.15f) C=FColor(12,9,8,255);
        Px[y*S+x]=C;
    }
    void* D=T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(D,Px.GetData(),Px.Num()*4);
    T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); return T;
}
static void BuildDarts(UMaterialInterface* Emissive,UMaterialInterface* Walnut){
    Box({-533,BoardC.Y,BoardC.Z},{14,118,118},FLinearColor(.02,.015,.012),Walnut);           // wooden surround
    UStaticMesh* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* B=NewObject<UStaticMeshComponent>(Owner); B->SetupAttachment(Owner->GetRootComponent());
    B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetStaticMesh(Plane);
    B->SetRelativeLocation(Origin+FVector(-525.5,BoardC.Y,BoardC.Z)); B->SetRelativeRotation(FRotator(-90,0,0));
    B->SetRelativeScale3D(FVector(.8f,.8f,.8f)); B->SetCastShadow(false);
    if(auto* D=B->CreateDynamicMaterialInstance(0,Emissive)){ D->SetTextureParameterValue(TEXT("Texture"),BoardTexture()); }
    B->RegisterComponent();
    for(int k=0;k<20;k++){ const float A=FMath::DegreesToRadians(k*18.f);
        Ink({-525,BoardC.Y-FMath::Sin(A)*BoardR*1.13f,BoardC.Z+FMath::Cos(A)*BoardR*1.13f},FRotator(0,0,0),FString::FromInt(Sector[k]),5.5f,FColor(240,240,240)); }
    Light({-440,BoardC.Y,BoardC.Z+30},FLinearColor(1,.95,.85),1800,260);
    Box({-538,-370,40},{6,110,90},FLinearColor(.02,.03,.025));                              // chalkboard
    Box({-537,-370,40},{4,118,98},FLinearColor(.12,.07,.03),Walnut);
    Box({-535,-370,40},{2,106,86},FLinearColor(.02,.03,.025));
    TxtYou=Ink({-533,-370,64},FRotator(0,0,0),TEXT(""),9,FColor(250,250,250));
    TxtRico=Ink({-533,-370,44},FRotator(0,0,0),TEXT(""),9,FColor(250,220,150));
    TxtMsg=Ink({-533,-370,22},FRotator(0,0,0),TEXT(""),6,FColor(160,230,170));
    Marker=Box({-524,BoardC.Y,BoardC.Z},{.8,4,4},FLinearColor(1,.1,.05),nullptr,true); if(Marker.IsValid()) Marker->SetVisibility(false);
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
    Box({-340,-425,70},{300,18,240},Dark,Walnut);                           // back bar
    for(int k=0;k<14;k++) Box({-490+k*21,-415,40+(k%3)*30},{7,7,26},FLinearColor(.7+.02*k,.45,.1),nullptr,true); // bottles
    for(int k=0;k<7;k++){ Box({-470+k*55,92,-40},{26,26,6},Brass,nullptr,true); Box({-470+k*55,92,-62},{4,4,60},Brass,nullptr,true); Box({-470+k*55,92,-26},{30,30,10},FLinearColor(.25,.04,.03),Leather,true); }
    // Tables and chairs in the middle: leather booths down the right wall.
    for(int k=0;k<4;k++){
        Box({440,-150+k*140,-55},{110,80,34},FLinearColor(.2,.04,.03),Leather);
        Box({490,-150+k*140,-20},{12,100,90},FLinearColor(.2,.04,.03),Leather);
        Box({380,-150+k*140,-50},{70,70,8},Dark,Walnut);
    }
    // Screens: two TVs on the back wall, one big screen, plus the BETMAN race board.
    TV({400,436,80},210,118,Emissive);
    // Centre screen: TS1 | TS2 multiview.
    Box({0,436,40},{410,4,231},FLinearColor(.01,.01,.012));
    SplitScr.Add(TV({100,435,40},196,220,Emissive,1)); SplitScr.Add(TV({-100,435,40},196,220,Emissive,2));
    FullScr=TV({0,435,40},396,220,Emissive,1); FullIdx=Screens.Num()-1; FullScr->SetVisibility(false);
    Ink({96,430,-72},FRotator(0,-90,0),TEXT("TS1"),9,FColor(255,210,120));
    Ink({-96,430,-72},FRotator(0,-90,0),TEXT("TS2"),9,FColor(255,210,120));
    Box({0,442,-80},{410,10,10},Brass);
    Ink({0,-448,10},FRotator(0,90,0),TEXT(""),1,FColor::White);
    // BETMAN race board: native text, fed by RaceFeed. Information only; no odds.
    Box({0,432,177},{700,3,60},FLinearColor(.01,.02,.03));
    Head=Ink({330,424,190},FRotator(0,-90,0),TEXT("BETMAN TV"),16,FColor(255,210,120),true);
    Sub=Ink({330,424,166},FRotator(0,-90,0),TEXT(""),11,FColor(240,240,240),true);
    Cond=Ink({-60,424,190},FRotator(0,-90,0),TEXT(""),10,FColor(160,200,255),true);
    StartT=Ink({-60,424,166},FRotator(0,-90,0),TEXT(""),10,FColor(160,255,170),true);
    Light({0,380,150},FLinearColor(1,.75,.45),3200,900);
    Light({-300,100,120},FLinearColor(1,.62,.3),2400,700);
    Light({300,0,150},FLinearColor(.5,.62,1),1800,800);
    // The race list: runners 1-6 on a second board under the TVs.
    Box({0,432,-101},{700,3,48},FLinearColor(.01,.02,.03));
    for(int i=0;i<6;i++) Runners[i]=Ink({330-(i%3)*230,424,-89-(i/3)*22},FRotator(0,-90,0),TEXT(""),9,FColor(235,235,235),true);
    // Neon sign and mounted shirts and pennants along the left wall.
    Box({-536,-20,120},{4,300,50},FLinearColor(.0,.0,.0));
    Ink({-531,-20,120},FRotator(0,0,0),TEXT("SPORTS BAR"),30,FColor(255,70,110));
    Light({-500,-20,120},FLinearColor(1,.15,.35),2200,520);
    // Built-in aquarium at the far end of the back wall, above counter height. Fish come from Aquarium::PopulateBar.
    {
        const float CX=-395, Z=45;
        Box({CX,408,Z-68},{286,70,52},Dark,Walnut);                                  // cabinet
        Box({CX,408,Z-41},{292,76,4},Brass);                                         // brass trim
        Box({CX,408,Z+152},{292,76,22},Dark,Walnut);                                 // hood
        Box({CX-141,408,Z+56},{10,70,190},Dark,Walnut); Box({CX+141,408,Z+56},{10,70,190},Dark,Walnut);
        Box({CX,437,Z+56},{272,3,186},FLinearColor(.0,.09,.14));                     // deep-water back panel
        Box({CX,424,Z-34},{272,60,8},FLinearColor(.78,.66,.42));                     // sand bed
        Box({CX,408,Z+134},{272,60,3},FLinearColor(.6,.85,1.0),Emissive);            // lit water surface under the hood
        const FLinearColor Rock(.12,.11,.10);
        Box({CX-90,410,Z-24},{52,34,28},Rock); Box({CX-68,404,Z-12},{30,24,26},Rock); Box({CX+72,418,Z-22},{58,36,32},Rock); Box({CX+98,410,Z-8},{30,26,24},Rock);
        const FLinearColor Cor[5]={FLinearColor(1,.25,.2),FLinearColor(1,.55,.15),FLinearColor(.9,.2,.55),FLinearColor(.55,.25,.9),FLinearColor(.95,.8,.2)};
        for(int k=0;k<9;k++){ const float X=CX-112+k*28.f; const float H=24.f+(k*37%5)*8.f;
            Box({X,418+(k%3)*4.f,Z-30+H*.5f},{6,6,H},Cor[k%5],nullptr,true);
            Box({X+5,420,Z-30+H*.8f},{4,4,H*.55f},Cor[(k+2)%5],nullptr,true);
            Box({X-5,416,Z-30+H*.7f},{4,4,H*.5f},Cor[(k+3)%5],nullptr,true); }
        for(int k=0;k<7;k++) Box({CX-120+k*40.f,430,Z-34+(30+(k*17%4)*14)*.5f},{3,3,30.f+(k*17%4)*14.f},FLinearColor(.05,.5,.16),nullptr,true);   // weed
        Light({CX,400,Z+60},FLinearColor(.45,.8,1.0),2600,330);
        Light({CX,410,Z-10},FLinearColor(.2,.55,1.0),1400,200);
    }
    BuildDarts(Emissive,Walnut);
}
bool Inside(){ return bInside; }
void Toggle(){ bDarts=false; bInside=!bInside; if(bInside){ Yaw=0; Pitch=-4; } }
void Leave(){ bInside=false; bDarts=false; }
bool Darts(){ return bDarts; }
void DartsToggle(){ bDarts=!bDarts; if(bDarts&&(bOver||Thrown==0)) NewMatch(); if(Marker.IsValid()) Marker->SetVisibility(bDarts); Refresh(); }
static FVector Hit;   // last resolved hit relative to board centre
bool Replaying(){ return bDarts&&ReplayT>=0; }
bool TakeCue(FString& C){ if(Cues.IsEmpty()) return false; C=Cues[0]; Cues.RemoveAt(0); return true; }
void Throw(){
    if(!bDarts||Flight>=0||PauseT>0||ReplayT>=0) return;
    if(bOver){ NewMatch(); Refresh(); return; }
    Hit=FVector(0,Sway>-1e8?FMath::Sin(Clock*1.7f)*30.f+Gauss(2.2f):0,FMath::Sin(Clock*2.3f+1.f)*24.f+Gauss(2.2f));
    FlyFrom=Origin+FVector(-340,-290,40); FlyTo=Origin+BoardC+FVector(10.5f,Hit.Y,Hit.Z); Flight=0;
    auto* D=Box({0,0,0},{16,1.4,1.4},FLinearColor(.75,.75,.8)); Flying=D; Stuck.Add(D);
}
FVector Eye(){ if(bDarts&&ReplayT>=0) return HitW+FVector(70,-85,8); return bDarts?Origin+FVector(-340,-290,46):Origin+FVector(0,-380,95); }
FVector Aim(){
    if(bDarts&&ReplayT>=0) return HitW+FVector(-30,0,0);
    if(bDarts) return Origin+FVector(-536,-290,40);
    const FRotator R(Pitch,Yaw+90,0);
    return Eye()+R.Vector()*400.;
}
void Look(float dY,float dP){ Yaw=FMath::Clamp(Yaw+dY,-70.f,70.f); Pitch=FMath::Clamp(Pitch+dP,-25.f,25.f); }
void Channel(){ BigMode=(BigMode+1)%3; if(FullScr.IsValid()) FullScr->SetVisibility(BigMode>0); for(auto& W:SplitScr) if(W.IsValid()) W->SetVisibility(BigMode==0); if(Screens.IsValidIndex(FullIdx)) Screens[FullIdx].Ch=BigMode==2?2:1; }
FString Hint(){ if(bDarts) return TEXT("Space  throw (stop the red dot)   /   D  back to bar   /   B  leave bar   /   301 double-out not required   /   M  sound"); return TEXT("Esc  back to floor   /   B  leave bar   /   Arrows  look   /   D  darts   /   T  big screen: split, TS1, TS2   /   N  next race   /   M  sound   /   F1  hide"); }
void Tick(float Dt){
    if(!bBuilt) return;
    Clock+=Dt; BoardClock+=Dt;
    for(int i=Late.Num()-1;i>=0;i--){ Late[i].T-=Dt; if(Late[i].T<=0){ Cues.Add(Late[i].Clip); Late.RemoveAt(i); } }
    if(bDarts){
        if(Marker.IsValid()&&ReplayT<0){ Marker->SetRelativeLocation(Origin+FVector(-524,BoardC.Y+FMath::Sin(Clock*1.7f)*30.f,BoardC.Z+FMath::Sin(Clock*2.3f+1.f)*24.f)); Marker->SetVisibility(Flight<0&&PauseT<=0&&!bOver); }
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
    static float Warm=0; Warm+=Dt;
    if((bInside||Warm>6.f)&&!bStreamOpen){ bStreamOpen=true; if(!BarTV::Playing(1)) BarTV::Start(Owner,1); if(!BarTV::Playing(2)) BarTV::Start(Owner,2); }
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
