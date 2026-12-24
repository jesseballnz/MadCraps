#include "People.h"
#include "House.h"
#include "Cards.h"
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
static int Where=-1, Kind=0, Phase=0, Pocket=0, Straight=17, BetKind=Wheel::Red;
static float Stake=10, Pot=0, Mine=0, Spin=0, OppStack[3]={820,640,910};
static bool Live[3]={true,true,true}, Hold[5]={};
static Cards::Card Hole[4][4], Board[5], Draw[4][5];
static int Drawn[4]={}, Streets=0;
static uint64_t Rng=0xC0FFEEULL;
static TWeakObjectPtr<UTextRenderComponent> FeltCards[4][5], BoardText[5], Status, WheelRead[16], CrapsRead[12];
static TWeakObjectPtr<UStaticMeshComponent> BallMesh, SpinCell[8];
static TWeakObjectPtr<UTextRenderComponent> SpinRead[8];
static float RoomLife=0;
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
            Mat->SetVectorParameterValue(TEXT("Color"),Top>=500?FLinearColor(.33,.025,.68):Top>=100?FLinearColor(.019,.009,.035):Top>=25?FLinearColor(.012,.34,.114):Top>=10?FLinearColor(.015,.143,.63):FLinearColor(.76,.013,.027));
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
        Stake=FMath::Clamp(Chip,5.f,500.f);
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
static void ShowCards(){
    const int Count=Kind==2?5:Kind==1?4:2;
    for(int Seat=0;Seat<4;Seat++) for(int i=0;i<5;i++) if(FeltCards[Seat][i].IsValid()){
        const bool On=i<(Kind==2?Drawn[Seat]:(Seat==0||Kind!=2)?Count:Count);
        Cards::Card C=Kind==2?Draw[Seat][i]:Hole[Seat][i];
        const bool Hidden=Phase==1 && Seat>0 && i<Count;
        FeltCards[Seat][i]->SetText(FText::FromString(!On?TEXT(""):Hidden?TEXT("##"):Face(C)));
        FeltCards[Seat][i]->SetTextRenderColor(Hidden||C.Suit==0||C.Suit==3?FColor(244,236,214):FColor(176,18,24));
    }
    for(int i=0;i<5;i++) if(BoardText[i].IsValid()){
        const bool On=Kind<2 && i<Streets;
        BoardText[i]->SetText(FText::FromString(On?Face(Board[i]):TEXT("")));
        BoardText[i]->SetTextRenderColor(Board[i].Suit==1||Board[i].Suit==2?FColor(176,18,24):FColor(244,236,214));
    }
}
static void DealFresh(){
    Cards::Deck Deck; Deck.Reset();
    auto DrawOne=[&](){ return Deck.Draw(Next); };
    for(int s=0;s<4;s++) Drawn[s]=Kind==2?5:(Kind==1?4:2);
    for(int i=0;i<4;i++) for(int s=0;s<4;s++) Hole[s][i]=DrawOne();
    for(int i=0;i<5;i++){ Board[i]=DrawOne(); for(int s=0;s<4;s++) Draw[s][i]=DrawOne(); }
    for(int i=0;i<5;i++) Hold[i]=false;
    Streets=0;
}
static int ScoreOf(int Seat){
    if(Kind==2) return Cards::Score5(Draw[Seat]);
    if(Kind==1) return Cards::BestOmaha(Hole[Seat], Board);
    return Cards::BestHoldem(Hole[Seat], Board);
}
static void Pay(float& Rack, FString& Note){
    int Best=Live[0]||Live[1]||Live[2]?0:-1;
    int Player=Phase==0?0:ScoreOf(0);
    int Winners=1;
    for(int i=0;i<3;i++) if(Live[i]){
        const int S=ScoreOf(i+1);
        if(Best<0 || S>Best){ Best=S; Winners=1; }
        else if(S==Best) Winners++;
    }
    const bool PlayerBest=Player>=Best;
    const bool Tie=Player==Best;
    if(!PlayerBest){ Note=FString::Printf(TEXT("Lost   /   %s"), UTF8_TO_TCHAR(Cards::Category(Best))); }
    else if(Tie && Winners>1){ Rack+=Mine; Note=TEXT("Split   /   your money back"); }
    else { Rack+=Pot; Note=FString::Printf(TEXT("You win $%.0f   /   %s"), Pot, UTF8_TO_TCHAR(Cards::Category(Player))); }
    Phase=0;
}
void Build(AActor* Root){
    if(!Root) return;
    const FLinearColor Wood(.16,.05,.02), Felt(.012,.11,.07), Brass(.78,.58,.24), Cloth(.09,.02,.03);
    auto Lamp=[&](FVector P,FLinearColor C){
        auto* L=NewObject<UPointLightComponent>(Root); L->SetupAttachment(Root->GetRootComponent());
        L->SetRelativeLocation(P); L->SetLightColor(C); L->SetIntensity(1400); L->SetAttenuationRadius(420);
        L->SetCastShadows(false); L->RegisterComponent();
    };
    Box(Root,PokerAt+FVector(0,0,18),{280,200,2},FLinearColor(.22,.04,.05));
    for(int x=-3;x<=3;x++) for(int y=-2;y<=2;y++)
        Box(Root,PokerAt+FVector(x*36.f,y*32.f,19.2f),{14,14,.35},(x+y)%2?FLinearColor(.55,.1,.08):FLinearColor(.72,.52,.18));
    Box(Root,PokerAt+FVector(0,0,40),{210,128,8},Wood,true);
    Box(Root,PokerAt+FVector(0,0,53),{190,108,18},Wood,true);
    Box(Root,PokerAt+FVector(0,0,60),{201,119,5.8},Cloth,true);
    for(const FVector Leg: {FVector(70,40,28),FVector(-70,40,28),FVector(70,-40,28),FVector(-70,-40,28)})
        Box(Root,PokerAt+Leg,{8,8,36},FLinearColor(.1,.03,.02),true);
    Box(Root,PokerAt+FVector(0,0,63.6),{198,116,1.4},Brass,true);
    Box(Root,PokerAt+FVector(0,0,65.2),{176,98,1.5},Felt,true);
    Box(Root,PokerAt+FVector(0,0,65.7),{132,70,1.15},FLinearColor(.018,.15,.08),true);
    for(int i=0;i<40;i++){
        const float A=i/40.f*2.f*PI;
        Box(Root,PokerAt+FVector(FMath::Cos(A)*78,FMath::Sin(A)*44,64.6),{9,2.6,.55},Brass);
        Box(Root,PokerAt+FVector(FMath::Cos(A)*68,FMath::Sin(A)*37,66.5),{5.2,1.05,.28},FLinearColor(.86,.74,.38));
    }
    Box(Root,PokerAt+FVector(0,6,66.55),{108,1.15,.28},FLinearColor(.86,.74,.38));
    Ink(Root,PokerAt+FVector(0,4,67.4),FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator(),TEXT("BET"),4.2f,FColor(232,196,110));
    for(int s=0;s<8;s++){
        const float A=s/8.f*2.f*PI;
        const FVector Seat=PokerAt+FVector(FMath::Cos(A)*116,FMath::Sin(A)*79,0);
        Box(Root,Seat+FVector(0,0,48),{28,28,4},Brass,true);
        Box(Root,Seat+FVector(0,0,54),{24,24,10},Cloth,true);
        Box(Root,Seat+FVector(FMath::Cos(A)*12,FMath::Sin(A)*12,65),{24,6,23},Cloth)->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(A)-90,0));
        Box(Root,Seat+FVector(0,0,36),{4,4,28},FLinearColor(.1,.03,.02),true);
    }
    const FLinearColor Denom[]={{.72,.04,.04},{.04,.16,.55},{.04,.42,.16},{.08,.06,.1},{.9,.86,.74}};
    for(int c=0;c<5;c++){
        const FVector Stack=PokerAt+FVector(-28.f+c*14.f,36,67);
        for(int n=0;n<7;n++){
            const FVector P=Stack+FVector(0,0,n*.85f);
            Box(Root,P,{4.4,4.4,.7},Denom[c],true);
            if(n==6){
                Box(Root,P+FVector(0,0,.28),{2.1,2.1,.12},FLinearColor(.92,.78,.42),true);
                for(int s=0;s<6;s++){
                    const float A=s/6.f*2.f*PI;
                    Box(Root,P+FVector(FMath::Cos(A)*1.9f,FMath::Sin(A)*1.9f,0),{.5,.85,.6},FLinearColor(.95,.9,.7));
                }
            }
        }
    }
    Box(Root,PokerAt+FVector(48,-28,67.2),{7,5,.4},FLinearColor(.92,.9,.84));
    Ink(Root,PokerAt+FVector(48,-28,67.6),FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator(),TEXT("D"),2.2f,FColor(20,16,12));
    Box(Root,PokerAt+FVector(46,-18,71),{5.4,5.4,8.5},FLinearColor(.31,.125,.035),true);
    Box(Root,PokerAt+FVector(46,-18,75.3),{5.55,5.55,.4},FLinearColor(.82,.72,.51),true);
    for(int i=-1;i<=1;i++){
        auto* Player=People::Spawn(Root,PokerAt+FVector(i*90.,i?49.:76.,-33),-i*57,i+1);
        Player->SetRelativeScale3D(FVector(.94));
    }
    const auto Up=FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator();
    for(int Seat=0;Seat<4;Seat++){
        const FVector Base=PokerAt+FVector(Seat==0?0:(Seat-2)*42, Seat==0?-28:18, 68);
        for(int i=0;i<5;i++) FeltCards[Seat][i]=Ink(Root,Base+FVector((i-2)*7.2,0,0),Up,TEXT(""),3.1f,FColor(244,236,214));
    }
    for(int i=0;i<5;i++) BoardText[i]=Ink(Root,PokerAt+FVector((i-2)*9,0,68.2),Up,TEXT(""),3.4f,FColor(244,236,214));
    Status=Ink(Root,PokerAt+FVector(0,-46,84),FRotator(0,-90,0),TEXT("HOLD'EM"),4.2f,FColor(255,214,120));
    Ink(Root,PokerAt+FVector(0,133,157),FRotator(0,-90,0),TEXT("POKER ROOM"),5.5f,FColor(255,214,120));
    Box(Root,PokerAt+FVector(0,139,155),{150,8,29},{.02,.015,.02});
    CrapsRead[0]=Ink(Root,FVector(0,132,78),FRotator(0,-90,0),TEXT("LAST ROLLS"),3.6f,FColor(255,214,120));
    Box(Root,FVector(0,138,70),{220,6,22},{.015,.012,.02});
    Lamp(PokerAt+FVector(0,0,150),FLinearColor(1,.82,.55));

    const FLinearColor Rim(.46,.18,.06), Track(.62,.36,.16), Baize(.025,.42,.135), Pad(.015,.22,.09);
    const FLinearColor RedFelt(.72,.045,.04), BlackFelt(.015,.012,.014), ZeroGreen(.04,.46,.16);
    const FVector Table=WheelAt+FVector(0,-24,58);
    Box(Root,Table,{186,300,9},FLinearColor(.32,.11,.04));
    Box(Root,Table+FVector(0,0,-12),{174,288,14},FLinearColor(.14,.04,.02));
    Box(Root,Table+FVector(0,4,5.3),{166,276,1.2},Baize);
    Box(Root,Table+FVector(0,146,8),{186,7,5},Brass);
    Box(Root,Table+FVector(0,-146,8),{186,7,5},Brass);
    Box(Root,Table+FVector(90,0,8),{7,288,5},Brass);
    Box(Root,Table+FVector(-90,0,8),{7,288,5},Brass);
    Box(Root,Table+FVector(0,-142,11),{170,10,3},FLinearColor(.08,.025,.02));
    for(const FVector Corner: {FVector(78,128,-30),FVector(-78,128,-30),FVector(78,-128,-30),FVector(-78,-128,-30)})
        Box(Root,Table+Corner,{7,7,46},FLinearColor(.18,.05,.02),true);
    // Continuous gold keyline beneath the printed enamel fields.
    Spots.Reset();
    const FColor Cream(255,246,214), Gold(255,212,124);
    auto Print=[&](double X,double Y,const FString& Text,float Size,FColor Color){
        return Ink(Root,{X,Y,PrintZ+.13},Up,Text,Size,Color);
    };
    auto Field=[&](float X,float Y,float W,float H,int Type,int Index,const FString& Text,float Size,FLinearColor Tint){
        Spots.Add(BetSpot{FVector(X,Y,PrintZ),W,H,Type,Index});
        Box(Root,{X,Y,64.12},{W-.45,H-.45,.16},Tint)->SetCastShadow(false);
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
        Box(Root,{double(X),-110,64.11},{10.55,33.55,.14},Felt);
        for(int Y:{-118,-102}) Box(Root,{double(X),double(Y),64.22},{4,4,.1},Brass)->SetRelativeRotation(FRotator(0,45,0));
    }
    Print(560,-17,TEXT("A M E R I C A N    R O U L E T T E"),5.4f,Gold);
    for(int Side:{-1,1}){
        const double X=560+Side*81;
        Box(Root,{X,-31,64.05},{.65,264,.24},Brass);
        Box(Root,{560+Side*89.,-34,68.7},{10,286,4},Cloth);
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
        for(int i=0;i<6;i++){
            const FVector P(X,29.5+9*i,65.15);
            const int Count=3+(i*5+Side)%7;
            for(int j=0;j<Count;j++) Box(Root,P+FVector(0,0,.42+j*.88),{6.35,6.35,.84},Denom[i%5],true);
            Check(nullptr,P+FVector(0,0,Count*.88),Denom[i%5]);
        }
    }
    People::Spawn(Root,{672,55,5},-90,100)->SetRelativeScale3D(FVector(.86));
    People::Spawn(Root,{446,-78,-18},90,1)->SetRelativeScale3D(FVector(.88));
    People::Spawn(Root,{674,-145,-18},-90,2)->SetRelativeScale3D(FVector(.88));

    WheelCenter=WheelAt+FVector(0,62,67);
    auto* Head=NewObject<USceneComponent>(Root);
    Head->SetupAttachment(Root->GetRootComponent());
    Head->SetRelativeLocation(WheelCenter);
    Head->RegisterComponent();
    WheelHead=Head;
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
    Piece(RootComp,Cyl,WheelCenter+FVector(0,0,-1.4),FRotator::ZeroRotator,{104,104,3.4},FLinearColor(.18,.06,.025));
    Piece(RootComp,Cyl,WheelCenter+FVector(0,0,.4),FRotator::ZeroRotator,{94,94,.55},FLinearColor(.10,.035,.02));
    for(int i=0;i<64;i++){
        const float A=i/64.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*54.f,FMath::Sin(A)*54.f,2.5f);
        Piece(RootComp,Cube,P,FRotator(0,FMath::RadiansToDegrees(A),0),{7.2,5.65,10},Rim);
        Piece(RootComp,Cube,P+FVector(0,0,5.1),FRotator(0,FMath::RadiansToDegrees(A),0),{1.15,5.35,.25},Brass);
    }
    for(int i=0;i<48;i++){
        const float A=i/48.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*48.5f,FMath::Sin(A)*48.5f,3.2f);
        Piece(RootComp,Cube,P,FRotator(0,FMath::RadiansToDegrees(A),0),{5.4,6.6,1.5},Track);
    }
    for(int i=0;i<8;i++){
        const float A=(i+.5f)/8.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*48.2f,FMath::Sin(A)*48.2f,4.3f);
        Piece(RootComp,Cube,P,FRotator(18,FMath::RadiansToDegrees(A)+45.f,0),{3.4,1.5,1.2},Brass);
    }
    Piece(Head,Cyl,{0,0,1},FRotator::ZeroRotator,{66,66,.75},Brass);
    Piece(Head,Cyl,{0,0,1.5},FRotator::ZeroRotator,{64,64,.55},Wood);
    Piece(Head,Cyl,{0,0,1.9},FRotator::ZeroRotator,{55,55,.4},Brass);
    Piece(Head,Cyl,{0,0,2.2},FRotator::ZeroRotator,{53.5,53.5,.4},Rim);
    Piece(Head,Cyl,{0,0,2.5},FRotator::ZeroRotator,{31,31,.4},Wood);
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
    const TCHAR* Names[]={TEXT("HOLD'EM"),TEXT("OMAHA"),TEXT("5-CARD DRAW")};
    FString Line=Names[Kind];
    if(Phase==0) return Line+TEXT("   /   SPACE deal");
    const int N=Kind==2?5:Kind==1?4:2;
    Line+=TEXT("   ");
    for(int i=0;i<N;i++) Line+=Face(Kind==2?Draw[0][i]:Hole[0][i])+(Hold[i]&&Kind==2?TEXT("*"):TEXT(" "));
    if(Kind<2 && Streets) { Line+=TEXT("  |  "); for(int i=0;i<Streets;i++) Line+=Face(Board[i])+TEXT(" "); }
    return Line;
}
void Tick(float Dt, float& Rack, FString& Note){
    RoomLife+=Dt;
    if(Seated()) EntryTime=FMath::Min(EntryTime+Dt,EntryHold+EntryMove);
    if(Spin<=0) return;
    Spin=FMath::Max(0.f,Spin-Dt);
    // Analytic motion: no frame-dependent integration or wrap near the drop.
    const float U=1.f-Spin/Duration;
    const float Yaw=StartYaw+Travel*U*(2.f-U);
    if(WheelHead.IsValid()) WheelHead->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(Yaw),0));
    const float Lift=FMath::SmoothStep(0.f,.32f,Duration-Spin);
    const float Drop=1.f-FMath::SmoothStep(.55f,1.55f,Spin);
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
        Stake=FMath::Clamp(Chip,5.f,500.f);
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
    const TCHAR* Names[]={TEXT("HOLD'EM"),TEXT("OMAHA"),TEXT("5-CARD DRAW")};
    if(Phase==0 && (Action==Left||Action==Right)){ Kind=(Kind+(Action==Right?1:2))%3; if(Status.IsValid()) Status->SetText(FText::FromString(Names[Kind])); }
    if(Phase==0 && Action==Deal){
        const float Ante=FMath::Clamp(Chip,5.f,100.f);
        if(Rack<Ante){ Note=TEXT("Rack short for the ante"); return true; }
        Rack-=Ante; Mine=Ante; Pot=Ante;
        for(int i=0;i<3;i++) if(OppStack[i]>=Ante){ OppStack[i]-=Ante; Pot+=Ante; Live[i]=true; } else Live[i]=false;
        DealFresh(); Mine=Ante; Phase=1; ShowCards();
        Note=FString::Printf(TEXT("%s dealt   /   F fold  C call  R raise"), Names[Kind]);
        return true;
    }
    if(Phase==1 && Kind==2 && Action>=T0 && Action<=T4){ Hold[Action-T0]=!Hold[Action-T0]; ShowCards(); Note=TEXT("1-5 mark discards   /   SPACE draw"); return true; }
    if(Phase!=1) return true;
    if(Action==Fold){ Phase=0; ShowCards(); Note=TEXT("You fold"); return true; }
    if(Action==Call || Action==Raise || (Kind==2 && Action==Deal)){
        if(Action==Raise){
            if(Rack<Chip){ Note=TEXT("Rack short for the raise"); return true; }
            Rack-=Chip; Mine+=Chip; Pot+=Chip;
            for(int i=0;i<3;i++) if(Live[i]){
                if(OppStack[i]>=Chip && (Next()%100) < (i==1?42ull:74ull)){ OppStack[i]-=Chip; Pot+=Chip; }
                else Live[i]=false;
            }
        }
        if(Kind==2){
            Cards::Deck Deck; Deck.Reset();
            for(int s=0;s<4;s++) for(int i=0;i<5;i++) if(s==0?Hold[i]:(Next()%5==0)) Draw[s][i]=Deck.Draw(Next);
        } else Streets=5;
        ShowCards();
        Pay(Rack,Note);
        return true;
    }
    return true;
}
}
