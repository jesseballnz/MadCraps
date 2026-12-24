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
static float Stake=10, Pot=0, Mine=0, Spin=0, Ball=0, OppStack[3]={820,640,910};
static bool Live[3]={true,true,true}, Hold[5]={};
static Cards::Card Hole[4][4], Board[5], Draw[4][5];
static int Drawn[4]={}, Streets=0;
static uint64_t Rng=0xC0FFEEULL;
static TWeakObjectPtr<UTextRenderComponent> FeltCards[4][5], BoardText[5], Status, WheelRead[16], CrapsRead[12];
static TWeakObjectPtr<UStaticMeshComponent> BallMesh, SpinCell[8], PokerGlass, PokerSmoke[3];
static TWeakObjectPtr<UTextRenderComponent> SpinRead[8];
static float RoomLife=0;
static TWeakObjectPtr<USceneComponent> WheelHead;
static FVector WheelCenter;
static float SpinYaw=0;
static constexpr float PocketRadius=38.f, TrackRadius=48.5f, WheelRest=-PI/2.f;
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
        const FVector Seat=PokerAt+FVector(FMath::Cos(A)*96,FMath::Sin(A)*58,0);
        Box(Root,Seat+FVector(0,0,48),{28,28,4},Brass,true);
        Box(Root,Seat+FVector(0,0,54),{24,24,10},Cloth,true);
        Box(Root,Seat+FVector(-FMath::Cos(A)*12,-FMath::Sin(A)*12,70),{22,6,16},Cloth);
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
    PokerGlass=Box(Root,PokerAt+FVector(46,-18,72),{5.4,5.4,8.5},FLinearColor(.62,.78,.86),true);
    Box(Root,PokerAt+FVector(46,-18,71.2),{4.2,4.2,4.2},FLinearColor(.72,.38,.1),true);
    Box(Root,PokerAt+FVector(-58,-16,67.3),{8,8,1.2},FLinearColor(.2,.18,.16),true);
    Box(Root,PokerAt+FVector(-56,-16,68),{0.5,3.4,0.5},FLinearColor(.9,.88,.8));
    for(int p=0;p<3;p++) PokerSmoke[p]=Box(Root,PokerAt+FVector(-56,-16,72),{1.4,1.4,1.4},FLinearColor(.7,.7,.68),true);
    for(int s=0;s<6;s++){
        const float A=s/6.f*2.f*PI;
        Box(Root,PokerAt+FVector(FMath::Cos(A)*78,FMath::Sin(A)*46,58),{28,28,4},Brass,true);
        Box(Root,PokerAt+FVector(FMath::Cos(A)*78,FMath::Sin(A)*46,62),{22,22,10},Cloth,true);
    }
    const auto Up=FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator();
    for(int Seat=0;Seat<4;Seat++){
        const FVector Base=PokerAt+FVector(Seat==0?0:(Seat-2)*42, Seat==0?-28:18, 68);
        for(int i=0;i<5;i++) FeltCards[Seat][i]=Ink(Root,Base+FVector((i-2)*7.2,0,0),Up,TEXT(""),3.1f,FColor(244,236,214));
    }
    for(int i=0;i<5;i++) BoardText[i]=Ink(Root,PokerAt+FVector((i-2)*9,0,68.2),Up,TEXT(""),3.4f,FColor(244,236,214));
    Status=Ink(Root,PokerAt+FVector(0,-46,84),FRotator(0,-90,0),TEXT("HOLD'EM"),4.2f,FColor(255,214,120));
    Ink(Root,PokerAt+FVector(0,62,96),FRotator(0,-90,0),TEXT("POKER ROOM"),5.5f,FColor(255,214,120));
    Box(Root,PokerAt+FVector(0,78,78),{150,8,28},{.02,.015,.02});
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
    const float FeltZ=Table.Z+6.05f;
    auto Rule=[&](FVector P,FVector Size){ Box(Root,P,Size,FLinearColor(.86,.68,.28)); };
    auto Label=[&](FVector P,const FString& Text,float Size,FColor Color){ Ink(Root,P,Up,Text,Size,Color); };
    const float AX=WheelAt.X, ZeroY=WheelAt.Y-10.f, Row0=WheelAt.Y-20.f, Pitch=6.5f;
    const float ColX[3]={AX+18.f,AX,AX-18.f};
    const float GridTop=ZeroY+5.4f, GridBot=Row0-15.6f*Pitch;
    for(int c=0;c<4;c++) Rule(FVector(AX+27.f-c*18.f,(GridTop+GridBot)*.5f,FeltZ),{.45,GridTop-GridBot,.28});
    Rule(FVector(AX,ZeroY+5.4f,FeltZ),{54,.42,.28});
    Rule(FVector(AX,ZeroY-5.4f,FeltZ),{54,.42,.28});
    Rule(FVector(AX,ZeroY,FeltZ),{.45,10.8,.28});
    Box(Root,FVector(AX+9,ZeroY,FeltZ-.15f),{17.2,10.2,.4},FLinearColor(.05,.5,.18));
    Box(Root,FVector(AX-9,ZeroY,FeltZ-.15f),{17.2,10.2,.4},FLinearColor(.05,.5,.18));
    Label(FVector(AX+9,ZeroY,FeltZ+.35f),TEXT("0"),4.6f,FColor::White);
    Label(FVector(AX-9,ZeroY,FeltZ+.35f),TEXT("00"),4.1f,FColor::White);
    for(int i=0;i<12;i++){
        const float Y=Row0-i*Pitch;
        Rule(FVector(AX,Y+Pitch*.5f,FeltZ),{54,.42,.28});
        for(int c=0;c<3;c++){
            const int Value=i*3+c+1;
            Label(FVector(ColX[c],Y,FeltZ+.4f),FString::FromInt(Value),4.4f,Wheel::IsRed(Value)?FColor(198,24,28):FColor(18,14,16));
        }
    }
    Rule(FVector(AX,Row0-11.5f*Pitch,FeltZ),{54,.42,.28});
    const float ColBetY=Row0-12.15f*Pitch;
    for(int c=0;c<3;c++) Label(FVector(ColX[c],ColBetY,FeltZ+.35f),TEXT("2 TO 1"),2.5f,FColor(232,196,120));
    Rule(FVector(AX,ColBetY-4.2f,FeltZ),{54,.42,.28});
    const float DozenY=ColBetY-8.6f;
    const TCHAR* Dozens[]={TEXT("1st 12"),TEXT("2nd 12"),TEXT("3rd 12")};
    for(int c=0;c<3;c++) Label(FVector(ColX[c],DozenY,FeltZ+.35f),Dozens[c],3.1f,FColor(244,220,160));
    Rule(FVector(AX,DozenY-4.6f,FeltZ),{54,.42,.28});
    const float OutY=DozenY-9.4f;
    const TCHAR* Outside[]={TEXT("1-18"),TEXT("EVEN"),TEXT("RED"),TEXT("BLACK"),TEXT("ODD"),TEXT("19-36")};
    for(int c=0;c<6;c++){
        const float X=AX+22.5f-c*9.f;
        if(c==2) Box(Root,FVector(X,OutY,FeltZ-.1f),{8.2,8.2,.3},RedFelt);
        if(c==3) Box(Root,FVector(X,OutY,FeltZ-.1f),{8.2,8.2,.3},BlackFelt);
        Label(FVector(X,OutY,FeltZ+.4f),Outside[c],c==2||c==3?2.3f:2.5f,c==3?FColor::White:c==2?FColor::White:FColor(244,220,160));
    }
    Rule(FVector(AX,OutY+4.6f,FeltZ),{54,.42,.28});
    Rule(FVector(AX,OutY-4.6f,FeltZ),{54,.42,.28});
    for(int c=0;c<7;c++) Rule(FVector(AX+27.f-c*9.f,OutY,FeltZ),{.42,8.4,.28});
    const FLinearColor Checks[]={{.92,.9,.84},{.72,.08,.07},{.08,.32,.14},{.08,.12,.55},{.04,.04,.05},{.42,.08,.55}};
    for(int i=0;i<8;i++){
        const FVector Stack=FVector(AX+(i<4?-58.f:58.f), ZeroY-8- (i%4)*28.f, FeltZ+1.6f);
        Box(Root,Stack,{4.2,4.2,2.4},Checks[i%6],true);
        Box(Root,Stack+FVector(0,0,1.5f),{4.2,4.2,1.1},Checks[(i+2)%6],true);
    }
    Box(Root,FVector(ColX[1],Row0-5*Pitch,FeltZ+1.1f),{3.6,3.6,1.3},FLinearColor(.93,.91,.86),true);
    Box(Root,FVector(AX+22.5f-2*9.f,OutY,FeltZ+1.1f),{3.8,3.8,1.3},RedFelt,true);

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
    Piece(RootComp,Cyl,WheelCenter+FVector(0,0,-1),FRotator::ZeroRotator,{104,104,3},FLinearColor(.18,.06,.025));
    Piece(RootComp,Cyl,WheelCenter+FVector(0,0,.4),FRotator::ZeroRotator,{78,78,1.6},FLinearColor(.10,.035,.02));
    for(int i=0;i<64;i++){
        const float A=i/64.f*2.f*PI;
        const FVector P=WheelCenter+FVector(FMath::Cos(A)*54.f,FMath::Sin(A)*54.f,5.f);
        Piece(RootComp,Cube,P,FRotator(0,FMath::RadiansToDegrees(A),0),{7.2,6.0,12},Rim);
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
    Piece(Head,Cyl,FVector(0,0,1.4f),FRotator::ZeroRotator,{22,22,1.1},Brass);
    Piece(Head,Cone,FVector(0,0,4.2f),FRotator::ZeroRotator,{16,16,6.5},FLinearColor(.72,.5,.16));
    Piece(Head,Cyl,FVector(0,0,7.6f),FRotator::ZeroRotator,{2.6,2.6,1.6},FLinearColor(.93,.78,.42));
    Piece(Head,Sphere,FVector(0,0,8.6f),FRotator::ZeroRotator,{1.8,1.8,1.8},FLinearColor(.95,.82,.46));
    for(int i=0;i<Wheel::Pockets;i++){
        const float A=i/float(Wheel::Pockets)*2.f*PI;
        const int N=Wheel::Order[i];
        const FLinearColor Tint=Wheel::Green(N)?ZeroGreen:Wheel::IsRed(N)?RedFelt:BlackFelt;
        const FVector Out(FMath::Cos(A),FMath::Sin(A),0);
        const FRotator Yaw(0,FMath::RadiansToDegrees(A),0);
        Piece(Head,Cube,Out*39.2f+FVector(0,0,.7f),Yaw,{8.2,5.2,1.1},Tint);
        const float Edge=A+PI/38.f;
        Piece(Head,Cube,FVector(FMath::Cos(Edge),FMath::Sin(Edge),0)*39.2f+FVector(0,0,1.35f),FRotator(0,FMath::RadiansToDegrees(Edge),0),{7.6,.45,1.8},FLinearColor(.86,.78,.62));
        auto* Digit=InkOn(Root,Head,Out*39.2f+FVector(0,0,1.4f),FRotator::ZeroRotator,N==37?TEXT("00"):FString::FromInt(N),2.5f,FColor::White);
        const FQuat Flat=FRotationMatrix::MakeFromZX(Out,FVector::UpVector).ToQuat();
        Digit->SetRelativeRotation(FQuat(FVector::UpVector,PI/2)*Flat);
    }
    Head->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(WheelRest),0));
    BallMesh=Piece(RootComp,Sphere,WheelCenter+FVector(0,-PocketRadius,1.8f),FRotator::ZeroRotator,{2.8,2.8,2.8},FLinearColor(.96,.95,.92));
    const FVector SpinBoard=WheelAt+FVector(64,-96,76);
    const FRotator FacePlayer(0,-90,0);
    Box(Root,SpinBoard,{28,3,22},FLinearColor(.01,.01,.014));
    Box(Root,SpinBoard+FVector(0,-1.6,0),{24,1,16},FLinearColor(.012,.016,.03));
    Ink(Root,SpinBoard+FVector(0,-2.3,6.2),FacePlayer,TEXT("LAST SPINS"),2.4f,FColor(255,214,120));
    for(int i=0;i<8;i++){
        const FVector Cell=SpinBoard+FVector(-10.5f+i*3.f, -2.2f, -1.4f);
        SpinCell[i]=Box(Root,Cell,{2.6,1.2,3.2},FLinearColor(.02,.015,.018));
        SpinRead[i]=Ink(Root,Cell+FVector(0,-.8,0),FacePlayer,TEXT(""),1.7f,FColor::White);
    }
    {
        const int Seed[]={17,32,0,8,37,21,5,14};
        for(int i=0;i<8;i++) WheelHist[i]=Seed[i];
        WheelN=8;
        RefreshSpins();
    }
    Ink(Root,WheelAt+FVector(0,-142,78),FRotator(0,-90,0),TEXT("ROULETTE"),6.4f,FColor(255,214,120));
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
void Toggle(int Which){ Where=Where==Which?-1:Which; }
FVector Lens(){ return Where==1?WheelAt+FVector(0,-48,66):PokerAt+FVector(0,-10,68); }
FString Glass(){
    if(Where==1){
        const TCHAR* Names[]={TEXT("straight"),TEXT("red"),TEXT("black"),TEXT("odd"),TEXT("even"),TEXT("low"),TEXT("high"),TEXT("dozen"),TEXT("column")};
        FString Pick=BetKind==Wheel::Straight?(Straight==37?TEXT("00"):FString::FromInt(Straight)):FString(Names[BetKind]);
        return FString::Printf(TEXT("%s   $%.0f"),*Pick,Stake);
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
    if(PokerGlass.IsValid()){
        const float Sip=FMath::Max(0.f,FMath::Sin(RoomLife*.9f))*12.f;
        PokerGlass->SetRelativeLocation(PokerAt+FVector(46,-18,72+Sip));
    }
    for(int p=0;p<3;p++) if(PokerSmoke[p].IsValid()){
        const float t=FMath::Fmod(RoomLife*.6f+p*.33f,1.f);
        PokerSmoke[p]->SetRelativeLocation(PokerAt+FVector(-56+FMath::Sin(t*7+p)*3,-16-t*8,70+t*16));
        PokerSmoke[p]->SetRelativeScale3D(FVector(.8f+t*2.6f)/100.f);
    }
    if(Spin<=0 || !BallMesh.IsValid()) return;
    Spin=FMath::Max(0.f,Spin-Dt);
    Ball+=Dt*(6.f+Spin*26.f);
    SpinYaw+=Dt*(2.4f+Spin*7.f);
    const float Yaw=WheelRest+SpinYaw;
    if(WheelHead.IsValid()) WheelHead->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(Yaw),0));
    const float Drop=Spin<=0?1.f:FMath::Clamp(1.f-Spin/.4f,0.f,1.f);
    const float PocketA=Yaw+Pocket/float(Wheel::Pockets)*2.f*PI;
    const float A=-Ball+FMath::FindDeltaAngleRadians(-Ball,PocketA)*Drop;
    const float R=FMath::Lerp(TrackRadius,PocketRadius,Drop);
    BallMesh->SetRelativeLocation(WheelCenter+FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,FMath::Lerp(5.4f,1.7f,Drop)));
    if(Spin<=0){
        const int Result=Wheel::Order[Pocket];
        const int Profit=Wheel::Profit(Wheel::Kind(BetKind),Straight,Result);
        const float Back=(1+Profit)*Stake;
        if(Back>0) Rack+=Back;
        for(int i=15;i>0;i--) WheelHist[i]=WheelHist[i-1];
        WheelHist[0]=Result; WheelN=FMath::Min(16,WheelN+1);
        RefreshSpins();
        Note=FString::Printf(TEXT("%s   /   %+.0f"), Result==37?TEXT("00"):*FString::FromInt(Result), Back-Stake);
    }
}
bool Act(int Action, float Chip, float& Rack, FString& Note){
    if(Where<0) return false;
    if(Action==Leave){ Where=-1; return true; }
    if(Where==1){
        if(Spin>0) return true;
        if(Action==Left||Action==Right) BetKind=(BetKind+(Action==Right?1:8))%9;
        if(Action==Up||Action==Down) Straight=Action==Up?(Straight==37?0:Straight+1):(Straight==0?37:Straight-1);
        Stake=FMath::Clamp(Chip,5.f,500.f);
        if(Action==Deal){
            if(Rack<Stake){ Note=TEXT("Rack short for that spin"); return true; }
            Rack-=Stake;
            Pocket=int(Next()%38ull);
            Spin=2.6f; Ball=0; SpinYaw=0;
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
