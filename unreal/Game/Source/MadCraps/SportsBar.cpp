#include "SportsBar.h"
#include "Golf.h"
#include "MatchDart.h"
#include "BarTV.h"
#include "AppScreen.h"
#include "Engine/Texture2D.h"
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
#include "Reef.h"
namespace SportsBar {
// Room is centimetres, floor top at Z=-90. Clear height 400 (13 ft). Plan 14.4 m x 9.6 m.
// A camera at the entrance looking +Y sees +X on its left. The bar is on -X so it cannot cross the screens.
static const FVector Origin(0,-1500,0);
static bool bInside=false; static bool bBuilt=false; static bool bStreamOpen=false;
static float Yaw=17, Pitch=6, Clock=0, BoardClock=9;
static TWeakObjectPtr<UTextRenderComponent> Head,Sub,Cond,StartT,Runners[6],FullLabel;
struct FScreen{ TWeakObjectPtr<UMaterialInstanceDynamic> M; int Ch; TWeakObjectPtr<UTexture> Bound; };
static TArray<FScreen> Screens;
static TArray<TWeakObjectPtr<UStaticMeshComponent>> SplitScr;
static TArray<TWeakObjectPtr<USceneComponent>> SplitBits, FullBits;
static TWeakObjectPtr<UStaticMeshComponent> FullScr;
static int FullIdx=-1, BigMode=0;
static bool bRemote=false, bQuiet=false;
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
    auto* Frame=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Gunmetal.M_Gunmetal"));
    auto* Edge=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass"));
    auto* Panel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Panel.M_Panel"));
    if(!Panel)Panel=Emissive;
    auto Part=[&](FVector Offset,FVector Size,UMaterialInterface* Mat){
        auto* C=Box(P+Face.RotateVector(Offset),Size,FLinearColor::Black,Mat,false,Face);
        if(Group)Group->Add(C); return C;
    };
    Part({0,1,0},{W-24,10,H-16},Frame);
    Part({0,-4,0},{W+8,4,H+8},Frame);
    for(int i:{-1,1}){
        Part({i*(W/2+1.6),-6.8,0},{3.2,2,H+5},Frame);
        Part({0,-6.8,i*(H/2+1.6)},{W,2,3.2},Frame);
        Part({0,-7.9,i*(H/2+3.)},{W+6,.45,.45},Edge);
    }
    Part({0,-7,-H/2-4},{W*.72,3,2.5},Frame);
    Part({W*.32,-8.6,-H/2-4},{2,.5,.7},Emissive);
    auto* S=Part({0,-6.25,0},{W,.4,H},Panel);
    if(auto* D=S->CreateDynamicMaterialInstance(0,Panel)) Screens.Add({D,Ch,{}});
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
// Dimensions in cm. One set of radii drives scoring, ink and the raised spider.
static constexpr float BoardR=17.f, FaceR=22.55f, BullR=.635f, OuterR=1.59f;
static constexpr float TrebleIn=9.74f, TrebleOut=10.74f, DoubleIn=16.f;
static constexpr float AimScale=BoardR/40.f;
static bool bTank=false;   // F: close-up of the reef
static bool bDarts=false; static int Thrown=0, TurnStart=301; static float Flight=-1, Sway=0, PauseT=0;
struct FLate{float T; FString Clip;}; static TArray<FLate> Late;
static void Say(const TCHAR* Cat,float Delay){ Late.Add({Delay,FString::Printf(TEXT("guestdt_%s%d"),Cat,FMath::RandRange(0,3))}); }
static float ReplayT=-1; static TArray<FString> Cues; static TWeakObjectPtr<UProceduralMeshComponent> LastDart; static FVector HitW;
static bool bOver=false;
static Scorecard Card;
static FString& Msg=Card.Status;
const Scorecard& Scores(){return Card;}
static bool Bot(){return !Card.Local && Card.Active==1;}
static const TCHAR* Player(int I){return Card.Local?(I?TEXT("PLAYER 2"):TEXT("PLAYER 1")):(I?TEXT("RICO"):TEXT("YOU"));}
static FVector FlyFrom,FlyTo; static TWeakObjectPtr<UProceduralMeshComponent> Flying; static TWeakObjectPtr<UStaticMeshComponent> Marker;
static TArray<TWeakObjectPtr<UProceduralMeshComponent>> Stuck;
static TWeakObjectPtr<UTextRenderComponent> TxtYou,TxtRico,TxtMsg;
static const int Sector[20]={20,1,18,4,13,6,10,15,2,17,3,19,7,16,8,11,14,9,12,5};
static int ScoreAt(float U,float V,FString& Label){
    const float R=FMath::Sqrt(U*U+V*V);
    if(R>BoardR){ Label=TEXT("miss"); return 0; }
    if(R<BullR){ Label=TEXT("Bullseye"); return 50; }
    if(R<OuterR){ Label=TEXT("Outer bull"); return 25; }
    float Ang=FMath::RadiansToDegrees(FMath::Atan2(U,V)); if(Ang<0) Ang+=360.f;
    const int N=Sector[int(FMath::Fmod(Ang+9.f,360.f)/18.f)%20];
    if(R>DoubleIn){ Label=FString::Printf(TEXT("Double %d"),N); return N*2; }
    if(R>TrebleIn&&R<TrebleOut){ Label=FString::Printf(TEXT("Triple %d"),N); return N*3; }
    Label=FString::FromInt(N); return N;
}
static UTexture2D* BoardTexture(){
    FRandomStream Fibres(5103); const int S=2048; UTexture2D* T=UTexture2D::CreateTransient(S,S,PF_B8G8R8A8);
    TArray<FColor> Px; Px.SetNumUninitialized(S*S);
    for(int y=0;y<S;y++) for(int x=0;x<S;x++){
        const float U=((x+.5f)*2/S-1)*FaceR, V=(1-(y+.5f)*2/S)*FaceR, R=FMath::Sqrt(U*U+V*V);
        FColor C(19,20,22);
        const float Angle=FMath::RadiansToDegrees(FMath::Atan2(U,V))+369.f;
        if(R<=BoardR){
            const bool Odd=int(Angle/18.f)&1;
            const bool Band=R>DoubleIn || (R>TrebleIn && R<TrebleOut);
            const FColor Red(187,28,43),Green(8,127,85);
            C=R<BullR?Red:R<OuterR?Green:Band?(Odd?Green:Red):Odd?FColor(232,216,178):FColor(26,24,23);
        }
        // End-grain fibre bundles, small pits and contact shadow at the blades.
        float Edge=FMath::Min(FMath::Abs(R-BullR),FMath::Abs(R-OuterR));
        if(R>OuterR && R<BoardR) Edge=FMath::Min(Edge,R*.0174533f*FMath::Abs(FMath::Fmod(Angle+9.f,18.f)-9.f));
        for(float Ring:{TrebleIn,TrebleOut,DoubleIn,BoardR}) Edge=FMath::Min(Edge,FMath::Abs(R-Ring));
        const float Shade=(1.f-.35f*FMath::Max(0.f,1.f-Edge/.145f))*(.95f+.005f*V);
        const int Grain=Fibres.RandRange(-17,17)+int(5*sin(.42*x+2*sin(.16*y))+4*sin(.18*y+.11*x))-(Fibres.FRand()<.026f?45:0);
        auto Dye=[&](int v){return uint8(FMath::Clamp(int(v*Shade+Grain*(R>BoardR?.35f:.85f)),2,248));};
        Px[y*S+x]=FColor(Dye(C.R),Dye(C.G),Dye(C.B));
    }
    void* D=T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(D,Px.GetData(),Px.Num()*4);
    T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); return T;
}
static void BuildDarts(UMaterialInterface* Emissive,UMaterialInterface* Walnut){
    Box(BoardC+FVector(-3,0,0),{6,82,82},FLinearColor::White,Walnut);
    auto Disc=[](double Front,double Diameter,double Depth,FLinearColor Tint){
        Box(BoardC+FVector(Front-Depth*.5,0,0),{Diameter,Diameter,Depth},Tint,nullptr,true,FRotator(90,0,0));
    };
    Disc(5.6,69,5.6,{.012,.013,.015});
    Disc(6,67,4,{.23,.009,.019});
    Disc(6.4,48,5,{.009,.008,.009});
    Disc(7.97,45.1,4,{.017,.017,.019});
    Lounge::Surface Face,Wire;
    Face.Grid(192,1,[](double u,double v){return BoardC+FVector(8,v*FaceR*sin(2*PI*u),v*FaceR*cos(2*PI*u));});
    for(int i=0;i<Face.Points.Num();i++){
        const FVector P=Face.Points[i]-BoardC;
        Face.UV[i]={.5-P.Y/(2*FaceR),.5-P.Z/(2*FaceR)};
        Face.Normals[i]=FVector::ForwardVector;
    }
    auto* Print=UMaterialInstanceDynamic::Create(Emissive,Owner);
    Print->SetTextureParameterValue(TEXT("Texture"),BoardTexture());Face.Attach(Owner,Origin,Print);
    auto Ring=[&](double Radius,double X,double Width){
        Wire.Grid(192,8,[&](double u,double v){double R=Radius+Width*cos(2*PI*v);
            return BoardC+FVector(X+Width*sin(2*PI*v),R*cos(2*PI*u),R*sin(2*PI*u));});
    };
    for(float r:{BullR,OuterR,TrebleIn,TrebleOut,DoubleIn,BoardR})Ring(r,8.05,.066);
    Ring(22.25,8.19,.083);Ring(17.75,8.16,.065);Ring(33.55,6.04,.095);
    for(int i=0;i<20;i++){
        const double t=PI*i/10, a=t+PI/20;
        Ink(BoardC+FVector(8.36,-sin(t)*20,cos(t)*20),FRotator::ZeroRotator,FString::FromInt(Sector[i]),3.25f,FColor(248,246,234));
        Wire.Grid(8,1,[&](double u,double v){double r=OuterR+(BoardR-OuterR)*v,w=.055*cos(2*PI*u);
            return BoardC+FVector(8.05+.067*sin(2*PI*u),r*sin(a)+w*cos(a),r*cos(a)-w*sin(a));});
    }
    Wire.Attach(Owner,Origin,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_SatinSteel.M_SatinSteel")));
    Light(BoardC+FVector(80,0,30),FLinearColor(1,.95,.85),1400,240);
    Light(BoardC+FVector(38,-58,32),FLinearColor(1,.88,.76),250,126);
    const FVector Chalk=BoardC+FVector(0,-150,0);
    Box(Chalk+FVector(-4,0,0),{8,16,108},FLinearColor(.12,.07,.03),Walnut);
    Box(Chalk+FVector(2,0,0),{3,104,92},FLinearColor(.02,.035,.03));
    TxtYou=Ink(Chalk+FVector(6,0,24),FRotator(0,0,0),TEXT(""),8,FColor(250,250,250));
    TxtRico=Ink(Chalk+FVector(6,0,6),FRotator(0,0,0),TEXT(""),8,FColor(250,220,150));
    TxtMsg=Ink(Chalk+FVector(6,0,-16),FRotator(0,0,0),TEXT(""),5.5f,FColor(160,230,170));
    Box(BoardC+FVector(243.5,0,-172),{3,70,1.2},FLinearColor(.72,.55,.18));   // oche, 237 cm
    Marker=Box(BoardC+FVector(8.52,0,0),{.82,.82,.45},FLinearColor(1,.1,.05),nullptr,true,FRotator(90,0,0)); if(Marker.IsValid()) Marker->SetVisibility(false);
}
static void ClearDarts(){ for(auto& D:Stuck) if(D.IsValid()) D->DestroyComponent(); Stuck.Reset(); }
static void Refresh(){
    if(TxtYou.IsValid()) TxtYou->SetText(FText::FromString(FString::Printf(TEXT("%s   %d"),Player(0),Card.Row[0].Left)));
    if(TxtRico.IsValid()) TxtRico->SetText(FText::FromString(FString::Printf(TEXT("%s   %d"),Player(1),Card.Row[1].Left)));
    if(TxtMsg.IsValid()) TxtMsg->SetText(FText::FromString(Msg));
}
static void BeginVisit(){
    ClearDarts(); Thrown=0; auto& V=Card.Row[Card.Active]; TurnStart=V.Left;
    V=Visit{}; V.Left=TurnStart;
    Msg=FString::Printf(TEXT("%s   /   DART 1"),Player(Card.Active)); Refresh();
    if(Bot()){ Cues.Add(TEXT("dt_rico")); Say(TEXT("rico"),.35f); }
}
void StartDarts(bool Local){
    Flight=ReplayT=-1; PauseT=0; bOver=false; Late.Reset(); Cues.Reset();
    Card=Scorecard{}; Card.Local=Local; BeginVisit();
}
// The dot sweeps past the double ring on both axes; timing the throw is the skill.
static FVector2D Sweep(){ return FVector2D(FMath::Sin(Clock*4.6f),FMath::Sin(Clock*6.1f+1.f))*19.5f; }
static FVector2D Shown;   // where the dot was on the frame the player reacted to
static float Gauss(float Sd){ float S=0; for(int i=0;i<6;i++) S+=FMath::FRandRange(-1.f,1.f); return S*Sd*.55f; }
void Build(AActor* Root){
    if(bBuilt||!Root) return; bBuilt=true; Owner=Root;
    UMaterialInterface* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    UMaterialInterface* Leather=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    UMaterialInterface* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_ClubWeave.M_ClubWeave"));
    UMaterialInterface* Emissive=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    UMaterialInterface* Shape=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    const FLinearColor Paint(.055,.032,.024), Brass(.78,.58,.2), Carpet(.09,.012,.02);
    auto* Metal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass"));
    auto* Dark=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Gunmetal.M_Gunmetal"));
    Lounge::Surface Hide,Gold,Steel,Wood;
    auto Finish=[&](UStaticMeshComponent* M,float,float,float){if(M&&Metal) M->SetMaterial(0,Metal);};
    Box({0,0,-96},{1440,960,12},Carpet,Cloth);
    // North door centred at world X=330 opens into the pit, whose floor stops at Y=-900.
    Box({-240,472,110},{960,16,400},Paint);
    Box({570,472,110},{300,16,400},Paint);
    Box({330,472,225},{180,16,170},Paint);
    Box({330,534,-96},{184,132,12},Paint,Cloth);
    Box({330,773,150},{200,606,20},Paint,Walnut);
    Box({0,1130,305},{1440,140,10},Paint);
    for(int i:{-1,1}){
        Box({330+i*96.,772,25},{12,604,230},Paint,Walnut);
        Box({330+i*89.,772,14},{3,603,4},Brass,Metal);
        Box({330+i*90.,463,25},{9,10,230},Brass,Metal);
        Box({330+i*90.,1066,25},{9,10,230},Brass,Metal);
        Box({i*714.,1130,105},{12,140,390},Paint);
    }
    Box({-240,1070,105},{960,12,390},Paint);
    Box({570,1070,105},{300,12,390},Paint);
    Box({330,1070,220},{180,12,160},Paint);
    for(int j=0;j<3;j++){
        Box({330,560.+j*210,138},{28,28,2},Paint,Emissive,true);
        Light({330,560.+j*210,113},FLinearColor(1,.7,.44),680,250);
    }
    Ink({330,1080,170},FRotator(0,90,0),TEXT("SPORTS BAR"),17,FColor(255,207,125));
    Ink({330,457,169},FRotator(0,-90,0),TEXT("CASINO"),18,FColor(255,207,125));
    Box({-712,0,110},{16,960,400},Paint);
    Box({712,0,110},{16,960,400},Paint);
    Box({0,-472,110},{1440,16,400},Paint);

    Box({0,0,316},{1440,960,12},FLinearColor(.03,.02,.018));
    Box({0,430,286},{1440,100,48},FLinearColor(.025,.016,.014));       // soffit over the video wall
    Wainscot(-704,-420,440,true,Walnut,-120,400);   // open behind the bar shelves
    Wainscot(464,-680,-600,false,Walnut);
    Wainscot(464,640,700,false,Walnut);
    for(int k=0;k<3;k++) Box({704,-430+k*130.f,-28},{6,100,100},FLinearColor(.04,.025,.015),Walnut);   // low panels, clear of the booth backs
    Finish(Box({-704,0,12},{4,860,3},Brass),0.22f,1.f,0.8f);
    Finish(Box({704,0,12},{4,860,3},Brass),0.22f,1.f,0.8f);
    Ink({0,-458,130},FRotator(0,90,0),TEXT("OVERTIME   /   EST. 2026"),12,FColor(255,210,120));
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
    Ink({20,376,286},FRotator(0,-90,0),TEXT("OVERTIME   /   SPORTS CLUB"),17,FColor(255,78,128));   // on the soffit, clear of the pictures
    Box({20,384,286},{240,4,28},FLinearColor(.03,.01,.02));
    // Race board under the pictures. Text sits in front of the panel (Y 448 vs panel face 453) or the panel hides it.
    Box({20,456,34},{440,6,114},FLinearColor(.012,.02,.028));
    Box({20,460,34},{452,4,122},Brass,Metal);
    // Same facing as the TS1 and TS2 plates, which read correctly from the entrance.
    Head=Ink({20,448,78},FRotator(0,-90,0),TEXT("BETMAN TV"),16,FColor(255,210,120));
    Sub=Ink({20,448,56},FRotator(0,-90,0),TEXT("Race information loading"),11,FColor(240,240,240));
    Cond=Ink({20,448,40},FRotator(0,-90,0),TEXT(""),9,FColor(160,200,255));
    StartT=Ink({20,448,26},FRotator(0,-90,0),TEXT(""),9,FColor(160,255,170));
    for(int i=0;i<6;i++) Runners[i]=Ink({i<3?-150:150,448,12-(i%3)*12.f},FRotator(0,-90,0),TEXT(""),8,FColor(235,235,235));
    BarTV::Start(Owner,1); BarTV::Start(Owner,2); bStreamOpen=true;
    AppScreen::Start(); BigMode=AppScreen::Available()?3:0; Channel();   // open on the BETMAN TV app where it is installed
    // Feature tank on the back wall: walnut cabinet and hood around the living reef.
    {
        const float CX=-430, CY=448, CZ=155;
        Box({CX,CY,CZ-80},{328,46,18},Paint,Walnut);
        Box({CX,CY,CZ+78},{328,46,16},Paint,Walnut);
        for(int i:{-1,1}){
            Box({CX+i*158.,CY,CZ},{12,46,142},Paint,Walnut);
            Finish(Box({CX+i*151.,CY-22,CZ},{2,3,142},Brass),0.2f,1.f,0.85f);
        }
        Finish(Box({CX,CY-22,CZ-70},{304,3,2},Brass),0.2f,1.f,0.85f);
        Finish(Box({CX,CY-22,CZ+70},{304,3,2},Brass),0.2f,1.f,0.85f);
        Reef::Build(Root,Origin+FVector(CX,CY,CZ));
        Light({CX,CY-34,CZ+40},FLinearColor(.4,.7,1),260,230);
    }
    // Bar: 107 cm to the top, 62 cm deep, stools at 76 cm. It sits on the side wall, out of the screen sightline.
    Box({-630,160,-39},{62,500,102},Paint,Walnut);
    Box({-630,160,14.5},{76,516,5},Paint,Walnut);
    Box({-596,160,16},{8,500,4},FLinearColor(.16,.04,.03),Leather);
    Finish(Box({-592,160,-68},{5,490,4},Brass),0.2f,1.f,0.85f);
    for(int k=0;k<7;k++) Lounge::Stool({-549,-38.+k*65,-90},Hide,Gold,Steel);
    for(int k=0;k<8;k++)Box({-598,-57.+k*62,-38},{4,57,84},Paint,Walnut);
    Box({-594,160,10},{3,505,2},Brass,Metal);
    for(int s=0;s<2;s++){
        const float Z=s?92.f:48.f;
        Box({-700,160,Z},{16,420,4},Paint,Walnut);
        const FLinearColor Bottle[4]={FLinearColor(.62,.38,.08),FLinearColor(.08,.32,.14),FLinearColor(.55,.08,.1),FLinearColor(.75,.7,.55)};
        for(int k=0;k<12;k++){
            const FVector B(-692,160-190+k*34.f,Z+14);
            Gold.Turn(B,{{1.3,18},{1.7,18},{1.7,21},{.01,21}},12);
            Box(B+FVector(0,0,-1),{6.8,6.8,8},k%2?FLinearColor(.44,.32,.16):FLinearColor(.022,.025,.03),nullptr,true);
            auto* Body=Box(B,{6.5,6.5,24},Bottle[k%4],nullptr,true);
            if(auto* D=Body->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),Bottle[k%4]); D->SetScalarParameterValue(TEXT("Roughness"),0.18f); D->SetScalarParameterValue(TEXT("Specular"),0.8f); }
            auto* Neck=Box(B+FVector(0,0,16),{2.4,2.4,9},Bottle[k%4],nullptr,true);
            if(auto* D=Neck->CreateDynamicMaterialInstance(0,Shape)){ D->SetVectorParameterValue(TEXT("Color"),Bottle[k%4]); D->SetScalarParameterValue(TEXT("Roughness"),0.3f); }
        }
    }
    Box({-698,160,158},{6,260,28},FLinearColor(.05,.01,.02));                 // between the bottles and the lights
    Ink({-692,160,158},FRotator(0,0,0),TEXT("HOME   /   AWAY"),14,FColor(255,70,120));
    Light({-640,160,250},FLinearColor(1,.55,.4),900,380);
    for(int i=0;i<4;i++){
        const float Y=-10.f+i*110.f;
        Finish(Box({-610,Y,268},{2.2,2.2,64},Brass,nullptr,true),0.2f,1.f,0.85f);
        Steel.Turn({-610,Y,234},{{.1,0},{21,0},{21,2},{9,13},{5,16},{4,21},{.1,21}});
        Gold.Ring({-610,Y,235},21,1);
        Box({-610,Y,234},{24,24,3},FLinearColor(1,.82,.5),Emissive,true);
        Light({-610,Y,200},FLinearColor(1,.82,.62),1050,300);
    }
    // Five shadow boxes. Viewed along +X, right is +Y. Keep clear of the side TV.
    Lounge::Surface Jerseys,Gloves;
    const TCHAR* Names[]={TEXT("QUINTEN PONGIA"),TEXT("NEW ZEALAND"),TEXT("JOSEPH PARKER"),TEXT("NEW ZEALAND"),TEXT("AUSTRALIA")};
    const TCHAR* Legends[]={TEXT("KIWI 634   /   1995 WORLD CUP"),TEXT("RUGBY UNION   /   1995"),TEXT("HEAVYWEIGHT   /   AUCKLAND 2016"),TEXT("ONE DAY CRICKET   /   1992"),TEXT("ONE DAY CRICKET   /   1992")};
    for(int k=0;k<5;k++){
        const double Y=-151.+k*126.;
        Wood.Pad({699,Y,132},{6,56,68},0,0,.07);
        Gold.Pad({693,Y,132},{1.5,53,65},0,0,.06);
        Hide.Pad({691,Y,132},{1.2,52,64},0,0,.06);
        for(int i:{-1,1}){
            Wood.Pad({686,Y+54*i,132},{8,2,68},0,0,.13);
            Wood.Pad({686,Y,132+66.*i},{8,54,2},0,0,.13);
            Gold.Pad({678,Y+52*i,132},{.5,.5,64},0,0,.2);
            Gold.Pad({678,Y,132+64.*i},{.5,52,.5},0,0,.2);
        }
        Gold.Pad({688,Y,81},{1,42,9},0,0,.12);
        Steel.Pad({686.8,Y,81},{.5,41.3,8.3},0,0,.12);
        Ink({686,Y,84},FRotator(0,180,0),Names[k],6.7,FColor(255,228,165));
        Ink({686,Y,77},FRotator(0,180,0),Legends[k],3.55,FColor(225,219,198));
        if(k!=2){
            const int Tile=k>2?k-1:k, First=Jerseys.UV.Num();
            Jerseys.Grid(88,64,[&](double u,double v){
                const double w=1-2*u, t=w*18+v*2+sin(v*6+w*3);
                const double fold=.64*cos(t)+.24*sin(t*2.8)+.18*cos(34*v+6*w);
                return FVector(685+2*w*w+fold,Y+49*w,94+99*v+1.6*w*w+.48*cos(t));
            });
            for(int i=First;i<Jerseys.UV.Num();i++){
                auto& UV=Jerseys.UV[i]; UV=FVector2D(1-UV.X+Tile%2,UV.Y+Tile/2)*.5;
            }
        }else{
            for(int i:{-1,1}){
                const FVector P(675,Y+i*20.,141.+i*4.);
                const FRotator R(0,0,i*16.);
                auto Pad=[&](Lounge::Surface& S,FVector Offset,FVector Radii,double Power){
                    int Start=S.Points.Num(); S.Pad(Offset,Radii,0,0,Power);
                    for(int j=Start;j<S.Points.Num();j++){
                        S.Points[j]=P+R.RotateVector(S.Points[j]);S.Normals[j]=R.RotateVector(S.Normals[j]);
                        S.Tangents[j].TangentX=R.RotateVector(S.Tangents[j].TangentX);
                    }
                };
                Pad(Gloves,{0,0,10},{12,14,17},.8);
                Pad(Gloves,{-1,0,-2},{10,12,13},.84);
                Pad(Gloves,{-5,-i*11.,1},{6,6,11},.91);
                Pad(Gloves,{0,0,-21},{9,11,10},.42);
                Pad(Steel,{0,0,-21},{9.6,11.6,6.7},.4);
                for(int s:{-1,1}) Pad(Gold,{0,0,-21.+s*6.5},{9.7,11.7,.5},.42);
                const FRotator Stitch(0,180,-i*16.);
                Ink(FVector(664.8,P.Y,P.Z)+R.RotateVector({0,0,-18.3}),Stitch,TEXT("CLETO"),2.65,FColor(255,212,121));
                Ink(FVector(664.8,P.Y,P.Z)+R.RotateVector({0,0,-22.6}),Stitch,TEXT("REYES"),4.65,FColor(255,250,228));
            }
        }
    }
    Jerseys.Attach(Owner,Origin,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_HeritageKit.M_HeritageKit")));
    Gloves.Attach(Owner,Origin,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_RingHide.M_RingHide")));
    for(int k=0;k<4;k++){
        double Y=-140.+k*150.;
        Box({656,Y,-72},{70,140,36},Paint,Walnut);
        Box({687,Y,-14},{13,143,124},Paint,Walnut);
        Hide.Pad({647,Y,-50},{30,69,6.5});
        for(int i=-4;i<=4;i++)Hide.Pad({673,Y+i*15.,-2},{10,8.2,44},0,4);
        Gold.Pad({680,Y,44},{4,71,1.6});
        Wood.Pad({571,Y,-17},{40,55,3},0,0,.18);
        Steel.Turn({571,Y,-90},{{.01,0},{24,0},{23,3},{5,6},{4,65},{16,68},{.01,68}});
        Gold.Ring({571,Y,-86},18,1.3);
        Light({550,Y,151},FLinearColor(1,.82,.68),890,245);
    }
    TV({688,-320,177},200,112.5,Emissive,1,nullptr,-90.f);
    Ink({676,-320,107},FRotator(0,180,0),TEXT("TRACKSIDE"),9,FColor(255,214,130));
    for(int k=0;k<2;k++){
        const double Y=20.+k*180.;   // clear of the doorway and the pool table
        Steel.Turn({440,Y,-90},{{.01,0},{25,0},{24,3},{6,6},{5,94},{28,101},{.01,101}});
        Wood.Turn({440,Y,0},{{.01,11},{39,11},{41,13},{41,16},{39,17},{.01,17}},48);
        Gold.Ring({440,Y,13},41,.8);
        for(int i:{-1,1})Lounge::Stool({440,Y+i*63,-90},Hide,Gold,Steel);
    }
    Hide.Attach(Owner,Origin,Leather); Gold.Attach(Owner,Origin,Metal);
    Steel.Attach(Owner,Origin,Dark); Wood.Attach(Owner,Origin,Walnut);
    Light({440,-12,142},FLinearColor(1,.73,.5),2300,480);
    Light({20,200,250},FLinearColor(1,.86,.68),5200,900);
    Light({-200,0,260},FLinearColor(.72,.8,1),1800,640);
    Light({400,300,250},FLinearColor(1,.74,.5),1600,560);
    Light({-500,160,160},FLinearColor(1,.8,.6),1600,420);   // over the counter, so the walnut reads
    BuildDarts(Emissive,Walnut);
    Light({333,-270,165},FLinearColor(1,.86,.68),2400,480);
    for(int Side:{-1,1}) Light({333.+Side*170,-358,46},FLinearColor(1,.78,.54),720,210);
    Golf::Build(Root);
}
bool Inside(){ return bInside; }
bool Remote(){ return bRemote&&bInside&&!bDarts; }
void RemoteToggle(){
    bRemote=!Remote(); if(!bRemote) return;
    bDarts=false; bTank=false; if(Marker.IsValid()) Marker->SetVisibility(false);
    if(!AppScreen::Available()){ bRemote=false; return; }
    while(BigMode!=0) Channel();
}
bool HitScreen(const FVector& From,const FVector& Dir){
    if(Dir.Y<=.01) return false;
    const FVector P=From+Dir*((Origin.Y+458.-From.Y)/Dir.Y)-Origin;
    return FMath::Abs(P.X-20.)<104. && FMath::Abs(P.Z-178.)<58.5;
}
void Quiet(bool Muted){ bQuiet=Muted; }
void Toggle(){ if(Marker.IsValid()) Marker->SetVisibility(false); bDarts=false; bRemote=false; bInside=!bInside; if(bInside){ Yaw=17; Pitch=6; } else Golf::Leave(); }
void Leave(){ if(Marker.IsValid()) Marker->SetVisibility(false); bInside=false; bDarts=false; bRemote=false; Golf::Leave(); }
bool Darts(){ return bDarts; }
void DartsToggle(){ bDarts=!bDarts; if(bDarts && Msg.IsEmpty()) StartDarts(false); if(Marker.IsValid()) Marker->SetVisibility(bDarts); Refresh(); }
static FVector Hit;
bool Replaying(){ return bDarts&&ReplayT>=0; }
bool TakeCue(FString& C){ if(Cues.IsEmpty()) return false; C=Cues[0]; Cues.RemoveAt(0); return true; }
static void Release(bool Computer){
    if(!bDarts||Flight>=0||PauseT>0||ReplayT>=0) return;
    if(bOver){ StartDarts(Card.Local); return; }
    if(Bot()!=Computer) return;
    if(Computer){
        const int Left=Card.Row[1].Left;
        double A=0, R=10.25;
        if(Left==50) R=0;
        else if(Left<=40){
            const int N=Left<=20?Left:(Left%2?Left-20:Left/2);
            for(int i=0;i<20;i++) if(Sector[i]==N) A=i*PI/10;
            R=Left>20 && Left%2==0?16.5:13.;
        }
        Hit=FVector(0,-R*sin(A)+Gauss(2.45f),R*cos(A)+Gauss(2.45f));
    }else{
        Hit=FVector(0,Shown.X+Gauss(.3f),Shown.Y+Gauss(.3f));
    }
    FlyFrom=Origin+BoardC+FVector(230,0,-48); FlyTo=Origin+BoardC+FVector(7.3,Hit.Y,Hit.Z); Flight=0;
    auto* D=MatchDart::Make(Owner,Thrown%2==0); MatchDart::Pose(D,FlyFrom,0); Flying=D; Stuck.Add(D);
}
void Throw(){ Release(false); }
FVector Eye(){
    if(Remote()) return Origin+FVector(20,148,178);
    if(bDarts&&ReplayT>=0) return HitW+FVector(33,-42,10);
    if(bDarts) return Origin+BoardC+FVector(245,0,-10);
    if(bTank) return Origin+FVector(-430,120,152);
    return Origin+FVector(20,-210,68);
}
FVector Aim(){
    if(Remote()) return Origin+FVector(20,458,178);
    if(bDarts&&ReplayT>=0) return HitW+FVector(7,0,3);
    if(bDarts) return Origin+BoardC+FVector(8,0,0);
    if(bTank) return Origin+FVector(-430,448,153);
    return Eye()+FRotator(Pitch,Yaw+90,0).Vector()*520.f;
}
void Look(float dY,float dP){ Yaw=FMath::Clamp(Yaw+dY,-110.f,110.f); Pitch=FMath::Clamp(Pitch+dP,-18.f,22.f); }
void LookAt(float Y,float P){ Yaw=Y; Pitch=P; }
bool Tank(){return bTank&&!bDarts;}
void TankView(){ if(!bDarts) bTank=!bTank; }
void Channel(){
    // 0 BETMAN TV app, 1 split TS1/TS2, 2 TS1, 3 TS2
    BigMode=(BigMode+1)%4; if(!BigMode&&!AppScreen::Available()) BigMode=1;
    const bool Split=BigMode==1;
    if(FullScr.IsValid()) FullScr->SetVisibility(!Split);
    for(auto& W:SplitScr) if(W.IsValid()) W->SetVisibility(Split);
    for(auto& W:SplitBits) if(W.IsValid()) W->SetVisibility(Split);
    for(auto& W:FullBits) if(W.IsValid()) W->SetVisibility(!Split);
    if(Screens.IsValidIndex(FullIdx)) Screens[FullIdx].Ch=BigMode==0?0:BigMode==3?2:1;
    if(FullLabel.IsValid()) FullLabel->SetText(FText::FromString(BigMode==0?TEXT("BETMAN TV"):BigMode==3?TEXT("TS2"):TEXT("TS1")));
    BarTV::Hear(BigMode==0?0:BigMode==3?2:1);
}
FString Hint(){ if(Golf::Active()) return Golf::Hint(); if(Remote()) return TEXT("BETMAN TV REMOTE:  Arrows  move   /   Enter  OK   /   Backspace  back   /   H  home   /   Tab  menu   /   Space  play-pause   /   , .  rewind-forward   /   PgUp PgDn  channel   /   - =  volume   /   0-9   /   Esc  put down"); if(bDarts) return TEXT("1  new vs Rico    /    2  new local match    /    Time the moving dot    /    Click or Space  throw    /    D  bar    /    301 straight out"); return TEXT("W  walk   /   G  golf   /   Q  pool   /   B  leave bar   /   Arrows  look   /   D  darts   /   F  fish tank   /   R  TV remote   /   T  channel   /   N  next race   /   M  sound   /   F1  hide"); }
void Tick(float Dt){
    if(!bBuilt) return;
    Golf::Tick(Dt);
    Clock+=Dt; BoardClock+=Dt;
    if(Inside()) Reef::Tick(Dt); else bTank=false;
    for(int i=Late.Num()-1;i>=0;i--){ Late[i].T-=Dt; if(Late[i].T<=0){ Cues.Add(Late[i].Clip); Late.RemoveAt(i); } }
    if(bDarts){
        if(Marker.IsValid()&&ReplayT<0){
            static FVector2D Next; Shown=Next; Next=Sweep();
            Marker->SetRelativeLocation(Origin+BoardC+FVector(8.52,Next.X,Next.Y)); Marker->SetVisibility(Flight<0&&PauseT<=0&&!bOver&&!Bot()); }
        if(ReplayT>=0&&Marker.IsValid()) Marker->SetVisibility(false);
        if(PauseT>0){
            PauseT-=Dt;
            if(PauseT<=0 && !bOver){
                if(Thrown>=3){Card.Active=1-Card.Active; if(!Card.Active) ++Card.Round; BeginVisit(); if(Bot()) PauseT=1.f;}
                else if(Bot()) Release(true);
            }
        }
        if(ReplayT>=0){
            ReplayT+=Dt; const float T=FMath::Clamp(ReplayT/.55f,0.f,1.f);
            if(LastDart.IsValid()){ FVector P=FMath::Lerp(FlyFrom,FlyTo,T); P.Z+=FMath::Sin(T*PI)*14.f; MatchDart::Pose(LastDart.Get(),P,T); }
            if(ReplayT>1.7f){
                ReplayT=-1;
                if(!bOver && Thrown>=3){PauseT=1.25f; Msg=FString::Printf(TEXT("%s   /   NEXT"),Player(1-Card.Active)); Refresh();}
                else if(!bOver && Bot()) PauseT=.45f;
            }
        }
        if(Flight>=0){
            Flight+=Dt/.35f;
            if(Flying.IsValid()){
                const float T=FMath::Min(Flight,1.f); FVector P=FMath::Lerp(FlyFrom,FlyTo,T); P.Z+=FMath::Sin(T*PI)*14.f;
                MatchDart::Pose(Flying.Get(),P,T);
            }
            if(Flight>=1.f){
                Flight=-1; FString L; const int Pts=ScoreAt(-Hit.Y,Hit.Z,L); Thrown++;
                if(Flying.IsValid()){ MatchDart::Pose(Flying.Get(),FlyTo,1.); LastDart=Flying; }
                Cues.Add(TEXT("sfx:knock"));
                auto& V=Card.Row[Card.Active]; V.Points[Thrown-1]=Pts;
                const int After=V.Left-Pts; const bool Bust=After<0;
                if(Bust){ V.Bust=true; V.Left=TurnStart; V.Total=0; Msg=TEXT("BUST"); Thrown=3; Cues.Add(TEXT("dt_bust")); }
                else { V.Left=After; V.Total+=Pts; Msg=FString::Printf(TEXT("%s   /   %d"),*L,Pts);
                    if(After==0){ bOver=true; Msg=FString::Printf(TEXT("%s WIN%s    /    SPACE: REMATCH"),Player(Card.Active),Card.Local||Bot()?TEXT("S"):TEXT("")); Cues.Add(Bot()?TEXT("dt_ricowin"):TEXT("dt_shot")); }
                    else Cues.Add(Pts==50?TEXT("dt_bull"):Pts==25?TEXT("dt_outer"):Pts==0?TEXT("dt_miss"):FString::Printf(TEXT("dt_%d"),Pts)); }
                UE_LOG(LogTemp,Display,TEXT("Visit local=%d player=%d round=%d dart=%d pts=%d total=%d left=%d"),Card.Local,Card.Active+1,Card.Round,Thrown,Pts,V.Total,V.Left);
                (void)Bust; HitW=FlyTo; ReplayT=0;
                if(After==0) Say(TEXT("shot"),1.4f); else if(Bust) Say(TEXT("bust"),1.2f);
                else if(Pts==50) Say(TEXT("bull"),1.3f); else if(L.StartsWith(TEXT("Triple"))) Say(TEXT("tre"),1.3f);
                else if(L.StartsWith(TEXT("Double"))) Say(TEXT("dbl"),1.3f); else if(Pts==0) Say(TEXT("miss"),1.0f);
                else if(Pts>=40) Say(TEXT("big"),1.3f); else if(Pts<=5) Say(TEXT("low"),1.2f);
                Refresh();
            }
        }
    }
    BarTV::Tick(Dt); AppScreen::Tick(Dt); AppScreen::Sound(bInside&&BigMode==0&&!bQuiet);
    for(auto& S:Screens) if(S.M.IsValid()) if(UTexture* Tex=S.Ch?static_cast<UTexture*>(BarTV::Texture(S.Ch)):static_cast<UTexture*>(AppScreen::Texture()); Tex && S.Bound.Get()!=Tex){ S.M->SetTextureParameterValue(TEXT("Texture"),Tex); S.Bound=Tex; }
    if(BoardClock>=1.f){
        BoardClock=0;
        const auto& B=RaceFeed::Board();
        auto Set=[](TWeakObjectPtr<UTextRenderComponent>& C,const FString& T){ if(C.IsValid()) C->SetText(FText::FromString(T)); };
        if(!B.bValid){
            Set(Head,TEXT("BETMAN TV")); Set(Sub,B.Message); Set(Cond,TEXT("")); Set(StartT,TEXT(""));
            for(auto& R:Runners) Set(R,TEXT(""));
        }else{
            Set(Head,FString::Printf(TEXT("BETMAN TV   %s"),*B.Heading)); Set(Sub,B.Description);
            Set(Cond,B.Conditions); Set(StartT,B.StartAndStatus);
            for(int i=0;i<6;i++) Set(Runners[i],i<B.Runners.Num()?FString::Printf(TEXT("%d  %s%s"),B.Runners[i].Number,*B.Runners[i].Name,B.Runners[i].Unconfirmed?TEXT(" ?"):TEXT("")):FString());
        }
    }
}
}
