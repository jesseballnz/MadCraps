#include "Blackjack.h"
#include "BlackjackRules.h"
#include "People.h"
#include "LoungeMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace Blackjack {
namespace {
using namespace Blackjack21;
using Proc=UProceduralMeshComponent;

// Table space: felt at Z=0, dealer's straight edge at +Y, players round the arc toward -Y,
// screen right is -X. Centimetres.
const FVector Home(1500,0,0);
constexpr double HalfW=115, Depth=100, Back=40, FloorZ=-92;
const FVector2D Circle[3]={{-60,-22},{0,-39.5},{60,-22}};
const FVector ShoeMouth(-58.5,19,4), DiscardAt(66,23,1);
constexpr float Gap=.42f, Flight=.34f;

Table Game;
TWeakObjectPtr<AActor> Owner;
TWeakObjectPtr<USceneComponent> Frame;
UMaterialInterface *Cloth=nullptr,*Print=nullptr,*Walnut=nullptr,*Leather=nullptr,*Brass=nullptr,*Basic=nullptr;
bool Sat=false, Review=false, Keys=true;
float Clock=0, LastAt=0, ReviewClock=0, Zoom=0;
float Stake=25, ShownRack=0;
float ChipShown=5;
int Deals=0, Scheduled=0, Announced=0, Discarded=0;
TArray<float> At;               // arrival time of each serial this round
FString Note;
float NoteTime=0;
FTransform ViewBefore; float FovBefore=79;
APlayerController* Player=nullptr;

struct CardView { TWeakObjectPtr<Proc> Mesh; int Face=-1; bool Landed=false; };
TArray<CardView> Cards_;
struct ChipView { TWeakObjectPtr<Proc> Mesh; int Kind=-1; };
TArray<ChipView> Chips;
int ChipsUsed=0;
TWeakObjectPtr<UStaticMeshComponent> DiscardStack;
People::Seated Croupier, Guest[2];
float Reach[2]={0,0};
FVector ReachTo[2];

// ------------------------------------------------------------------ building blocks
UStaticMeshComponent* Solid(FVector P,FVector Size,UMaterialInterface* Mat,FRotator R=FRotator::ZeroRotator,const TCHAR* Shape=TEXT("Cube")){
    auto* A=Owner.Get();
    auto* M=NewObject<UStaticMeshComponent>(A);
    M->SetupAttachment(Frame.Get());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Shape,Shape)));
    M->SetRelativeLocationAndRotation(P,R);
    M->SetRelativeScale3D(Size/100.);
    if(Mat) M->SetMaterial(0,Mat);
    M->RegisterComponent();
    return M;
}
UMaterialInterface* Paint(FLinearColor C){
    static TMap<uint32,UMaterialInstanceDynamic*> Cache;
    const uint32 Key=C.ToFColor(false).DWColor();
    if(auto* Found=Cache.Find(Key)) if(IsValid(*Found)) return *Found;
    auto* M=UMaterialInstanceDynamic::Create(Basic,Owner.Get());
    M->SetVectorParameterValue(TEXT("Color"),C);
    M->AddToRoot();
    Cache.Add(Key,M);
    return M;
}
void Attach(Lounge::Surface& S,FVector P,UMaterialInterface* Mat){ S.Attach(Owner.Get(),Home+P,Mat); }
// Point and outward normal on the players' arc, t from 0 (+screen right, -X) to pi.
FVector Rim(double T,double Out,double Z){
    const double X=-HalfW*cos(T), Y=Back-Depth*sin(T);
    const FVector N=FVector(-cos(T)/HalfW,-sin(T)/Depth,0).GetSafeNormal();
    return FVector(X,Y,Z)+N*Out;
}
// A tube of elliptical section swept round the arc: cushion, brass beads, apron.
void Sweep(double Out,double Z,double Wide,double High,UMaterialInterface* Mat,double Power=1.){
    Lounge::Surface S;
    S.Grid(96,16,[&](double U,double V){
        const double A=V*2*PI, C=cos(A), Sn=sin(A);
        const double Q=FMath::Sign(C)*pow(FMath::Abs(C),Power), W=FMath::Sign(Sn)*pow(FMath::Abs(Sn),Power);
        return Rim(FMath::Clamp(U,0.,1.)*PI,Out+Wide*Q,Z+High*W);
    });
    Attach(S,FVector::ZeroVector,Mat);
}
void Flat(Lounge::Surface& S,const TArray<FVector>& P,const TArray<FVector2D>& UV,FVector N){
    const int B=S.Points.Num();
    for(int I=0;I<P.Num();++I){ S.Points.Add(P[I]); S.Normals.Add(N); S.UV.Add(UV[I]); S.Tangents.Emplace(FVector(-1,0,0),false); }
    for(int I=2;I<P.Num();++I){
        const bool Clockwise=FVector::DotProduct(FVector::CrossProduct(P[I-1]-P[0],P[I]-P[0]),N)<0;
        S.Tri.Append({B,B+(Clockwise?I-1:I),B+(Clockwise?I:I-1)});
    }
}
FVector2D Cell(int Index,double U,double V){
    return FVector2D(((Index%10)+U)*400./4096.,((Index/10)+V)*560./4096.);
}
Proc* Mesh(Lounge::Surface& S,UMaterialInterface* Mat,bool Shadow){
    auto* M=NewObject<Proc>(Owner.Get());
    M->SetupAttachment(Frame.Get());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetCanEverAffectNavigation(false);
    M->SetCastShadow(Shadow);
    M->CreateMeshSection(0,S.Points,S.Tri,S.Normals,S.UV,TArray<FColor>(),S.Tangents,false);
    M->SetMaterial(0,Mat);
    M->RegisterComponent();
    return M;
}
// Face up at identity; the printed back is underneath, so a 180 degree roll turns it over.
void CardSurface(Lounge::Surface& S,int Index,double W,double H){
    const double X=W*.5, Y=H*.5;
    Flat(S,{{X,Y,.06},{-X,Y,.06},{-X,-Y,.06},{X,-Y,.06}},{Cell(Index,0,0),Cell(Index,1,0),Cell(Index,1,1),Cell(Index,0,1)},FVector::UpVector);
    Flat(S,{{-X,Y,-.06},{X,Y,-.06},{X,-Y,-.06},{-X,-Y,-.06}},{Cell(52,0,0),Cell(52,1,0),Cell(52,1,1),Cell(52,0,1)},-FVector::UpVector);
}
// ------------------------------------------------------------------ chips
constexpr double ChipR=3.6, ChipH=.95;
const float Value[7]={.5f,1,5,10,25,100,500};
FVector2D ChipUV(int Kind,double A,double R){
    return FVector2D((Kind*512+256+R*cos(A))/4096.,(3500+256+R*sin(A))/4096.);
}
// The edge samples the printed outer ring, so the inlaid spots run down the side.
void ChipSurface(Lounge::Surface& S,int Kind,FVector C,double Turn){
    constexpr int N=36;
    for(int I=0;I<N;++I){
        const double A=2*PI*I/N, B=2*PI*(I+1)/N;
        auto P=[&](double Ang,double Z){ return C+FVector(ChipR*cos(Ang),ChipR*sin(Ang),Z); };
        // Image x runs toward screen right (-X), image y toward the player (-Y).
        auto I2=[&](double Ang,double R){ return ChipUV(Kind,PI+Turn+Ang,R); };
        auto Top=[&](double Ang){ return ChipUV(Kind,FMath::Atan2(-sin(Ang+Turn),-cos(Ang+Turn)),248.); };
        Flat(S,{C+FVector(0,0,ChipH),P(A,ChipH),P(B,ChipH)},{ChipUV(Kind,0,0),Top(A),Top(B)},FVector::UpVector);
        const double M=(A+B)*.5;
        Flat(S,{P(A,0),P(B,0),P(B,ChipH*.86),P(A,ChipH*.86)},{I2(A,222),I2(B,222),I2(B,240),I2(A,240)},FVector(cos(M),sin(M),0));
        Flat(S,{P(A,ChipH*.86),P(B,ChipH*.86),P(B,ChipH),P(A,ChipH)},{ChipUV(Kind,.3,160),ChipUV(Kind,.31,160),ChipUV(Kind,.31,161),ChipUV(Kind,.3,161)},FVector(cos(M),sin(M),.6).GetSafeNormal());
    }
}
void PutChip(int Kind,FVector P,double Turn){
    if(ChipsUsed>=Chips.Num()) Chips.AddDefaulted();
    auto& V=Chips[ChipsUsed++];
    if(!V.Mesh.IsValid() || V.Kind!=Kind){
        if(V.Mesh.IsValid()) V.Mesh->DestroyComponent();
        Lounge::Surface S; ChipSurface(S,Kind,FVector::ZeroVector,0);
        V.Mesh=Mesh(S,Print,true); V.Kind=Kind;
    }
    V.Mesh->SetRelativeLocationAndRotation(P,FRotator(0,Turn,0));
    V.Mesh->SetVisibility(true);
}
// Largest denominations at the bottom, like a dealer cuts them.
void Pile(float Amount,FVector P){
    int Left=FMath::RoundToInt(Amount*2), N=0, Column=0;
    for(int K=6;K>=0;--K){
        const int Unit=FMath::RoundToInt(Value[K]*2);
        while(Left>=Unit && N<32){
            const double Jx=sin(N*12.7)*.18, Jy=cos(N*7.3)*.18;
            PutChip(K,P+FVector(Jx+Column*7.4,Jy,(N%12)*ChipH+.05),(N*47)%360*.15);
            Left-=Unit; ++N; if(N%12==0) ++Column;
        }
    }
}

// ------------------------------------------------------------------ set dressing
void Sign(FVector P,const FString& Text,float Size,FColor Color){
    auto* L=NewObject<UTextRenderComponent>(Owner.Get());
    L->SetupAttachment(Frame.Get());
    L->SetRelativeLocation(P); L->SetRelativeRotation(FRotator(0,-90,0));
    L->SetHorizontalAlignment(EHTA_Center); L->SetVerticalAlignment(EVRTA_TextCenter);
    L->SetTextRenderColor(Color); L->SetWorldSize(Size); L->SetText(FText::FromString(Text));
    L->RegisterComponent();
}
void Lamp(FVector P,FLinearColor C,float Power,float Radius,bool Shadows){
    auto* L=NewObject<UPointLightComponent>(Owner.Get());
    L->SetupAttachment(Frame.Get());
    L->SetRelativeLocation(P); L->SetLightColor(C); L->SetIntensity(Power); L->SetAttenuationRadius(Radius);
    L->SetSourceRadius(9); L->SetCastShadows(Shadows); L->RegisterComponent();
}
// A convex side profile (x, z) extruded between two y planes.
void Prism(Lounge::Surface& S,const TArray<FVector2D>& Side,double Y0,double Y1){
    auto UV=[](double A,double B){ return FVector2D(A/34.,B/34.); };
    for(double Y:{Y0,Y1}){
        TArray<FVector> P; TArray<FVector2D> T;
        for(const auto& V:Side){ P.Add({V.X,Y,V.Y}); T.Add(UV(V.X,V.Y)); }
        Flat(S,P,T,FVector(0,Y==Y0?-1:1,0));
    }
    for(int I=0;I<Side.Num();++I){
        const FVector2D A=Side[I], B=Side[(I+1)%Side.Num()], E=B-A;
        const double L=E.Size();
        Flat(S,{{A.X,Y0,A.Y},{B.X,Y0,B.Y},{B.X,Y1,B.Y},{A.X,Y1,A.Y}},{UV(0,Y0),UV(L,Y0),UV(L,Y1),UV(0,Y1)},FVector(E.Y,0,-E.X).GetSafeNormal());
    }
}
void Shoe(FVector P,double Yaw){
    auto Put=[&](Lounge::Surface& S,UMaterialInterface* Mat){ Mesh(S,Mat,true)->SetRelativeLocationAndRotation(P,FRotator(0,Yaw,0)); };
    Lounge::Surface Wood,Cardstock,TopCard;
    const TArray<FVector2D> Cheek={{-11,0},{11,0},{11,3},{-6,12},{-11,12}};
    Prism(Wood,Cheek,-7.2,-5.6); Prism(Wood,Cheek,5.6,7.2);
    Prism(Wood,{{-11,0},{-8,0},{-8,11},{-11,11}},-5.6,5.6);
    Prism(Cardstock,{{-8,.6},{8.6,.6},{8.6,2.4},{-6,10.2},{-8,10.2}},-5.3,5.3);
    Flat(TopCard,{{-6,5.3,10.26},{-6,-5.3,10.26},{8.6,-5.3,2.46},{8.6,5.3,2.46}},{Cell(52,0,0),Cell(52,1,0),Cell(52,1,1),Cell(52,0,1)},FVector(.47,0,.88));
    Put(Wood,Walnut); Put(Cardstock,Paint(FLinearColor(.72,.68,.58))); Put(TopCard,Print);
    const FRotator Turn(0,Yaw,0);
    for(int S:{-1,1}){
        Solid(P+Turn.RotateVector({2.5,S*6.4,7.6}),{19.4,1.9,.7},Brass,FRotator(-27.9,Yaw,0));
        Solid(P+Turn.RotateVector({-8.5,S*6.4,12.2}),{5.2,1.9,.7},Brass,Turn);
    }
    Solid(P+Turn.RotateVector({11.1,0,1.4}),{.8,14.6,2.8},Brass,Turn);
    Solid(P+Turn.RotateVector({-8,0,12.4}),{3,11,3},Brass,FRotator(0,Yaw,90),TEXT("Cylinder"));
}
void BuildTable(){
    { // printed layout
        Lounge::Surface S;
        S.Grid(96,24,[](double U,double V){
            const double T=FMath::Clamp(U,0.,1.)*PI, X=-HalfW*cos(T), Low=Back-Depth*sin(T);
            return FVector(X,Low+(Back-Low)*V,0);
        });
        for(int I=0;I<S.Points.Num();++I){
            S.Normals[I]=FVector::UpVector;
            S.UV[I]=FVector2D((HalfW-S.Points[I].X)/(2*HalfW),(Back-S.Points[I].Y)/Depth);
            S.Tangents[I]=FProcMeshTangent(FVector(-1,0,0),false);
        }
        Attach(S,FVector::ZeroVector,Cloth);
    }
    Sweep(1.2,.5,1.1,.9,Brass);                 // bead between cloth and cushion
    Sweep(10,2.4,8.4,4.6,Leather,.72);          // padded armrest
    Sweep(18.2,1.6,1.0,1.1,Brass);
    Sweep(13.5,-6.5,5.2,7.2,Walnut,.45);        // apron
    Sweep(16.8,-14.4,1.3,.8,Brass);
    Sweep(5,-13,7,2.2,Walnut,.5);
    { // carcass under the cloth
        Lounge::Surface S;
        S.Grid(64,2,[](double U,double V){
            const double T=FMath::Clamp(U,0.,1.)*PI, X=-HalfW*cos(T), Low=Back-Depth*sin(T);
            return FVector(X,Low+(Back-Low)*V,-13);
        });
        Attach(S,FVector::ZeroVector,Paint(FLinearColor(.02,.01,.006)));
    }
    // Dealer's side: walnut ledge with a leather wrist pad at each end of the tray.
    Solid({0,Back+4,-6},{2*HalfW+36,9,13},Walnut);
    Solid({0,Back+4,.8},{2*HalfW+36,8,.8},Brass);
    for(int S:{-1,1}){
        Solid({S*(HalfW+10.),Back-1,2.4},{17,12,9},Leather,FRotator::ZeroRotator,TEXT("Sphere"));
        // Turned pedestals with brass collars and feet.
        Lounge::Surface Column,Trim;
        Column.Turn({0,0,0},{{.01,0},{20,0},{13,6},{8,14},{7,40},{11,58},{9,66},{16,76},{.01,77}});
        Trim.Ring({0,0,7},17,1.6); Trim.Ring({0,0,40},8,1.1); Trim.Ring({0,0,70},13,1.2);
        Attach(Column,{S*55.,8,FloorZ},Walnut); Attach(Trim,{S*55.,8,FloorZ},Brass);
    }
    Sweep(-22,FloorZ+18,2,2,Brass);             // foot rail
    // Chip tray with the house bank lying on edge.
    Solid({0,31,.35},{66,15,.6},Paint(FLinearColor(.008,.008,.01)));
    for(int S:{-1,1}) Solid({S*33.4,31,1.5},{1.2,16,3},Brass);
    for(int S:{-1,1}) Solid({0,31+S*7.9,1.5},{68,1.2,3},Brass);
    const int Bank[10]={6,5,5,4,4,4,2,2,3,1};
    for(int C=0;C<10;++C){
        Lounge::Surface S;
        for(int I=0;I<12-(C*5)%4;++I) ChipSurface(S,Bank[C],{0,0,I*1.02},I*.37);
        auto* M=Mesh(S,Print,false);
        M->SetRelativeLocationAndRotation(FVector(-29.2+C*6.5,37.2,2.6),FRotator(0,0,-90));
        M->SetRelativeScale3D(FVector(.82,.82,.95));
    }
    Shoe({-69,23,0},-20);
    // Discard holder at the dealer's right.
    Solid(DiscardAt+FVector(0,0,-.5),{14,18,.8},Paint(FLinearColor(.14,.006,.012)));
    for(int S:{-1,1}) Solid(DiscardAt+FVector(S*6.8,0,3),{.7,18,7},Paint(FLinearColor(.2,.008,.018)));
    Solid(DiscardAt+FVector(0,8.6,3),{14,.7,7},Paint(FLinearColor(.2,.008,.018)));
    DiscardStack=Solid(DiscardAt+FVector(0,0,.5),{10.4,14.6,1},Paint(FLinearColor(.75,.7,.62)));
    DiscardStack->SetVisibility(false);
    // Table limit placard.
    const FVector Card(84,14,0);
    Solid(Card+FVector(0,0,.5),{17,6,1},Brass);
    Solid(Card+FVector(0,0,7),{19,1.2,12},Brass);
    Solid(Card+FVector(0,-.7,7),{17.6,.3,10.6},Paint(FLinearColor(.006,.006,.008)));
    Sign(Card+FVector(0,-1,10),TEXT("BLACKJACK"),2.7f,FColor(255,214,130));
    Sign(Card+FVector(0,-1,6.6),TEXT("$5  -  $500"),2.6f,FColor(245,236,210));
    Sign(Card+FVector(0,-1,3.6),TEXT("6 DECKS / S17"),1.7f,FColor(200,190,160));
    // A drink on a brass coaster for each house player.
    for(int S:{-1,1}){
        const FVector G=Rim(S<0?.74:PI-.74,3,7.4);
        Solid(G,{9,9,.7},Brass,FRotator::ZeroRotator,TEXT("Cylinder"));
        Solid(G+FVector(0,0,3.6),{6,6,6.4},Paint(S<0?FLinearColor(.36,.11,.012):FLinearColor(.24,.012,.03)),FRotator::ZeroRotator,TEXT("Cylinder"));
        Solid(G+FVector(0,0,7.2),{6.4,6.4,.8},Paint(FLinearColor(.75,.82,.86)),FRotator::ZeroRotator,TEXT("Cylinder"));
    }
}
void BuildRoom(){
    const auto Carpet=Paint(FLinearColor(.055,.006,.012)), Night=Paint(FLinearColor(.006,.014,.018));
    Solid({0,-20,FloorZ-3},{640,660,6},Carpet);
    for(int X=-5;X<=5;++X) for(int Y=-5;Y<=4;++Y){
        Solid({X*56.,Y*56.,FloorZ+.2},{19,19,.3},Brass,FRotator(0,45,0));
        Solid({X*56.,Y*56.,FloorZ+.4},{14,14,.3},Carpet,FRotator(0,45,0));
    }
    // Back wall: walnut wainscot, deep green damask panels, pilasters and a cornice.
    Solid({0,214,60},{620,8,310},Night);
    Solid({0,207,-48},{620,8,88},Walnut);
    Solid({0,202,-2},{620,4,3},Brass);
    for(int I=-4;I<=4;++I){
        Solid({I*64.,202,-48},{46,2,62},Brass);
        Solid({I*64.,200.6,-48},{43,2,59},Walnut);
    }
    for(int I=-2;I<=2;++I){
        const double X=I*112.;
        Solid({X,208,70},{82,4,124},Brass);
        Solid({X,205.5,70},{77,4,119},I==0?Walnut:Paint(FLinearColor(.006,.052,.036)));
        if(I){
            for(int K=-2;K<=2;++K) for(int J=-3;J<=3;++J) Solid({X+K*14.+(J&1)*7,203,70+J*16.},{4,1,4},Brass,FRotator(45,0,0));
        }
    }
    for(int I=-3;I<=2;++I){
        const double X=(I+.5)*112.;
        Solid({X,204,55},{15,10,230},Walnut);
        for(int S:{-1,1}) Solid({X+S*4.,198,55},{1.4,1.4,216},Brass);
        // Sconce between panels.
        if(I>-3 && I<2){
            Solid({X,195,72},{4,8,4},Brass);
            Solid({X,190,80},{13,13,14},Paint(FLinearColor(.9,.7,.4)),FRotator::ZeroRotator,TEXT("Cylinder"));
            Solid({X,190,88},{15,15,2},Brass,FRotator::ZeroRotator,TEXT("Cylinder"));
            Lamp({X,178,82},FLinearColor(1,.56,.24),260,190,false);
        }
    }
    Solid({0,203,141},{620,12,10},Walnut); Solid({0,196,135},{620,3,3},Brass);
    // Centre medallion behind the dealer.
    Solid({0,201,92},{58,2,58},Brass,FRotator(0,0,90),TEXT("Cylinder"));
    Solid({0,199.5,92},{50,2,50},Night,FRotator(0,0,90),TEXT("Cylinder"));
    Sign({0,197,100},TEXT("21"),24,FColor(255,206,110));
    Sign({0,197,79},TEXT("THE MAD ROOM"),5,FColor(236,220,180));
    // Velvet drapes on the sides.
    for(int S:{-1,1}){
        Solid({S*318.,-20,60},{8,500,310},Night);
        for(int I=0;I<19;++I){
            const double Y=190-I*24.;
            Solid({S*(300.+(I%2)*7),Y,40},{26,26,264},Leather,FRotator::ZeroRotator,TEXT("Cylinder"));
        }
        Solid({S*291.,-20,-20},{6,460,4},Brass);
    }
}
void Seat(FVector Feet,double Hip){
    Lounge::Surface Hide,Metal;
    const double Top=Hip-6-FloorZ;
    Metal.Turn({0,0,0},{{.01,0},{20,0},{19,3},{5,6},{4,Top-9},{15,Top-6},{.01,Top-5}});
    Metal.Ring({0,0,22},15,1.2);
    Hide.Turn({0,0,0},{{.01,Top-6},{19,Top-5},{21,Top-2},{19,Top},{.01,Top+.5}});
    Attach(Metal,{Feet.X,Feet.Y,FloorZ},Brass); Attach(Hide,{Feet.X,Feet.Y,FloorZ},Leather);
}
void Pose(const People::Seated& Who,int K,FVector Palm,double Turn){
    if(!Who.U[K] || !Who.L[K] || !Who.H[K]) return;
    const int D=K?1:-1;
    const FVector Shoulder(D*Who.W,-2,47);
    FVector Reached=Palm-Shoulder;
    if(Reached.Size()>66) Palm=Shoulder+Reached.GetSafeNormal()*66;
    const FVector Elbow=(Shoulder+Palm)*.5+FVector(D*8,9,-9);
    People::Bend(Who.U[K],Shoulder,Elbow); People::Bend(Who.L[K],Elbow,Palm);
    Who.H[K]->SetRelativeLocationAndRotation(Palm,FRotator(0,Turn,0));
}
void BuildPeople(){
    Croupier=People::WheelGuest(Owner.Get(),Home+FVector(0,58,FloorZ),0,0,false);
    for(int K=0;K<2;++K) Pose(Croupier,K,FVector((K?1:-1)*31,-29,9),0);
    for(int I=0;I<2;++I){
        const double T=I?PI-.8:.8;
        const FVector Sit=Rim(T,36,0);
        const FVector Face=-FVector(-cos(T)/HalfW,-sin(T)/Depth,0).GetSafeNormal();
        const float Yaw=FMath::RadiansToDegrees(FMath::Atan2(Face.X,-Face.Y));
        const double Hip=-25;
        Guest[I]=People::WheelGuest(Owner.Get(),Home+FVector(Sit.X,Sit.Y,Hip-57),Yaw,I?3:1,true);
        for(int K=0;K<2;++K) Pose(Guest[I],K,FVector((K?1:-1)*14,-31,35),0);
        Seat(Sit,Hip);
    }
}

// ------------------------------------------------------------------ presentation
int Arrived(const Hand& H){
    int N=0;
    for(const auto& D:H.Held) if(At.IsValidIndex(D.Serial) && Clock>=At[D.Serial]) ++N;
    return N;
}
bool Busy(){ return At.Num() && Clock<At.Last()+Flight+.12f; }
void Schedule(){
    while(Scheduled<Game.Serial){
        LastAt=FMath::Max(Clock+.02f,LastAt+Gap);
        At.Add(LastAt); ++Scheduled;
    }
}
void NewRound(){
    for(const auto& C:Cards_) Discarded+=C.Landed;
    for(auto& C:Cards_){ if(C.Mesh.IsValid()) C.Mesh->DestroyComponent(); C=CardView(); }
    At.Reset(); Scheduled=0; LastAt=Clock;
}
double HandX(int H,int Count){ return -(H-(Count-1)*.5)*(Count>2?27.:32.); }
void Place(const Cards::Card C,int Serial,FVector P,double Yaw,double Scale,bool FaceDown,float FlipAt){
    if(!Cards_.IsValidIndex(Serial) || !At.IsValidIndex(Serial) || Clock<At[Serial]) return;
    auto& V=Cards_[Serial];
    const int Face=C.Suit*13+C.Rank-2;
    if(!V.Mesh.IsValid() || V.Face!=Face){
        if(V.Mesh.IsValid()) V.Mesh->DestroyComponent();
        Lounge::Surface S; CardSurface(S,Face,10.4,14.6);
        V.Mesh=Mesh(S,Print,true); V.Face=Face; V.Landed=false;
        V.Mesh->SetRelativeLocation(ShoeMouth);
        Reach[0]=.5f; ReachTo[0]=ShoeMouth;
    }
    const float U=FMath::Clamp((Clock-At[Serial])/Flight,0.f,1.f);
    const float E=U*U*(3-2*U);
    FVector Where=FMath::Lerp(ShoeMouth,P,double(E));
    Where.Z+=5*sin(E*PI);
    if(U>=1){
        if(!V.Landed){ V.Landed=true; }
        Where=FMath::Lerp(V.Mesh->GetRelativeLocation(),P,.22);
    }
    double Roll=FaceDown?180:0;
    if(FlipAt>=0 && Clock>=FlipAt){
        const float F=FMath::Clamp((Clock-FlipAt)/Flight,0.f,1.f);
        Roll=180*(1-F); Where.Z+=6*sin(F*PI);
    }
    V.Mesh->SetRelativeLocationAndRotation(Where,FRotator(0,Yaw+(1-E)*40,Roll));
    V.Mesh->SetRelativeScale3D(FVector(Scale,Scale,1));
}
void Paint3D(){
    ChipsUsed=0;
    const bool Fresh=Game.State==Phase::Betting || Game.Mine.empty();
    const bool Done=Game.State==Phase::Settled && !Busy();
    // Player hands
    const int Hands=int(Game.Mine.size());
    for(int H=0;H<Hands;++H){
        const Hand& Mine=Game.Mine[H];
        const int N=Arrived(Mine);
        const double X=HandX(H,Hands);
        for(int I=0;I<int(Mine.Held.size());++I){
            const auto& D=Mine.Held[I];
            Place(D.C,D.Serial,{X-(I-(N-1)*.5)*5.6,-21+I*1.3,.18+I*.16},0,1.,false,-1);
        }
        const FVector Spot(X,Hands>1?-39.:-39.5,0);
        if(!Done || Mine.Paid>0) Pile(Mine.Bet,Spot);
        if(Done && Mine.Paid>Mine.Bet) Pile(Mine.Paid-Mine.Bet,Spot+FVector(8.6,-1,0));
    }
    if(Fresh) Pile(Stake,{Circle[1].X,Circle[1].Y,0});
    // Dealer
    const int N=Arrived(Game.Dealer);
    const double Step=FMath::Min(11.,44./FMath::Max(1,N));
    for(int I=0;I<int(Game.Dealer.Held.size());++I){
        const auto& D=Game.Dealer.Held[I];
        const float FlipAt=I==1 && At.IsValidIndex(Game.HoleSerial)?At[Game.HoleSerial]:-1;
        Place(D.C,D.Serial,{-(I-(N-1)*.5)*Step,13,.18+I*.14},0,1.,I==1,FlipAt);
    }
    // House players
    for(int S:{0,2}){
        const Hand& H=Game.Side[S];
        const double Side=S==0?-1:1;
        const int M=Arrived(H);
        for(int I=0;I<int(H.Held.size());++I){
            const auto& D=H.Held[I];
            Place(D.C,D.Serial,{Side*52-(I-(M-1)*.5)*4.4,-6+I*1.1,.18+I*.14},Side*24,.8,false,-1);
        }
        const float Bet=Fresh?Game.SideBet[S]:H.Bet;
        const FVector Spot(Circle[S].X,Circle[S].Y,0);
        if(!Done || H.Paid>0) Pile(Bet,Spot);
        if(Done && H.Paid>H.Bet) Pile(H.Paid-H.Bet,Spot+FVector(8.4,0,0));
    }
    if(Game.Insurance>0 && (!Done || Game.InsurancePaid>0)){
        Pile(Game.Insurance,{19,-20,0});
        if(Done && Game.InsurancePaid>0) Pile(Game.InsurancePaid-Game.Insurance,{27,-20,0});
    }
    for(int I=ChipsUsed;I<Chips.Num();++I) if(Chips[I].Mesh.IsValid()) Chips[I].Mesh->SetVisibility(false);
    if(DiscardStack.IsValid()){
        const float Tall=FMath::Min(8.f,(Discarded%234)*.04f);
        DiscardStack->SetVisibility(Discarded>0);
        DiscardStack->SetRelativeLocation(DiscardAt+FVector(0,0,Tall*.5));
        DiscardStack->SetRelativeScale3D(FVector(.104,.146,FMath::Max(.002f,Tall*.01f)));
    }
}
void Animate(float Dt){
    // The dealer reaches from the shoe to wherever the newest card is flying.
    FVector Target=FVector::ZeroVector; bool Live=false;
    for(int I=0;I<Cards_.Num();++I){
        if(!Cards_[I].Mesh.IsValid() || !At.IsValidIndex(I)) continue;
        const float Age=Clock-At[I];
        if(Age>=0 && Age<Flight+.1f){ Target=Cards_[I].Mesh->GetRelativeLocation(); Live=true; }
    }
    if(Croupier.Body){
        const FTransform World=Frame->GetComponentTransform();
        for(int K=0;K<2;++K){
            const int D=K?1:-1;
            const bool Uses=Live && (Target.X<12?K==0:K==1);
            const FVector Rest(D*31,-29,9+.35*sin(Clock*1.3+K));
            static FVector Now[2]={{-31,-29,9},{31,-29,9}};
            FVector Want=Rest;
            if(Uses) Want=Croupier.Body->GetComponentTransform().InverseTransformPosition(World.TransformPosition(Target+FVector(0,3,5)));
            Now[K]=FMath::Lerp(Now[K],Want,double(1-FMath::Exp(-Dt*(Uses?16.f:7.f))));
            Pose(Croupier,K,Now[K],0);
        }
        if(Croupier.Head){
            const float Look=Live?FMath::Clamp(float(Target.X)*.45f,-28.f,28.f):6*sin(Clock*.37);
            Croupier.Head->SetRelativeRotation(FMath::RInterpTo(Croupier.Head->GetRelativeRotation(),FRotator(0,Look,0),Dt,5));
        }
    }
    for(int I=0;I<2;++I) if(Guest[I].Head)
        Guest[I].Head->SetRelativeRotation(FRotator(2*sin(Clock*.6+I*2),9*sin(Clock*.23+I*4),sin(Clock*.41+I)));
}

// ------------------------------------------------------------------ actions
FString Cash(float V){ return FMath::IsNearlyEqual(V,FMath::RoundToFloat(V))?FString::Printf(TEXT("$%.0f"),V):FString::Printf(TEXT("$%.2f"),V); }
void Say(const FString& S,float T=2.4f){ Note=S; NoteTime=T; }
enum class Move { Deal, Hit, Stand, Double, Split, Insure, Decline, More, Less, Clear, Leave };
void Act(Move M,const Io& In){
    float& Rack=*In.Rack;
    if(Busy() && M!=Move::Leave) return;
    const float Unit=*In.Chip;
    const bool Between=!Game.InRound();
    auto Effect=[&](const TCHAR* N,float L){ if(In.Sound) In.Sound(N,L); };
    auto Voice=[&](const TCHAR* N,float L){ if(In.Call) In.Call(N,L); };
    switch(M){
    case Move::More: case Move::Less: case Move::Clear: {
        if(!Between) return;
        if(Game.State==Phase::Settled){ NewRound(); Game.State=Phase::Betting; Game.Mine.clear(); Game.Dealer=Hand(); for(auto& S:Game.Side) S=Hand(); Game.Insurance=Game.InsurancePaid=0; }
        const float Next=M==Move::Clear?0:M==Move::Less?FMath::Max(0.f,Stake-Unit):FMath::Min(float(MaxBet),Stake+Unit);
        if(M==Move::More&&Stake>=MaxBet) Say(TEXT("Table maximum is $500"));
        else if(Next>Rack) Say(TEXT("Not enough in the rack"));
        else { Effect(Next>Stake?TEXT("chips_push"):TEXT("ui_click"),.55f); Stake=Next; }
        return;
    }
    case Move::Deal: {
        if(!Between) return;
        if(Stake<MinBet){ Say(TEXT("Table minimum is $5")); return; }
        if(Stake>Rack){ Say(TEXT("Not enough in the rack  /  lower the bet")); return; }
        NewRound();
        const int Shuffled=Game.Shuffles;
        if(!Game.Deal(Stake,Rack)) return;
        ++Deals; Announced=0;
        if(Game.Shuffles!=Shuffled){ Effect(TEXT("card_shuffle"),.7f); Discarded=0; Say(TEXT("Fresh shoe")); LastAt=Clock+1.1f; }
        else Say(FString(),0);
        Effect(TEXT("chips_push"),.6f); Voice(TEXT("pk_deal"),.75f);
        break;
    }
    case Move::Hit: Game.Hit(Rack); break;
    case Move::Stand: Game.Stand(Rack); break;
    case Move::Double:
        if(Game.Double(Rack)) Effect(TEXT("chips_push"),.6f); else if(Game.State==Phase::Player) Say(TEXT("Cannot double this hand"));
        break;
    case Move::Split:
        if(Game.Split(Rack)) Effect(TEXT("chips_push"),.6f); else if(Game.State==Phase::Player) Say(TEXT("Cannot split this hand"));
        break;
    case Move::Insure:
        if(Game.State!=Phase::Insurance) return;
        if(!Game.Insure(true,Rack)){ Say(TEXT("Not enough for insurance")); return; }
        Effect(TEXT("chips_push"),.6f); break;
    case Move::Decline: Game.Insure(false,Rack); break;
    default: break;
    }
    Schedule();
}
void Enter(const Io& In){
    Sat=true; Zoom=0;
    FovBefore=In.Camera->GetCameraComponent()->FieldOfView;
    ViewBefore=In.Camera->GetActorTransform();
    ShownRack=*In.Rack;
}
void Exit(const Io& In){
    Sat=false;
    In.Camera->SetActorTransform(ViewBefore);
    In.Camera->GetCameraComponent()->SetFieldOfView(FovBefore);
}
void Aim(const Io& In){
    const FVector Sway(1.3*sin(Clock*.47),0,.7*sin(Clock*.71));
    const FVector Eye=Home+FVector(0,-176,108)+Sway, Look=Home+FVector(0,-2,10);
    In.Camera->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
    In.Camera->GetCameraComponent()->SetFieldOfView(70-Zoom);
}
bool Buttons(const Io& In,TArray<TPair<FString,Move>>& Out){
    Out.Reset();
    if(Busy()) return false;
    if(Game.State==Phase::Insurance){
        Out.Emplace(TEXT("Y   INSURE  ")+Cash(Game.InsuranceCost()),Move::Insure);
        Out.Emplace(TEXT("N   NO INSURANCE"),Move::Decline);
    }else if(Game.State==Phase::Player){
        const float Rack=In.Rack?*In.Rack:ShownRack;
        if(Game.CanHit()) Out.Emplace(TEXT("H   HIT"),Move::Hit);
        Out.Emplace(TEXT("S   STAND"),Move::Stand);
        if(Game.CanDouble(Rack)) Out.Emplace(TEXT("D   DOUBLE"),Move::Double);
        if(Game.CanSplit(Rack)) Out.Emplace(TEXT("P   SPLIT"),Move::Split);
    }else{
        Out.Emplace(TEXT("-  CHIP"),Move::Less);
        Out.Emplace(FString::Printf(TEXT("SPACE   DEAL  $%g"),Stake),Move::Deal);
        Out.Emplace(TEXT("+  CHIP"),Move::More);
    }
    return true;
}
FBox2D ButtonBox(int I,int N,float W,float H,float K){
    const float Wide=218*K, Gapx=12*K, Left=W*.5f-(N*Wide+(N-1)*Gapx)*.5f+I*(Wide+Gapx);
    return FBox2D(FVector2D(Left,H-108*K),FVector2D(Left+Wide,H-62*K));
}

// ------------------------------------------------------------------ scripted review
void Script(const Io& In,float Dt){
    const float Was=ReviewClock; ReviewClock+=Dt;
    auto At_=[&](float T){ return Was<T && ReviewClock>=T; };
    auto Shot=[&](float T,const TCHAR* Name){ if(At_(T)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false); };
    auto Log=[&](const TCHAR* Tag){ UE_LOG(LogTemp,Display,TEXT("BlackjackCheck %s rack=%.2f hands=%d dealer=%d state=%d"),Tag,*In.Rack,int(Game.Mine.size()),Game.Dealer.Count().Value,int(Game.State)); };
    auto R=[](int Rank,int Suit){ return Cards::Card{Rank,Suit}; };
    Shot(3.f,TEXT("BJ0_betting.png"));
    if(At_(3.5f)){
        Game.Stack({R(13,3),R(8,0),R(14,1),R(6,2), R(9,0),R(8,1),R(7,3),R(13,0), R(3,2),R(10,1),R(12,3),R(9,2)});
        Act(Move::Deal,In); Log(TEXT("dealt"));
    }
    Shot(5.f,TEXT("BJ1a_dealing.png"));
    Shot(8.f,TEXT("BJ1_dealt.png"));
    if(At_(8.5f)){ Act(Move::Split,In); Log(TEXT("split")); }
    Shot(11.f,TEXT("BJ2_split.png"));
    if(At_(11.5f)){ Act(Move::Double,In); Log(TEXT("double")); }
    Shot(14.f,TEXT("BJ3_double.png"));
    if(At_(14.5f)){ Act(Move::Stand,In); Log(TEXT("stand")); }
    Shot(18.5f,TEXT("BJ4_settled.png"));
    if(At_(19.f)){
        Game.Stack({R(10,3),R(14,0),R(5,1),R(14,2), R(7,0),R(13,1),R(12,3),R(9,0), R(2,2),R(4,1),R(8,3)});
        Act(Move::Deal,In); Log(TEXT("ace up"));
    }
    Shot(23.f,TEXT("BJ5_insurance.png"));
    if(At_(23.5f)){ Act(Move::Decline,In); Log(TEXT("declined")); }
    Shot(28.f,TEXT("BJ6_blackjack.png"));
    if(At_(28.5f)) Zoom=20;
    Shot(29.5f,TEXT("BJ7_closeup.png"));
    if(At_(30.f)){ Log(TEXT("leave")); Exit(In); }
    Shot(33.f,TEXT("BJ8_floor.png"));
    if(ReviewClock>34.f) FPlatformMisc::RequestExit(false);
}
// ------------------------------------------------------------------ keyboard check
// -BlackjackKeys presses real keys through the player controller and logs what happened.
struct Tap { FKey Key; const TCHAR* Then; int Stack; };
void KeyCheck(const Io& In){
    auto R=[](int Rank){ return Cards::Card{Rank,1}; };
    static const Tap Taps[]={
        {EKeys::J,TEXT("sit"),0},{EKeys::Three,TEXT("chip10"),0},{EKeys::Up,TEXT("up"),0},{EKeys::Down,TEXT("down"),0},
        {EKeys::BackSpace,TEXT("clear"),0},{EKeys::SpaceBar,TEXT("under-min"),0},{EKeys::Right,TEXT("right"),0},{EKeys::Right,TEXT("right"),0},
        {EKeys::L,TEXT("ledger-ignored"),0},{EKeys::SpaceBar,TEXT("deal-pair"),1},{EKeys::P,TEXT("split"),0},{EKeys::H,TEXT("hit"),0},
        {EKeys::S,TEXT("stand"),0},{EKeys::D,TEXT("double"),0},{EKeys::SpaceBar,TEXT("deal-ace"),2},{EKeys::Y,TEXT("insure"),0},
        {EKeys::J,TEXT("leave-J"),0},{EKeys::J,TEXT("sit-again"),0},{EKeys::SpaceBar,TEXT("deal-ace"),2},{EKeys::N,TEXT("decline"),0},
        {EKeys::S,TEXT("stand"),0},{EKeys::Escape,TEXT("leave-Esc"),0}};
    static int Step=0; static float Wait=3.f; static bool Down=false;
    Wait-=In.Dt;
    if(Wait>0) return;
    if(Step>=UE_ARRAY_COUNT(Taps)){ FPlatformMisc::RequestExit(false); return; }
    const Tap& T=Taps[Step];
    auto Send=[&](EInputEvent E){ In.PC->InputKey(FInputKeyEventArgs::CreateSimulated(T.Key,E,E==IE_Pressed?1.f:0.f)); };
    if(!Down){
        if(T.Stack==1) Game.Stack({R(9),R(8),R(10),R(9),R(7),R(8),R(10),R(3),R(2),R(4),R(5),R(6)});
        if(T.Stack==2) Game.Stack({R(9),R(10),R(9),R(14),R(9),R(9),R(8),R(7)});
        Send(IE_Pressed); Down=true; Wait=.15f;
    }else{
        Send(IE_Released); Down=false; ++Step;
        Wait=T.Stack || T.Key==EKeys::P || T.Key==EKeys::S || T.Key==EKeys::D || T.Key==EKeys::Y || T.Key==EKeys::N || T.Key==EKeys::H?6.f:.6f;
        UE_LOG(LogTemp,Display,TEXT("BlackjackKey %-14s seated=%d chip=%g bet=%g rack=%.2f state=%d hands=%d insurance=%g"),T.Then,int(Sat),*In.Chip,Stake,*In.Rack,int(Game.State),int(Game.Mine.size()),Game.Insurance);
    }
}
} // namespace

void Build(AActor* Root){
    Owner=Root;
    Review=FParse::Param(FCommandLine::Get(),TEXT("BlackjackReview"));
    Sat=false; Clock=ReviewClock=0; Stake=25; Deals=Discarded=0;
    Game=Table(FPlatformTime::Cycles64());
    At.Reset(); Scheduled=0; LastAt=0; Chips.Reset(); ChipsUsed=0;
    Cards_.Reset(); Cards_.SetNum(96);
    Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_BlackjackCloth.M_BlackjackCloth"));
    Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_BlackjackPrint.M_BlackjackPrint"));
    Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    Leather=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    Brass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass"));
    if(!Cloth || !Print) UE_LOG(LogTemp,Error,TEXT("Blackjack print materials missing: run Tools/blackjack_surface.py"));
    auto* Node=NewObject<USceneComponent>(Root);
    Node->SetupAttachment(Root->GetRootComponent());
    Node->SetRelativeLocation(Home);
    Node->RegisterComponent();
    Frame=Node;
    BuildTable(); BuildRoom(); BuildPeople();
    Lamp({0,-18,132},FLinearColor(1,.86,.66),1500,430,true);
    Lamp({-150,-120,90},FLinearColor(.75,.84,1),420,420,false);
    Lamp({150,-120,90},FLinearColor(1,.72,.5),420,420,false);
    Lamp({0,130,135},FLinearColor(1,.7,.45),520,340,false);
    Paint3D();
}
bool Seated(){ return Sat; }
bool Run(const Io& In){
    if(!Owner.IsValid() || !In.PC || !In.Camera || !In.Rack || !In.Chip) return false;
    Player=In.PC;
    ChipShown=*In.Chip;
    static const bool Keyboard=FParse::Param(FCommandLine::Get(),TEXT("BlackjackKeys"));
    if(Keyboard) KeyCheck(In);
    auto Press=[&](FKey Key){ return !Review && In.PC->WasInputKeyJustPressed(Key); };
    if(Review){
        if(!Sat && ReviewClock==0 && In.CanSit){ Enter(In); ReviewClock=.001f; }
        if(ReviewClock>0){ Script(In,In.Dt); }
    }else if(!Sat){
        if(In.CanSit && Press(EKeys::J)) Enter(In);
        else return false;
        return true;
    }
    if(!Sat) return false;
    Clock+=In.Dt; NoteTime-=In.Dt;
    if(Press(EKeys::J)||Press(EKeys::Escape)){ Exit(In); return false; }
    if(Press(EKeys::MouseScrollUp)||Press(EKeys::Equals)) Zoom=FMath::Min(24.f,Zoom+4);
    if(Press(EKeys::MouseScrollDown)||Press(EKeys::Hyphen)) Zoom=FMath::Max(-6.f,Zoom-4);
    if(Press(EKeys::Home)) Zoom=0;
    const float Chips_[]={1,5,10,25,100,500};
    const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    for(int I=0;I<6;++I) if(Press(Numbers[I])){ *In.Chip=Chips_[I]; Say(FString::Printf(TEXT("$%g chip"),Chips_[I]),1.4f); }
    if(Press(EKeys::SpaceBar)||Press(EKeys::Enter)) Act(Move::Deal,In);
    if(Press(EKeys::H)) Act(Move::Hit,In);
    if(Press(EKeys::S)) Act(Move::Stand,In);
    if(Press(EKeys::D)) Act(Move::Double,In);
    if(Press(EKeys::P)) Act(Move::Split,In);
    if(Press(EKeys::Y)) Act(Move::Insure,In);
    if(Press(EKeys::N)) Act(Move::Decline,In);
    if(Press(EKeys::Up)||Press(EKeys::Right)) Act(Move::More,In);
    if(Press(EKeys::Down)||Press(EKeys::Left)) Act(Move::Less,In);
    if(Press(EKeys::BackSpace)) Act(Move::Clear,In);
    if(Press(EKeys::R) && *In.Rack<MinBet && !Game.InRound()){ *In.Rack=1000; Say(TEXT("Fresh rack")); }
    const bool Left=Press(EKeys::LeftMouseButton), Right=Press(EKeys::RightMouseButton);
    if(Left||Right){
        float MX,MY; int32 W,H; In.PC->GetViewportSize(W,H);
        if(In.PC->GetMousePosition(MX,MY)){
            const float K=FMath::Min(W/1440.f,H/810.f);
            TArray<TPair<FString,Move>> List; bool Used=false;
            if(Left && Buttons(In,List)) for(int I=0;I<List.Num();++I)
                if(ButtonBox(I,List.Num(),W,H,K).IsInside(FVector2D(MX,MY))){ Act(List[I].Value,In); Used=true; break; }
            FVector O,D;
            if(!Used && In.PC->DeprojectScreenPositionToWorld(MX,MY,O,D) && D.Z<-1e-4){
                const FVector Hit=O+D*((Home.Z-O.Z)/D.Z)-Home;
                if(FVector2D::Distance(FVector2D(Hit.X,Hit.Y),Circle[1])<10) Act(Left?Move::More:Move::Less,In);
            }
        }
    }
    Schedule();
    // Card sounds as each card leaves the shoe, then one result call.
    for(int I=0;I<At.Num();++I) if(At[I]>Clock-In.Dt && At[I]<=Clock && In.Sound) In.Sound(I==Game.HoleSerial?TEXT("card_flip"):TEXT("card_deal"),.7f);
    if(!Busy()){
        if(Game.State==Phase::Settled && Announced!=2){
            Announced=2;
            float Net=Game.InsurancePaid-Game.Insurance;
            for(const auto& H:Game.Mine) Net+=H.Paid-H.Bet;
            if(Net>0){ if(In.Sound) In.Sound(TEXT("chips_win"),.8f); if(In.Call) In.Call(TEXT("rl_win"),.7f); }
            else if(Net<0 && In.Call) In.Call(TEXT("rl_lose"),.55f);
            Say(Net>0?TEXT("You win ")+Cash(Net):Net<0?TEXT("House takes ")+Cash(-Net):FString(TEXT("Push  /  stake returned")),30);
        }else if((Game.State==Phase::Player||Game.State==Phase::Insurance) && Announced==0){
            Announced=1; if(In.Call) In.Call(TEXT("pk_act"),.6f);
        }
        ShownRack=*In.Rack;
    }else{
        float Held=Game.State==Phase::Settled?Game.InsurancePaid:0;
        if(Game.State==Phase::Settled) for(const auto& H:Game.Mine) Held+=H.Paid;
        ShownRack=*In.Rack-Held;
    }
    Paint3D();
    Animate(In.Dt);
    Aim(In);
    return true;
}

void Draw(AHUD* Hud,UCanvas* Canvas,float Rack){
    if(!Sat || !Hud || !Canvas || !Player) return;
    const float W=Canvas->SizeX, H=Canvas->SizeY, K=FMath::Min(W/1440.f,H/810.f);
    const FLinearColor Cream(.96,.89,.73), Gold(1,.65,.22), Night(.007,.011,.02,.9), Mint(.22,1,.66), Red(1,.34,.3);
    auto Label=[&](const FString& S,float X,float Y,float Scale,FLinearColor C){
        float TW,TH; Hud->GetTextSize(S,TW,TH,nullptr,Scale*K);
        Hud->DrawText(S,C,X-TW*.5f,Y-TH*.5f,nullptr,Scale*K);
    };
    auto Badge=[&](float X,float Y,float Wide,const FString& S,FLinearColor C,float Scale=1.15f){
        Hud->DrawRect(FLinearColor(.004,.008,.012,.82),X-Wide*K*.5,Y-15*K,Wide*K,30*K);
        Label(S,X,Y,Scale,C);
    };
    if(Player->WasInputKeyJustPressed(EKeys::F1)) Keys=!Keys;
    const float Shown=Busy()?ShownRack:Rack;
    float AtRisk=0;
    if(Game.InRound()){ AtRisk=Game.Insurance; for(const auto& Hd:Game.Mine) AtRisk+=Hd.Bet; }
    Badge(180*K,34*K,320,FString::Printf(TEXT("BLACKJACK   /   bet $%g   /   $%g chip"),Stake,ChipShown),Gold);
    Badge(W-190*K,34*K,340,FString::Printf(TEXT("Rack $%.2f   /   $%g in play"),Shown,AtRisk),Cream);
    FString Top=Game.State==Phase::Insurance?TEXT("Dealer shows an ace  /  insurance?"):
        Game.State==Phase::Player?(Game.Mine.size()>1?FString::Printf(TEXT("Hand %d of %d"),Game.Active+1,int(Game.Mine.size())):FString(TEXT("Your action"))):
        TEXT("Set your bet, then deal");
    if(Busy()) Top=TEXT("Dealing");
    if(NoteTime>0 && !Note.IsEmpty() && !Busy()) Top=Note;
    Badge(W*.5,34*K,430,Top,Mint,1.3f);
    // Totals and results float over their own cards.
    auto Tag=[&](FVector P,const FString& S,FLinearColor C,bool Active){
        FVector2D Screen;
        if(!Player->ProjectWorldLocationToScreen(Home+P,Screen)) return;
        float TW,TH; Hud->GetTextSize(S,TW,TH,nullptr,1.15f*K);
        if(Active) Hud->DrawRect(Gold,Screen.X-TW*.5f-12*K,Screen.Y-15*K,TW+24*K,30*K);
        Hud->DrawRect(FLinearColor(.004,.008,.012,.86),Screen.X-TW*.5f-10*K,Screen.Y-13*K,TW+20*K,26*K);
        Label(S,Screen.X,Screen.Y,1.15f,C);
    };
    auto Count=[&](const Hand& Hd){
        Hand Seen; for(const auto& D:Hd.Held) if(At.IsValidIndex(D.Serial) && Clock>=At[D.Serial]+Flight) Seen.Held.push_back(D);
        Seen.FromSplit=Hd.FromSplit;
        const Total T=Seen.Count();
        if(Seen.Held.empty()) return FString();
        if(Seen.Natural()) return FString(TEXT("BLACKJACK"));
        return T.Soft && T.Value<21?FString::Printf(TEXT("%d / %d"),T.Value-10,T.Value):FString::FromInt(T.Value);
    };
    auto Verdict=[&](const Hand& Hd,FLinearColor& C){
        switch(Hd.Result){
        case Outcome::Blackjack: C=Gold; return TEXT("BLACKJACK  +")+Cash(Hd.Paid-Hd.Bet);
        case Outcome::Win: C=Mint; return TEXT("WIN  +")+Cash(Hd.Paid-Hd.Bet);
        case Outcome::Push: C=Cream; return FString(TEXT("PUSH"));
        case Outcome::Lose: C=Red; return TEXT("LOSE  -")+Cash(Hd.Bet);
        case Outcome::Bust: C=Red; return TEXT("BUST  -")+Cash(Hd.Bet);
        default: return FString();
        }
    };
    if(!Game.Dealer.Held.empty()){
        const bool Open=At.IsValidIndex(Game.HoleSerial) && Clock>=At[Game.HoleSerial]+Flight;
        Hand Up; Up.Held.push_back(Game.Dealer.Held[0]);
        const FString S=Open?Count(Game.Dealer):Count(Up);
        if(!S.IsEmpty()) Tag({Arrived(Game.Dealer)*5.5+11,13,2},Open && Game.Dealer.Bust()?TEXT("BUST ")+S:S,Cream,false);
    }
    const int Hands=int(Game.Mine.size());
    for(int I=0;I<Hands;++I){
        const Hand& Hd=Game.Mine[I];
        FString S=Count(Hd); if(S.IsEmpty()) continue;
        FLinearColor C=Cream;
        if(Game.State==Phase::Settled && !Busy()) { const bool Natural=Hd.Result==Outcome::Blackjack; const FString V=Verdict(Hd,C); S=Natural?V:V+TEXT("   (")+S+TEXT(")"); }
        Tag({HandX(I,Hands),-31.8,2},S,C,Game.State==Phase::Player && Hands>1 && I==Game.Active);
    }
    for(int Sd:{0,2}){
        const Hand& Hd=Game.Side[Sd];
        FString S=Count(Hd); if(S.IsEmpty()) continue;
        FLinearColor C=Cream;
        if(Game.State==Phase::Settled && !Busy()){ const FString V=Verdict(Hd,C); FString Head; if(!V.Split(TEXT("  "),&Head,nullptr)) Head=V; S=Head+TEXT("  ")+S; }
        Tag({(Sd?1:-1)*52.,5,3},S,C,false);
    }
    Io Probe; float Money=Rack; Probe.Rack=&Money;
    TArray<TPair<FString,Move>> List;
    if(Buttons(Probe,List)){
        float MX=-1,MY=-1; Player->GetMousePosition(MX,MY);
        for(int I=0;I<List.Num();++I){
            const FBox2D B=ButtonBox(I,List.Num(),W,H,K);
            const bool Hot=B.IsInside(FVector2D(MX,MY));
            Hud->DrawRect(Hot?Cream:Gold,B.Min.X,B.Min.Y,B.GetSize().X,B.GetSize().Y);
            Hud->DrawRect(Hot?FLinearColor(.06,.23,.17):Night,B.Min.X+2*K,B.Min.Y+2*K,B.GetSize().X-4*K,B.GetSize().Y-4*K);
            Label(List[I].Key,B.GetCenter().X,B.GetCenter().Y,1.25f,Cream);
        }
    }
    if(Rack<MinBet && !Game.InRound() && !Busy()) Badge(W*.5,H-136*K,300,TEXT("R   fresh rack"),Gold);
    if(Keys){
        Badge(W*.5,H-42*K,1180,TEXT("Space deal   /   H hit   /   S stand   /   D double   /   P split   /   Y N insurance"),Cream,1.0f);
        Badge(W*.5,H-14*K,1180,TEXT("1-6 chip   /   Arrows or click circle: bet   /   Backspace clear   /   Scroll zoom   /   J or Esc leave   /   F1 hide"),Cream,1.0f);
    }else Label(TEXT("F1  controls"),W-70*K,H-12*K,.8f,FLinearColor(.96,.89,.73,.55f));
}
}
