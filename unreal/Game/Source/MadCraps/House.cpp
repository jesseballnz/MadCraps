#include "People.h"
#include "House.h"
#include "Cards.h"
#include "PokerGame.h"
#include "Roulette.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
namespace House {
static int Where=-1,Pocket=0,Straight=17,BetKind=Wheel::Red;
static float Stake=10,Spin=0;
static Poker::Game HandGame;
const Poker::Game& TableHand(){return HandGame;}
static uint64_t Rng=0xC0FFEEULL;
static TWeakObjectPtr<UTextRenderComponent> WheelRead[16], CrapsRead[12];
static TWeakObjectPtr<UStaticMeshComponent> BallMesh, SpinCell[8];
static TWeakObjectPtr<UTextRenderComponent> SpinRead[8];
static float RoomLife=0;
static People::Seated WheelCast[3];
static constexpr float EntryHold=.85f, EntryMove=1.35f;
static float EntryTime=EntryHold+EntryMove;
static TWeakObjectPtr<USceneComponent> WheelHead;
static FVector WheelCenter;
static constexpr float Duration=4.8f, PrintZ=64.2f;
static float StartYaw=0, Travel=0;
struct BetSpot { FVector Center; float W,H; int Type,Index; };
static TArray<BetSpot> Spots;
static Wheel::Ticket Slip;
static TWeakObjectPtr<USceneComponent> TableRoot;
struct TokenView {
    TWeakObjectPtr<USceneComponent> Base;
    TWeakObjectPtr<UStaticMeshComponent> Body;
    TWeakObjectPtr<UTextRenderComponent> Label;
};
static TArray<TokenView> Tokens;
static int Group=0;
static int Choice(){ return BetKind==Wheel::Straight?Straight:BetKind>=Wheel::Dozen?Group:0; }
static void Mark(){
    for(int i=0;i<Tokens.Num();++i){
        auto& V=Tokens[i];const auto& B=Spots[i];if(!V.Base.IsValid())continue;
        int Sum=0,Count=0,Top=0;
        for(const auto& C:Slip.Chips)if(C.Type==B.Type&&C.Pick==B.Index){Sum+=C.Value;Top=C.Value;++Count;}
        V.Base->SetVisibility(Sum>0,true);if(!Sum)continue;
        V.Base->SetRelativeScale3D(FVector(1,1,1+.32*FMath::Min(Count-1,4)));
        if(V.Body.IsValid())if(auto* Mat=Cast<UMaterialInstanceDynamic>(V.Body->GetMaterial(0)))
            Mat->SetVectorParameterValue(TEXT("Color"),Top>=500?FLinearColor(.33,.025,.68):Top>=100?FLinearColor(.019,.009,.035):Top>=25?FLinearColor(.012,.34,.114):Top>=10?FLinearColor(.015,.143,.63):Top>=5?FLinearColor(.76,.013,.027):FLinearColor(.86,.85,.80));
        if(V.Label.IsValid()){
            V.Label->SetWorldSize(Sum>=1000?1.35:Sum>=100?1.8:2.1);
            V.Label->SetText(FText::AsNumber(Sum));
        }
    }
}
void ClearPick(float& Rack){Slip.Clear(Rack);Mark();}
float SpinLeft(){ return Spin; }
bool Pick(FVector Origin,FVector Direction,float Chip,float& Rack,bool Take){
    if(Where!=1 || Spin>0 || !TableRoot.IsValid()) return false;
    const auto& World=TableRoot->GetComponentTransform();
    Origin=World.InverseTransformPosition(Origin);
    Direction=World.InverseTransformVector(Direction);
    if(Direction.Z>=-1.e-6) return false;
    const double T=(PrintZ-Origin.Z)/Direction.Z;
    if(T<0) return false;
    const FVector P=Origin+Direction*T;
    for(const auto& B:Spots){
        if(FMath::Abs(P.X-B.Center.X)>B.W*.5 || FMath::Abs(P.Y-B.Center.Y)>B.H*.5) continue;
        BetKind=B.Type;
        if(B.Type==Wheel::Straight) Straight=B.Index;
        if(B.Type>=Wheel::Dozen) Group=B.Index;
        Stake=FMath::Clamp(Chip,1.f,500.f);
        const bool Changed=Take?Slip.Take(Wheel::Kind(B.Type),B.Index,Rack):Slip.Add(Wheel::Kind(B.Type),B.Index,int(Stake),Rack);
        if(Changed)Mark();
        return Changed;
    }
    return false;
}
static constexpr float PocketRadius=36.f, TrackRadius=48.5f, WheelRest=-PI/2.f;
static int CrapsHist[12]={}, WheelHist[16]={}, CrapsN=0, WheelN=0;
static FVector PokerAt(-560,-10,0), WheelAt(560,-10,0);
static uint64_t Next(){ return Wheel::Mix(Rng); }
static const TCHAR* Rank[]={TEXT(""),TEXT(""),TEXT("2"),TEXT("3"),TEXT("4"),TEXT("5"),TEXT("6"),TEXT("7"),TEXT("8"),TEXT("9"),TEXT("T"),TEXT("J"),TEXT("Q"),TEXT("K"),TEXT("A")};
static const TCHAR* Suit[]={TEXT("s"),TEXT("h"),TEXT("d"),TEXT("c")};
static FString Face(Cards::Card C){ return FString(Rank[C.Rank])+Suit[C.Suit]; }
static UStaticMeshComponent* Box(AActor* Owner,FVector P,FVector Size,FLinearColor Color,bool Round=false){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(P);
    M->SetRelativeScale3D(Size/100.0);
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* Mat=M->CreateDynamicMaterialInstance(0,Base)) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    M->RegisterComponent();
    return M;
}
static UTextRenderComponent* Ink(AActor* Owner,FVector P,FRotator R,const FString& Text,float Size,FColor Color){
    auto* L=NewObject<UTextRenderComponent>(Owner);
    L->SetupAttachment(Owner->GetRootComponent());
    L->SetRelativeLocation(P); L->SetRelativeRotation(R);
    L->SetHorizontalAlignment(EHTA_Center); L->SetVerticalAlignment(EVRTA_TextCenter);
    L->SetTextRenderColor(Color); L->SetWorldSize(Size); L->SetText(FText::FromString(Text));
    L->SetCollisionEnabled(ECollisionEnabled::NoCollision); L->SetCastShadow(false);
    L->RegisterComponent();
    return L;
}
static UTextRenderComponent* InkOn(AActor* Owner,USceneComponent* Parent,FVector P,FRotator R,const FString& Text,float Size,FColor Color){
    auto* L=NewObject<UTextRenderComponent>(Owner);
    L->SetupAttachment(Parent?Parent:Owner->GetRootComponent());
    L->SetRelativeLocation(P); L->SetRelativeRotation(R);
    L->SetHorizontalAlignment(EHTA_Center); L->SetVerticalAlignment(EVRTA_TextCenter);
    L->SetTextRenderColor(Color); L->SetWorldSize(Size); L->SetText(FText::FromString(Text));
    L->SetCollisionEnabled(ECollisionEnabled::NoCollision); L->SetCastShadow(false);
    L->RegisterComponent();
    return L;
}
static void RefreshSpins(){
    for(int i=0;i<8;i++){
        if(!SpinRead[i].IsValid()) continue;
        if(i>=WheelN){ SpinRead[i]->SetText(FText::GetEmpty()); continue; }
        const int V=WheelHist[i];
        SpinRead[i]->SetText(FText::FromString(V==37?TEXT("00"):FString::FromInt(V)));
        if(SpinCell[i].IsValid()) if(auto* Mat=Cast<UMaterialInstanceDynamic>(SpinCell[i]->GetMaterial(0)))
            Mat->SetVectorParameterValue(TEXT("Color"), Wheel::Green(V)?FLinearColor(.05,.46,.16):Wheel::IsRed(V)?FLinearColor(.62,.04,.05):FLinearColor(.02,.015,.018));
    }
}
static void PaintHistory(TWeakObjectPtr<UTextRenderComponent> Slots[], const int* Hist, int N, int Cap){
    FString Line;
    for(int i=0;i<Cap;i++){
        if(i>=N) break;
        const int V=Hist[i];
        Line+=V==37?TEXT("00"):FString::FromInt(V);
        if(i+1<N && i+1<Cap) Line+=TEXT("  ");
    }
    if(Slots[0].IsValid()) Slots[0]->SetText(FText::FromString(Line.IsEmpty()?FString(TEXT("—")):Line));
}
#include "PokerTalk.inl"
struct Sitter {
    People::Seated R; float Gesture=-1,T=0; int Kind=0; float Seed=0; FVector Home;
};
static Sitter Sit[3];
struct TalkEvent { int Seat,Type; float Delay; bool Speak; };
static TArray<TalkEvent> TalkQueue;
static float TalkGap=0, SayLeft=0, WaitIdle=0;
static FString PendingClip, SayText, SayWho;
static bool WasHandOver=true;
#include "PokerArt.inl"
void Build(AActor* Root){
    if(!Root) return;
    const FLinearColor Wood(.16,.05,.02), Felt(.012,.11,.07), Brass(.78,.58,.24), Cloth(.09,.02,.03);
    auto Lamp=[&](FVector P,FLinearColor C){
        auto* L=NewObject<UPointLightComponent>(Root); L->SetupAttachment(Root->GetRootComponent());
        L->SetRelativeLocation(P); L->SetLightColor(C); L->SetIntensity(1400); L->SetAttenuationRadius(420);
        L->SetCastShadows(false); L->RegisterComponent();
    };
    const auto Up=FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator();
    BuildPoker(Root);PaintPoker(HandGame);
    CrapsRead[0]=Ink(Root,FVector(0,132,78),FRotator(0,-90,0),TEXT("LAST ROLLS"),3.6f,FColor(255,214,120));
    Box(Root,FVector(0,138,70),{220,6,22},{.015,.012,.02});
    Lamp(PokerAt+FVector(0,0,150),FLinearColor(1,.82,.55));

    const FLinearColor Rim(.46,.18,.06), Track(.62,.36,.16), Baize(.025,.42,.135), Pad(.015,.22,.09);
    const FLinearColor RedFelt(.72,.045,.04), BlackFelt(.015,.012,.014), ZeroGreen(.04,.46,.16);
    const FVector Table=WheelAt+FVector(0,-24,58);
    auto* TableWood=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    Box(Root,Table,{186,300,9},FLinearColor(.32,.11,.04))->SetMaterial(0,TableWood);
    Box(Root,Table+FVector(0,0,-12),{174,288,14},FLinearColor(.14,.04,.02))->SetMaterial(0,TableWood);
    auto* FeltBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_RouletteBaize.M_RouletteBaize"));
    auto* Cushion=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    TMap<FColor,UMaterialInstanceDynamic*> Inks;
    auto Fabric=[&](UStaticMeshComponent* M,FLinearColor InkColour){
        auto& Mat=Inks.FindOrAdd(InkColour.ToFColor(false));
        if(!Mat){Mat=UMaterialInstanceDynamic::Create(FeltBase,Root);Mat->SetVectorParameterValue(TEXT("Ink"),InkColour);}
        M->SetMaterial(0,Mat);M->SetCastShadow(false);
    };
    Fabric(Box(Root,Table+FVector(0,4,5.3),{166,276,1.2},Baize),FLinearColor(.012,.265,.133));
    Box(Root,Table+FVector(0,146,8),{186,7,5},Brass);
    Box(Root,Table+FVector(0,-146,8),{186,7,5},Brass);
    Box(Root,Table+FVector(90,0,8),{7,288,5},Brass);
    Box(Root,Table+FVector(-90,0,8),{7,288,5},Brass);
    Box(Root,Table+FVector(0,-142,11),{170,10,3},FLinearColor(.08,.025,.02))->SetMaterial(0,Cushion);
    for(const FVector Corner: {FVector(78,128,-30),FVector(-78,128,-30),FVector(78,-128,-30),FVector(-78,-128,-30)})
        Box(Root,Table+Corner,{7,7,46},FLinearColor(.18,.05,.02),true)->SetMaterial(0,TableWood);
    // Continuous gold keyline beneath the printed enamel fields.
    Spots.Reset();
    const FColor Cream(255,246,214), Gold(255,212,124);
    auto Print=[&](double X,double Y,const FString& Text,float Size,FColor Color){
        return Ink(Root,{X,Y,PrintZ+.13},Up,Text,Size,Color);
    };
    auto Field=[&](float X,float Y,float W,float H,int Type,int Index,const FString& Text,float Size,FLinearColor Tint){
        Spots.Add(BetSpot{FVector(X,Y,PrintZ),W,H,Type,Index});
        Fabric(Box(Root,{X,Y,64.12},{W-.45,H-.45,.16},Tint),Tint);
        Print(X,Y+H*.095,Text,Size,Cream);
    };
    Box(Root,{560,-77,63.98},{155,101,.12},Brass);
    Box(Root,{560,-77,63.92},{157,103,.04},Felt);
    for(int c=0;c<3;c++){
        const float Y=-82+22*c;
        for(int i=0;i<12;i++){
            const int N=3*i+c+1;
            Field(499.5f+i*11,Y,11,22,Wheel::Straight,N,FString::FromInt(N),7.6f,Wheel::IsRed(N)?RedFelt:BlackFelt);
        }
        Field(631.5f,Y,11,22,Wheel::Column,c,TEXT("2:1"),5.6f,Felt);
        Field(516+44*c,-101,44,16,Wheel::Dozen,c,FString::Printf(TEXT("%d - %d"),1+12*c,12+12*c),6.5f,Pad);
    }
    Field(488.5,-43.5,11,33,Wheel::Straight,37,TEXT("00"),7.5f,ZeroGreen);
    Field(488.5,-76.5,11,33,Wheel::Straight,0,TEXT("0"),8,ZeroGreen);
    const int Types[]={Wheel::Low,Wheel::Even,Wheel::Red,Wheel::Black,Wheel::Odd,Wheel::High};
    const TCHAR* Words[]={TEXT("1-18"),TEXT("EVEN"),TEXT("RED"),TEXT("BLACK"),TEXT("ODD"),TEXT("19-36")};
    for(int i=0;i<6;i++) Field(505+i*22,-118,22,18,Types[i],0,Words[i],i==3?5.1f:5.8f,i==2?RedFelt:i==3?BlackFelt:Felt);
    for(int X:{488,632}){
        Fabric(Box(Root,{double(X),-110,64.11},{10.55,33.55,.14},Felt),Felt);
        for(int Y:{-118,-102}) Box(Root,{double(X),double(Y),64.22},{4,4,.1},Brass)->SetRelativeRotation(FRotator(0,45,0));
    }
    Print(560,-17,TEXT("A M E R I C A N    R O U L E T T E"),5.4f,Gold);
    for(int Side:{-1,1}){
        const double X=560+Side*81;
        Box(Root,{X,-31,64.05},{.65,264,.24},Brass);
        Box(Root,{560+Side*89.,-34,68.7},{10,286,4},Cloth)->SetMaterial(0,Cushion);
        Box(Root,{560+Side*89.,-34,70.78},{.5,280,.18},Brass);
        for(int j=-5;j<=5;j++) Box(Root,{X,-34.+j*24,64.3},{2,2,.22},Brass)->SetRelativeRotation(FRotator(0,45,0));
    }
    TableRoot=Root->GetRootComponent();Tokens.Reset();Slip=Wheel::Ticket{};
    const FLinearColor Ivory(.98,.9,.67), Blue(.025,.14,.75);
    auto Check=[&](USceneComponent* Parent,FVector P,FLinearColor Tint){
        auto Part=[&](FVector Offset,FVector Size,FLinearColor Color,bool Round=true){
            auto* M=Box(Root,P+Offset,Size,Color,Round);
            if(Parent) M->AttachToComponent(Parent,FAttachmentTransformRules::KeepRelativeTransform);
            return M;
        };
        auto* Body=Part({0,0,.46},{6.4,6.4,.92},Tint);if(Parent)Tokens.Last().Body=Body;
        for(int i=0;i<8;i++){
            const double A=i*PI/4;
            Part({2.79*FMath::Cos(A),2.79*FMath::Sin(A),.49},{.82,1.02,.94},Ivory,false)->SetRelativeRotation(FRotator(0,i*45,0));
        }
        Part({0,0,.97},{4.55,4.55,.11},Brass);
        Part({0,0,1.08},{4,4,.12},Parent?BlackFelt:Ivory);
    };
    for(const auto& B:Spots){
        auto* Token=NewObject<USceneComponent>(Root);
        Token->SetupAttachment(Root->GetRootComponent());Token->SetRelativeLocation(B.Center+FVector(0,-B.H*.27,.16));Token->RegisterComponent();
        auto& V=Tokens.AddDefaulted_GetRef();V.Base=Token;
        Check(Token,FVector::ZeroVector,Blue);
        V.Label=InkOn(Root,Token,{0,0,1.21},Up,TEXT(""),2.1f,Cream);
    }
    Mark();
    for(int Side:{-1,1}){
        const double X=560+Side*69.;
        Box(Root,{X,52,64.4},{17,62,1},Wood);
        Box(Root,{X,52,65},{15,60,.3},BlackFelt);
        const FLinearColor Denom[]={{.72,.04,.04},{.04,.16,.55},{.04,.42,.16},{.08,.06,.1},{.9,.86,.74}};
        for(int i=0;i<6;i++){
            const FVector P(X,29.5+9*i,65.15);
            const int Count=3+(i*5+Side)%7;
            for(int j=0;j<Count;j++) Box(Root,P+FVector(0,0,.42+j*.88),{6.35,6.35,.84},Denom[i%5],true);
            Check(nullptr,P+FVector(0,0,Count*.88),Denom[i%5]);
        }
    }
    WheelCast[0]=People::WheelGuest(Root,{678,57,4},-90,0,false);
    WheelCast[1]=People::WheelGuest(Root,{439,-78,4},90,1,true);
    WheelCast[2]=People::WheelGuest(Root,{681,-145,4},-90,2,true);
    Lamp({565,-40,218},FLinearColor(.85,.89,1));
    WheelCenter=WheelAt+FVector(0,62,67);
    auto* Head=NewObject<USceneComponent>(Root);
    Head->SetupAttachment(Root->GetRootComponent());
    Head->SetRelativeLocation(WheelCenter);
    Head->RegisterComponent();
    WheelHead=Head;
    auto* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    auto Varnish=[&](UStaticMeshComponent* M){ if(Walnut&&M) M->SetMaterial(0,Walnut); return M; };
    auto Piece=[&](USceneComponent* Parent,const TCHAR* Mesh,FVector P,FRotator R,FVector Size,FLinearColor Color){
        auto* M=NewObject<UStaticMeshComponent>(Root);
        M->SetupAttachment(Parent);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCastShadow(false);
        M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Mesh));
        M->SetRelativeLocation(P); M->SetRelativeRotation(R); M->SetRelativeScale3D(Size/100.f);
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
            if(auto* Mat=M->CreateDynamicMaterialInstance(0,Base)) Mat->SetVectorParameterValue(TEXT("Color"),Color);
        M->RegisterComponent();
        return M;
    };
    const TCHAR* Cube=TEXT("/Engine/BasicShapes/Cube.Cube");
    const TCHAR* Cyl=TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
    const TCHAR* Sphere=TEXT("/Engine/BasicShapes/Sphere.Sphere");
    const TCHAR* Cone=TEXT("/Engine/BasicShapes/Cone.Cone");
    auto* RootComp=Root->GetRootComponent();
    Varnish(Piece(RootComp,Cyl,WheelCenter+FVector(0,0,-1.4),FRotator::ZeroRotator,{104,104,3.4},FLinearColor(.18,.06,.025)));
    Varnish(Piece(RootComp,Cyl,WheelCenter+FVector(0,0,.4),FRotator::ZeroRotator,{94,94,.55},FLinearColor(.10,.035,.02)));
    for(int i=0;i<64;i++){
        const float A=i/64.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*54.f,FMath::Sin(A)*54.f,2.5f);
        Varnish(Piece(RootComp,Cube,P,FRotator(0,FMath::RadiansToDegrees(A),0),{7.2,5.65,10},Rim));
        Piece(RootComp,Cube,P+FVector(0,0,5.1),FRotator(0,FMath::RadiansToDegrees(A),0),{1.15,5.35,.25},Brass);
    }
    for(int i=0;i<48;i++){
        const float A=i/48.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*48.5f,FMath::Sin(A)*48.5f,3.2f);
        Varnish(Piece(RootComp,Cube,P,FRotator(0,FMath::RadiansToDegrees(A),0),{5.4,6.6,1.5},Track));
    }
    for(int i=0;i<8;i++){
        const float A=(i+.5f)/8.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*48.2f,FMath::Sin(A)*48.2f,4.3f);
        Piece(RootComp,Cube,P,FRotator(18,FMath::RadiansToDegrees(A)+45.f,0),{3.4,1.5,1.2},Brass);
    }
    Piece(Head,Cyl,{0,0,1},FRotator::ZeroRotator,{66,66,.75},Brass);
    Varnish(Piece(Head,Cyl,{0,0,1.5},FRotator::ZeroRotator,{64,64,.55},Wood));
    Piece(Head,Cyl,{0,0,1.9},FRotator::ZeroRotator,{55,55,.4},Brass);
    Piece(Head,Cyl,{0,0,2.2},FRotator::ZeroRotator,{53.5,53.5,.4},Rim);
    Varnish(Piece(Head,Cyl,{0,0,2.5},FRotator::ZeroRotator,{31,31,.4},Wood));
    for(int i=0;i<4;i++){
        const double A=PI*i*.5;
        Piece(Head,Cube,{8*FMath::Cos(A),8*FMath::Sin(A),9},FRotator(0,90*i,0),{16,1.1,1.1},Brass);
        Piece(Head,Sphere,{16*FMath::Cos(A),16*FMath::Sin(A),9},FRotator::ZeroRotator,{3,3,3},Brass);
    }
    Piece(Head,Cyl,FVector(0,0,2.9f),FRotator::ZeroRotator,{22,22,1.1},Brass);
    Piece(Head,Cone,FVector(0,0,6.4f),FRotator::ZeroRotator,{16,16,6.5},FLinearColor(.72,.5,.16));
    Piece(Head,Cyl,FVector(0,0,9.6f),FRotator::ZeroRotator,{2.6,2.6,1.6},FLinearColor(.93,.78,.42));
    Piece(Head,Sphere,FVector(0,0,11.f),FRotator::ZeroRotator,{3.6,3.6,3.6},FLinearColor(.95,.82,.46));
    for(int i=0;i<Wheel::Pockets;i++){
        const float A=i/float(Wheel::Pockets)*2.f*PI;
        const int N=Wheel::Order[i];
        const FLinearColor Tint=Wheel::Green(N)?ZeroGreen:Wheel::IsRed(N)?RedFelt:BlackFelt;
        const FVector Out(FMath::Cos(A),FMath::Sin(A),0);
        const FRotator Yaw(0,FMath::RadiansToDegrees(A),0);
        Piece(Head,Cube,Out*36.f+FVector(0,0,.96),Yaw,{6.2,5.55,.62},Tint);
        Piece(Head,Cube,Out*42.f+FVector(0,0,1.48),Yaw,{6,6.59,1.6},Tint);
        const float Edge=A+PI/Wheel::Pockets;
        Piece(Head,Cube,FVector(FMath::Cos(Edge),FMath::Sin(Edge),0)*39.f+FVector(0,0,1.76),FRotator(0,FMath::RadiansToDegrees(Edge),0),{12,.42,2.1},Brass);
        InkOn(Root,Head,Out*42.f+FVector(0,0,2.42),FRotationMatrix::MakeFromXZ(FVector::UpVector,-Out).Rotator(),N==37?TEXT("00"):FString::FromInt(N),4.5f,FColor::White);
    }
    StartYaw=WheelRest-Pocket*2.f*PI/Wheel::Pockets;
    Head->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(StartYaw),0));
    BallMesh=Piece(RootComp,Sphere,WheelCenter+FVector(0,-PocketRadius,3.27),FRotator::ZeroRotator,{4,4,4},FLinearColor(1,.99,.91));
    Box(Root,{560,-145,64.05},{150,17,.25},Brass);
    Box(Root,{560,-145,64.23},{149,16,.15},BlackFelt);
    Ink(Root,{509,-145,64.45},Up,TEXT("LAST SPINS"),5.4f,Gold);
    for(int i=0;i<8;i++){
        const FVector Cell(541+i*12,-145,64.4);
        SpinCell[i]=Box(Root,Cell,{11,12,.16},FLinearColor(.02,.015,.018));
        SpinRead[i]=Ink(Root,Cell+FVector(0,0,.21),Up,TEXT(""),6.6f,Cream);
    }
    RefreshSpins();
    Lamp({560,-95,180},FLinearColor(1,.96,.86));
    auto* Glow=NewObject<UPointLightComponent>(Root);
    Glow->SetupAttachment(Root->GetRootComponent());
    Glow->SetRelativeLocation(WheelCenter+FVector(0,-30,55));
    Glow->SetLightColor(FLinearColor(1,.94,.84)); Glow->SetIntensity(3600); Glow->SetAttenuationRadius(320);
    Glow->SetCastShadows(false); Glow->RegisterComponent();
    Lamp(WheelCenter+FVector(0,0,110),FLinearColor(1,.84,.58));
}
void NoteRoll(int A, int B){
    for(int i=11;i>0;i--) CrapsHist[i]=CrapsHist[i-1];
    CrapsHist[0]=A+B; CrapsN=FMath::Min(12,CrapsN+1);
    PaintHistory(CrapsRead,CrapsHist,CrapsN,12);
}
bool Seated(){ return Where>=0; }
int Seat(){ return Where; }
void Toggle(int Which){
    Where=Where==Which?-1:Which;
    EntryTime=0.f;
}
bool TakeLine(FString& Clip,FString& Text){
    if(PendingClip.IsEmpty()) return false;
    Clip=PendingClip; Text=SayText; PendingClip.Empty(); return true;
}
int LastSpin(){return WheelN?WheelHist[0]:-1;}
FString Subtitle(){ return SayLeft>0?SayText:FString(); }
FVector Lens(){
    // Mode adds a fixed eye offset and smooths the actual camera. Move the
    // target back along each viewing axis, lifting slightly to show the room.
    const bool WheelView=Where==1;
    const FVector Seat=WheelView?FVector(560,-77,64.2):PokerAt+FVector(0,-10,68);
    const FVector Pull=WheelView?FVector(0,-234,104):FVector(0,-235,150);
    const double U=FMath::Clamp(double(EntryTime-EntryHold)/EntryMove,0.,1.);
    return Seat+Pull*(1.-U*U*(3.-2.*U));
}
FString Glass(){
    if(Where==1){
        const TCHAR* Names[]={TEXT("straight"),TEXT("red"),TEXT("black"),TEXT("odd"),TEXT("even"),TEXT("low"),TEXT("high"),TEXT("dozen"),TEXT("column")};

        FString Wager=BetKind==Wheel::Straight?(Straight==37?TEXT("00"):FString::FromInt(Straight)):FString(Names[BetKind]);
        if(BetKind>=Wheel::Dozen) Wager+=FString::Printf(TEXT(" %d"),Group+1);
        return FString::Printf(TEXT("$%d up   /   %d chips   /   %s"),Slip.Total,int(Slip.Chips.size()),*Wager);
    }
    return FString(UTF8_TO_TCHAR(HandGame.Message.c_str()));
}

static void Dispatch(int Seat,int Kind,bool Speak){
    auto& P=Sit[Seat-1];
    P.Gesture=0; P.Kind=Kind>=1&&Kind<=7?Kind:Kind==9?9:0;
    if(!Speak||SayLeft>0||!PendingClip.IsEmpty()) return;
    const int V=int(Next()%3), C=Kind==9?9:Kind==0?0:Kind;
    const int Cat=C==9?9:C;
    PendingClip=FString::Printf(TEXT("guestpk%d_%s%d"),Seat,UTF8_TO_TCHAR(TalkCat[Cat]),V);
    SayText=FString::Printf(TEXT("%s:  \"%s\""),UTF8_TO_TCHAR(TalkName[Seat-1]),UTF8_TO_TCHAR(Talk[Seat-1][Cat][V]));
    SayWho=FString::FromInt(Seat-1); SayLeft=2.6f;
}
static void TickSitters(float Dt){
    SayLeft=FMath::Max(0.f,SayLeft-Dt);
    for(int q=TalkQueue.Num()-1;q>=0;--q){
        TalkQueue[q].Delay-=Dt;
        if(TalkQueue[q].Delay<=0){ const auto E=TalkQueue[q]; TalkQueue.RemoveAt(q); Dispatch(E.Seat,E.Type,E.Speak); }
    }
    // Needle the human when they sit on a decision.
    const bool OnMe=Where==0&&HandGame.Stage>=1&&HandGame.Stage<=6&&HandGame.Stage!=5&&HandGame.Due>=0&&!HandGame.Folded[0]&&TalkQueue.Num()==0;
    WaitIdle=OnMe?WaitIdle+Dt:0.f;
    if(WaitIdle>9.f){ WaitIdle=0; Dispatch(1+int(Next()%3),8,true); }
    if(Where!=0) TalkQueue.Reset();
    for(int i=0;i<3;++i){
        auto& P=Sit[i]; if(!P.R.Head) continue;
        P.T+=Dt;
        const float Side=i==0?1.f:i==1?0.f:-1.f;
        // Idle: breathing, looking about, weight shifts.
        const float Look=Where==0?1.f:.35f;
        float Yaw=Side*-9.f+9.f*FMath::Sin(P.T*.37f+P.Seed)+4.f*FMath::Sin(P.T*1.3f+P.Seed*2);
        float Pitch=10.f+4.f*FMath::Sin(P.T*.51f+P.Seed*3);
        float Roll=3.f*FMath::Sin(P.T*.43f+P.Seed);
        float Lean=2.f*FMath::Sin(P.T*.8f+P.Seed);
        float Arm=0.f,Wave=0.f;
        if(P.Gesture>=0){
            P.Gesture+=Dt;
            const float G=P.Gesture,Env=FMath::Sin(FMath::Clamp(G/1.6f,0.f,1.f)*PI);
            switch(P.Kind){
            case 1: Pitch+=18*Env; Roll+=5*Env; break;                        // fold: slump, shake
            case 2: Arm=Env*.5f; break;                                       // check: tap
            case 3: Arm=Env*.8f; Pitch-=4*Env; break;                          // call: slide chips
            case 4: case 5: Arm=Env; Pitch-=7*Env; Lean+=5*Env; break;        // bet / raise: push forward
            case 6: Pitch-=14*Env; Lean+=4*Env; Wave=Env; Roll+=6*FMath::Sin(G*9)*Env; break; // win: celebrate
            case 7: Pitch+=14*Env; Roll-=7*Env; break;                          // lose: slump
            case 9: Yaw+=Side*-14*Env; break;
            default: Pitch-=5*Env; break;
            }
            if(P.Gesture>1.7f) P.Gesture=-1;
        }
        if(SayLeft>0 && SayWho==FString::FromInt(i)){
            Pitch+=3*FMath::Sin(P.T*14.f); Yaw+=5*FMath::Sin(P.T*3.1f); Wave=FMath::Max(Wave,.35f);
        }
        P.R.Head->SetRelativeRotation(FRotator(Pitch*.3f-3,Yaw,Roll));
        if(P.R.Body) P.R.Body->SetRelativeRotation(FRotator(Lean*.5f,Yaw*.15f,0));
        // Hands: rest low, reach out across the felt to bet, lift to gesture when talking.
        const float W=P.R.W;
        for(int k=0;k<2;++k){
            if(!P.R.U[k]) continue;
            const double d=k?1.:-1.;
            const FVector Shoulder(d*W,-2,47),Elbow(d*(W+4)+d*Wave*4,-5-6*Arm,18+Wave*14),
                Palm(d*(15-4*Arm*(k?1:-1)*.3)+d*Wave*6,-29-18*Arm+Wave*2,17+Wave*18+2*FMath::Sin(P.T*.9f+k));
            People::Bend(P.R.U[k],Shoulder,Elbow); People::Bend(P.R.L[k],Elbow,Palm);
            if(P.R.H[k]) P.R.H[k]->SetRelativeLocation(Palm);
        }
    }
}
void Tick(float Dt, float& Rack, FString& Note){
    RoomLife+=Dt;
    TickSitters(Dt);
    if(Where==1||FParse::Param(FCommandLine::Get(),TEXT("HouseReview"))){
        for(int i=0;i<3;i++){
            auto& R=WheelCast[i];if(!R.Head)continue;
            const double t=RoomLife+i*2.3,reach=FMath::Max(0.,sin(t*1.17))*(Spin>0?.22:1.);
            R.Head->SetRelativeRotation(FRotator(2*sin(t*.9),(i==1?14.:-12.)+sin(t*.75)*9,6.+3.*sin(t*1.2)));
            for(int j=0;j<2;j++){
                const double s=j?1.:-1.,f=j==i%2?reach:0.;
                FVector Shoulder(s*R.W,-2,47),Elbow(s*(R.W+3),-10-8*f,19+3*f),Palm(s*14,-31-14*f,i?12.+5*f:-12.+9*f);
                if(!i)Elbow.Z=16;
                People::Bend(R.U[j],Shoulder,Elbow);People::Bend(R.L[j],Elbow,Palm);R.H[j]->SetRelativeLocation(Palm);
            }
        }
    }
    if(Seated()) EntryTime=FMath::Min(EntryTime+Dt,EntryHold+EntryMove);
    if(Spin<=0) return;
    Spin=FMath::Max(0.f,Spin-Dt);
    // Analytic motion: no frame-dependent integration or wrap near the drop.
    const float U=1.f-Spin/Duration;
    const float Yaw=StartYaw+Travel*U*(2.f-U);
    if(WheelHead.IsValid()) WheelHead->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(Yaw),0));
    const float Lift=FMath::SmoothStep(0.f,.32f,Duration-Spin);
    const float Drop=1.f-FMath::SmoothStep(.55f,DropAt,Spin);
    const float Run=Lift*(1.f-Drop);
    const float A=Yaw+Pocket*2.f*PI/Wheel::Pockets+(8.f*PI+Travel)*FMath::Square(FMath::Max(0.f,(Spin-.55f)/(Duration-.55f)));
    const float R=FMath::Lerp(PocketRadius,TrackRadius,Run);
    const float Height=3.27f+3.6f*Run+7.f*Drop*(1.f-Drop)*FMath::Abs(FMath::Sin(Spin*15.f))+2.f*FMath::Sin(Lift*PI);
    if(BallMesh.IsValid()) BallMesh->SetRelativeLocation(WheelCenter+FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,Height));
    if(Spin<=0){
        StartYaw=WheelRest-Pocket*2.f*PI/Wheel::Pockets;
        const int Result=Wheel::Order[Pocket];
        const float Risk=Slip.Total;
        const float Back=Slip.Settle(Result,Rack);Mark();
        UE_LOG(LogTemp,Display,TEXT("Wheel result=%d risk=%.0f paid=%.0f rack=%.2f"),Result,Risk,Back,Rack);
        for(int i=15;i>0;i--) WheelHist[i]=WheelHist[i-1];
        WheelHist[0]=Result; WheelN=FMath::Min(16,WheelN+1);
        RefreshSpins();
        Note=FString::Printf(TEXT("%s   /   %+.0f"), Result==37?TEXT("00"):*FString::FromInt(Result), Back-Risk);
    }
}
bool Act(int Action, float Chip, float& Rack, FString& Note){
    if(Where<0) return false;
    if(Action==Leave){ Where=-1; return true; }
    if(Where==1){
        if(Spin>0) return true;

        if(Action==Left||Action==Right) BetKind=(BetKind+(Action==Right?1:8))%9;
        if(Action==Up||Action==Down){
            if(BetKind>=Wheel::Dozen) Group=(Group+(Action==Up?1:2))%3;
            else Straight=(Straight+(Action==Up?1:37))%38;
        }
        Stake=FMath::Clamp(Chip,1.f,500.f);
        if(Action==Raise){
            if(Slip.Add(Wheel::Kind(BetKind),Choice(),int(Stake),Rack))Mark();
            else Note=TEXT("Not enough on rack");
        }
        if(Action==Deal){
            if(!Slip.Start()){Note=TEXT("Place a chip first");return true;}
            Pocket=int(Next()%38ull);
            Travel=4.f*PI+FMath::FindDeltaAngleRadians(StartYaw,WheelRest-Pocket*2.f*PI/Wheel::Pockets);
            Spin=Duration;
            Note=TEXT("No more bets");
        }
        return true;
    }
    const int Input=Action==Deal?0:Action==Fold?1:Action==Call?2:Action==Raise?3:
        Action>=T0&&Action<=T4?4+Action-T0:Action==Left?9:Action==Right?10:-1;
    if(Input<0)return true;
    const int PriorStage=HandGame.Stage;
    HandGame.Log.clear();
    HandGame.Act(Input,Rack,int(Chip));PaintPoker(HandGame);Note=Glass();
    {
        // Talk kinds follow the cats in PokerTalk.inl: 0 deal,1 fold,2 check,3 call,4 bet,5 raise,6 win,7 lose,9 foldwin.
        float D=.2f;
        auto Say=[&](int Seat,int Kind,float Chance){ TalkQueue.Add({Seat,Kind,D,FMath::FRand()<Chance}); D+=1.15f; };
        if(Input==0 && (PriorStage==0||PriorStage==7)) Say(1+int(Next()%3),0,.8f);
        static const int Map[]={1,2,3,4,5};
        static const float Chance[]={.45f,.3f,.5f,.7f,.9f};
        for(auto& E:HandGame.Log){
            if(E.first==0){ if(E.second==0) Say(1+int(Next()%3),9,.8f); continue; }
            Say(E.first,Map[E.second],Chance[E.second]);
        }
        if(HandGame.Stage==7 && PriorStage!=7){
            D+=.5f;
            for(int P=1;P<4;++P){
                if(HandGame.Action[P].rfind("Won",0)==0) Say(P,6,1.f);
                else if(!HandGame.Folded[P] && HandGame.Reveal) Say(P,7,.9f);
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Poker kind=%d stage=%d board=%d pot=%d rack=%.2f %s"),HandGame.Kind,HandGame.Stage,HandGame.Visible,HandGame.Pot,Rack,*Note);
    return true;
}
}
