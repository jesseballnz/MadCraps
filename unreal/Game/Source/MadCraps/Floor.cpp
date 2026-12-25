#include "People.h"
#include "Floor.h"
#include "Slots.h"
#include "SlotArt.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
namespace Floor {
static constexpr int Machines=14;
static TWeakObjectPtr<USceneComponent> Root;
static const FVector Button(17,-31,8);
struct Seat {
    int Kind=0;
    int Stop[5]{};
    float From[5]{}, To[5]{}, Spin=0, Cool=1;
    int Win=0, Stake=0;
    bool Mine=false;
    float Wallet=0;
    uint64_t Rng=1;
    FVector At=FVector::ZeroVector;
    SlotArt::Window Grid,Top;
    TWeakObjectPtr<UTextRenderComponent> Meter;
    TWeakObjectPtr<UStaticMeshComponent> Trace[4],Cap;
    int Wins[10]{}, NWins=0, Last=-2;
    float Flash=0;
    bool Dirty=true;
    TWeakObjectPtr<UPointLightComponent> Lamp;
    TWeakObjectPtr<USceneComponent> Body;
};
static Seat Bank[Machines];
static TWeakObjectPtr<USceneComponent> Walker[3];
static TWeakObjectPtr<USceneComponent> Legs[3][2],Arms[3][2];
static bool Built=false;
static float Age=0;
static UStaticMeshComponent* Box(AActor* Owner,FVector P,FVector Size,FLinearColor Color,bool Round=false){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetupAttachment(Owner->GetRootComponent());
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetRelativeLocation(P);
    M->SetRelativeScale3D(Size/100.0);
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* Mat=M->CreateDynamicMaterialInstance(0,Base)) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    M->ComponentTags.Add(TEXT("SlotBank"));
    M->RegisterComponent();
    return M;
}
static const TCHAR* Letter(int Sym){
    static const TCHAR* L[]={TEXT("W"),TEXT("7"),TEXT("="),TEXT("B"),TEXT("P"),TEXT("O"),TEXT("L"),TEXT("C"),TEXT("*")};
    return L[FMath::Clamp(Sym,0,8)];
}
bool HitSpin(int Machine,FVector Origin,FVector Direction){
    if(!Root.IsValid()||Machine<0||Machine>=Machines)return false;
    const auto& Space=Root->GetComponentTransform();
    const FVector O=Space.InverseTransformPosition(Origin)-Bank[Machine].At-Button;
    const FVector D=Space.InverseTransformVector(Direction);
    if(D.Y<=1.e-7||O.Y>=0)return false;
    FVector P=O-D*(O.Y/D.Y);
    return P.X*P.X+P.Z*P.Z<=36.;
}
static float Position(const Seat& S,int r){
    if(S.Spin<=0)return S.Stop[r];
    float t=FMath::Min(1.f,(1-S.Spin)/(.64f+.36f*r/(S.Kind?2:4)));
    // Constant strip speed followed by a quadratic brake; stop on the exact ticket.
    float u=t<.44f?t/.72f:1.f-(1-t)*(1-t)/.8064f;
    return FMath::Lerp(S.From[r],S.To[r],u);
}
static int Symbol(const Seat& S,int Reel,float Stop,int Row){
    const int Base=FMath::FloorToInt(Stop);
    const int Stops=S.Kind?Slots::Bells::Stops:Slots::Lights::Stops;
    const int Index=(Base+Row-1+Stops)%Stops;
    return S.Kind?Slots::Bells::At(Reel,Index):Slots::Lights::At(Reel,Index);
}
int Count(){ return Machines; }
int CabinetAt(FVector Origin,FVector Direction){
    if(!Root.IsValid())return -1;
    const auto& Space=Root->GetComponentTransform();
    const FVector O=Space.InverseTransformPosition(Origin), D=Space.InverseTransformVector(Direction);
    if(D.Y<.0001)return -1;
    for(int i=0;i<Machines;i++){
        const FVector Local=O-Bank[i].At;
        for(int k=0;k<=(Bank[i].Top.Face.IsValid()?1:0);k++){
            const double t=((k?-38.6:-26.1)-Local.Y)/D.Y;
            const FVector P=Local+t*D;
            if(t>0&&FMath::Abs(P.X)<(k?40:31)&&FMath::Abs(P.Z-(k?109:35))<(k?25:32))return i;
        }
    }
    return -1;
}
const TCHAR* Title(int Machine){ return Bank[FMath::Clamp(Machine,0,Machines-1)].Kind?TEXT("RAIL BELLS"):TEXT("NUGGET LIGHTS"); }
FVector Lens(int Machine){
    const auto& S=Bank[FMath::Clamp(Machine,0,Machines-1)];
    return S.At+FVector(0,-86,18);
}
FString Glass(int Machine){
    const auto& S=Bank[FMath::Clamp(Machine,0,Machines-1)];
    FString Out;
    const int Reels=S.Kind?3:5;
    for(int Row=0;Row<3;Row++){
        for(int Reel=0;Reel<Reels;Reel++) Out+=FString::Printf(TEXT(" %s"),Letter(Symbol(S,Reel,Position(S,Reel),Row)));
        if(Row<2) Out+=TEXT("\n");
    }
    return Out;
}
static void Paint(Seat& S){
    const int Reels=S.Kind?3:5;
    const double Pitch=50./Reels;
    if(S.Dirty||S.Spin>0){
        for(int r=0;r<Reels;r++){
            float stop=Position(S,r);
            double fraction=stop-FMath::FloorToInt(stop),col=r-(Reels-1)*.5;
            for(int row=0;row<4;row++){
                int sym=Symbol(S,r,stop,row);
                S.Grid.Tile(sym,col*Pitch,row-1-fraction,Pitch,10);
                if(S.Top.Face.IsValid())S.Top.Tile(sym,col*70/Reels,row-1-fraction,70./Reels,14);
            }
        }
        S.Grid.Flush();S.Top.Flush();S.Dirty=S.Spin>0;
    }
    int line=S.Spin>0?-3:S.NWins?S.Wins[int(S.Flash/.85f)%S.NWins]:-1;
    if(line==S.Last)return;
    S.Last=line;
    FString caption=S.Kind?TEXT("1 LINE"):TEXT("9 LINES");
    if(line==-3)caption=TEXT("ROLLING");
    else if(line>=0){
        const FString path=line==9?FString(TEXT("GEMS")):FString::Printf(TEXT("L%d"),line+1);
        caption=FString::Printf(TEXT("%s  $%.2f"),*path,S.Win/100.);
    }
    else if(S.Stake)caption=FString::Printf(TEXT("BET  $%.2f"),S.Stake/100.);
    if(auto* Text=S.Meter.Get())Text->SetText(FText::FromString(caption));
    if(auto* Cap=S.Cap.Get())if(auto* M=Cast<UMaterialInstanceDynamic>(Cap->GetMaterial(0)))
        M->SetVectorParameterValue(TEXT("Color"),line==-3?FLinearColor(.24,.01,.025):line>=0?FLinearColor(.01,.7,.32):FLinearColor(.91,.012,.055));
    for(int r=0;r<Reels-1;r++)if(auto* Bar=S.Trace[r].Get()){
        bool show=(line>=0&&line<9)||(line==-1&&S.Kind);
        Bar->SetVisibility(show);
        if(!show)continue;
        int n=FMath::Max(line,0);
        double a=10*(1-Slots::Lights::Line[n][r]),b=10*(1-Slots::Lights::Line[n][r+1]);
        Bar->SetRelativeLocationAndRotation(S.At+FVector((r+1-Reels*.5)*Pitch,-26.35,34+(a+b)*.5),FRotator(FMath::RadiansToDegrees(atan2(b-a,Pitch)),0,0));
        Bar->SetRelativeScale3D(FVector(sqrt(Pitch*Pitch+(b-a)*(b-a)),.12,line<0?.13:.38)/100.);
    }
}
void Build(AActor* T){
    if(!T || (Built && Root.IsValid())) return;
    Built=true;Root=T->GetRootComponent();
    auto* Art=SlotArt::Print(T);
    const FLinearColor Cabinet(.03,.02,.045), Brass(.72,.54,.22), Screen(.01,.012,.02);
    for(int i=0;i<Machines;i++){
        auto& S=Bank[i];
        S=Seat{};
        S.Kind=i%2;
        S.Rng=0x51F000 + uint64_t(i+1)*0x9E3779B97F4A7C15ull;
        S.Wallet=380.f+70.f*i;
        S.Cool=0.8f+0.37f*i;
        const float X=(i-3.5f)*92.f;
        S.At=i<8?FVector(X,438,0):FVector((i<11?-1:1)*(466+88*((i-8)%3)),553,0);
        const FLinearColor Enamel=S.Kind?FLinearColor(.24,.008,.035):FLinearColor(.004,.12,.14);
        const FLinearColor Gold(1,.69,.23),Ivory(1,.88,.52);
        auto Panel=[&](double x,double y,double z,double w,double d,double h,FLinearColor c){
            return Box(T,S.At+FVector(x,y,z),{w,d,h},c);
        };
        auto Disc=[&](FVector p,double diameter,double depth,FLinearColor c){
            auto* M=Box(T,S.At+p,{diameter,diameter,depth},c,true);
            M->SetRelativeRotation(FRotator(0,0,90));return M;
        };
        auto Sign=[&](FVector p,float size,const TCHAR* words){
            auto* Text=NewObject<UTextRenderComponent>(T);
            Text->SetupAttachment(T->GetRootComponent());Text->SetRelativeLocation(S.At+p);
            Text->SetRelativeRotation(FRotator(0,-90,0));Text->SetHorizontalAlignment(EHTA_Center);
            Text->SetVerticalAlignment(EVRTA_TextCenter);Text->SetTextRenderColor(FColor(255,231,159));
            Text->SetWorldSize(size);Text->SetText(FText::FromString(words));
            Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);Text->ComponentTags.Add(TEXT("SlotBank"));Text->RegisterComponent();return Text;
        };
        Panel(0,0,-8,66,42,164,Cabinet);
        Panel(0,-22,32,64,3,70,Brass);Panel(0,-24,32,62,2,68,Enamel);
        Panel(0,-25,34,55,1,35,Gold);Panel(0,-25.6,34,53,.6,33,Screen);
        Panel(0,-25.4,58,46,.8,10,Gold);Panel(0,-26,58,45,.6,9,Screen);
        Sign({0,-26.6,58},5.8f,Title(i));
        for(int side:{-1,1}){
            for(int k=0;k<3;k++){
                Panel(side*(29+k*1.5),-25.7,33,.74,1.6,63-k*4,k==1?Gold:Brass);
                Panel(side*(24+k*1.4),-26,58,.82,1,8-k*2,Gold);
                Panel(side*(10+k*4),-22,-34,1,2,43-k*6,Brass);
            }
            for(int k=0;k<7;k++)Disc({side*28.,-26.4,19.+5*k},1.15,.6,k==3?Gold:Ivory);
            Panel(side*26.3,-26.4,34,1.65,.3,1.65,Gold)->SetRelativeRotation(FRotator(45,0,0));
        }
        for(int k=0;k<3;k++)Panel(0,-22,67+k*2,59-10*k,5,1.2,k==1?Enamel:Brass);
        for(int k=-4;k<=4;k++)Panel(k*2.3,-25,68,.95,1,11-FMath::Abs(k)*1.5,Gold)->SetRelativeRotation(FRotator(k*8,0,0));
        Panel(0,-24,8,61,7,17,Cabinet);Panel(0,-27.6,16,62,1,1,Gold);
        Panel(0,-27.6,0,62,1,1,Brass);Panel(-10,-27.7,8,32,.7,10,Brass);Panel(-10,-28.2,8,31,.6,9,Screen);
        S.Meter=Sign({-10,-28.8,8},4.1f,TEXT("READY"));
        Disc({17,-28,8},15,1,Gold);Disc({17,-29,8},13.5,1,Screen);
        S.Cap=Disc({17,-30,8},12,2,Enamel);Sign(Button+FVector(0,-.18,0),3.65f,TEXT("SPIN"));
        S.Grid.Make(T,S.At+FVector(0,-26.1,34),Art);
        for(int r=0;r<(S.Kind?2:4);r++)S.Trace[r]=Panel(0,-26.35,34,1,.1,.2,FLinearColor(1,.025,.055));
        if(i>=2&&i<=5){
            Panel(0,-32,109,80,6,50,Brass);Panel(0,-36,109,77,3,47,Enamel);
            Panel(0,-37.8,109,73,1,44,Screen);S.Top.Make(T,S.At+FVector(0,-38.6,109),Art);
        }
        auto* Lamp=NewObject<UPointLightComponent>(T);
        Lamp->SetupAttachment(T->GetRootComponent());
        Lamp->SetRelativeLocation(S.At+FVector(0,-55,42));
        Lamp->SetIntensity(0);
        Lamp->SetAttenuationRadius(90);
        Lamp->SetLightColor(FLinearColor(1,.72,.3));
        Lamp->SetCastShadows(false);
        Lamp->ComponentTags.Add(TEXT("SlotBank"));
        Lamp->RegisterComponent();
        S.Lamp=Lamp;
        {
            S.Body=People::Spawn(T,S.At+FVector(0,-55,-90),180,i);
        }
        for(int Reel=0;Reel<5;Reel++) S.Stop[Reel]=int(Slots::Mix(S.Rng)%(S.Kind?Slots::Bells::Stops:Slots::Lights::Stops));
        Paint(S);
    }
    for(int i=0;i<3;i++){
        Walker[i]=People::Spawn(T,FVector::ZeroVector,0,100+i);
        TArray<USceneComponent*> Parts;Walker[i]->GetChildrenComponents(true,Parts);
        for(auto* Part:Parts){
            if(Part->ComponentHasTag(TEXT("SwingL")))Arms[i][0]=Part;
            if(Part->ComponentHasTag(TEXT("SwingR")))Arms[i][1]=Part;
            if(Part->ComponentHasTag(TEXT("StrideL")))Legs[i][0]=Part;
            if(Part->ComponentHasTag(TEXT("StrideR")))Legs[i][1]=Part;
        }
    }
}
bool Spin(int Machine,float& Dollars,int LineCents,FString& Call){
    if(!Built || Machine<0 || Machine>=Machines) return false;
    auto& S=Bank[Machine];
    if(S.Spin>0){ Call=TEXT("Reels still turning"); return false; }
    LineCents=FMath::Clamp(LineCents,100,50000);
    const int Stake=LineCents*(S.Kind?1:Slots::Lights::Lines);
    const int Have=FMath::RoundToInt(Dollars*100.f);
    if(Have<Stake){ Call=TEXT("Not enough on the rack"); return false; }
    Dollars=(Have-Stake)/100.f;
    S.Stake=Stake; S.Mine=true; S.Win=0;
    const int Reels=S.Kind?3:5;
    const int Stops=S.Kind?Slots::Bells::Stops:Slots::Lights::Stops;
    int Target[5];
    for(int i=0;i<Reels;i++) Target[i]=int(Slots::Mix(S.Rng)%Stops);
    int Units=0;
    S.NWins=0;S.Flash=0;S.Dirty=true;
    if(S.Kind){
        Units=Slots::Bells::Evaluate(Target).Units;
        if(Units)S.Wins[S.NWins++]=0;
    }else{
        auto R=Slots::Lights::Evaluate(Target);Units=R.Units;
        for(int n=0;n<Slots::Lights::Lines;n++)if(R.LineWin[n])S.Wins[S.NWins++]=n;
        if(Slots::Lights::ScatterPay[R.Scatters])S.Wins[S.NWins++]=9;
    }
    S.Win=Units*LineCents;
    for(int i=0;i<Reels;i++){
        S.From[i]=float(S.Stop[i]);
        S.To[i]=float(Target[i]+Stops);
        if(S.To[i]-S.From[i]<12)S.To[i]+=Stops;
        S.Stop[i]=Target[i];
    }
    S.Spin=1.f;
    Call=FString::Printf(TEXT("%s   /   $%.2f spinning"),Title(Machine),Stake/100.f);
    return true;
}
Pulse Tick(float Dt,int PlayerAt){
    Pulse Out;
    if(!Built) return Out;
    for(int i=0;i<Machines;i++){
        auto& S=Bank[i];
        if(S.Spin>0){
            S.Dirty=true;
            S.Spin=FMath::Max(0.f,S.Spin-Dt/2.1f);
            if(S.Spin==0.f){
                if(S.Mine){
                    Out.PlayerDone=true; Out.WinCents=S.Win; Out.StakeCents=S.Stake;
                    S.Mine=false;
                }else S.Wallet+=S.Win/100.f;
                S.Cool=S.Win?1.6f:2.8f+0.2f*i;
            }
        }else if(i!=PlayerAt){
            S.Cool-=Dt;
            if(S.Cool<=0.f){
                const int Line=S.Wallet>80.f?200:100;
                const int Stake=Line*(S.Kind?1:9);
                if(S.Wallet*100.f<Stake) S.Wallet+=250.f;
                FString Ignored;
                if(Spin(i,S.Wallet,Line,Ignored)) S.Mine=false;
            }
        }
        if(S.Spin<=0)S.Flash+=Dt;
        Paint(S);
        if(S.Lamp.IsValid()) S.Lamp->SetIntensity(S.Spin>0?180.f:(S.Win>0 && S.Flash<1.6f?280.f+120.f*FMath::Sin(S.Flash*14.f):110.f));
        if(S.Body.IsValid()){
            // Propagating even an unchanged flag dirties every attached mesh in UE.
            const bool ShowPatron=i!=PlayerAt;
            if(S.Body->GetVisibleFlag()!=ShowPatron) S.Body->SetVisibility(ShowPatron,true);
            const float Lean=S.Spin>0?5.f:FMath::Sin(Age*1.3f+i)*1.4f;
            S.Body->SetRelativeRotation(FRotator(Lean, 180+FMath::Sin(Age*.7f+i)*6.f, 0));
        }
    }
    Age+=Dt;
    // Separate destinations for watching the pit, talking, visiting the bar and following reels.
    struct Stop { double X,Y,Yaw; };
    static const Stop Places[]={{-142,174,-24},{-67,170,0},{74,173,0},{145,178,25},
        {-179,221,-90},{179,221,90},{-125,290,180},{-43,314,180},{45,313,180},{130,290,180},
        {-36,235,90},{36,235,-90}};
    struct Guest { int Goal; FVector Pos; double Wait,Yaw,Distance=0,Weight=0,Blocked=0; };
    static Guest Guests[]={{4,{-179,221,0},1.3,-90},{8,{45,313,0},4.6,180},{3,{145,178,0},.5,25}};
    static FRandomStream Plans(FPlatformTime::Cycles());
    for(int i=0;i<3;i++)if(Walker[i].IsValid()){
        auto& G=Guests[i];
        if(G.Wait>0 && (G.Wait-=Dt)<=0){
            int Next=-1;
            for(int attempt=0;attempt<24;attempt++){
                int k=Plans.RandRange(0,11);
                if(attempt==0)for(auto& Other:Guests)if(&Other!=&G && Other.Goal>=10)k=21-Other.Goal;
                if(k==G.Goal)continue;
                bool Free=true;for(auto& Other:Guests)if(&Other!=&G && Other.Goal==k)Free=false;
                if(Free){Next=k;break;}
            }
            if(Next>=0)G.Goal=Next;else G.Wait=1;
        }
        const auto& Goal=Places[G.Goal];
        const FVector Delta=FVector(Goal.X,Goal.Y,0)-G.Pos;
        if(Delta.Size()<2 && G.Wait<=0)G.Wait=Plans.FRandRange(3.f,9.f)+(G.Goal>=6?3:0);
        FVector Dir=Delta.GetSafeNormal();
        for(auto& Other:Guests)if(&G!=&Other){
            const FVector Gap=Other.Pos-G.Pos;
            if(Gap.Size()<92 && (Gap|Dir)>0){
                const FVector Side(-Dir.Y,Dir.X,0);
                Dir=(Dir+Side*((Gap|Side)>0?-1.:1.)*(92-Gap.Size())*.046).GetSafeNormal();
            }
        }
        const double Wanted=G.Wait>0?Goal.Yaw+6*sin(Age*.86+i):Dir.Rotation().Yaw+90;
        const double Turn=FMath::FindDeltaAngleDegrees(G.Yaw,Wanted);
        G.Yaw+=FMath::Clamp(Turn,-180.*Dt,180.*Dt);
        double Step=0;
        if(G.Wait<=0 && FMath::Abs(Turn)<48){
            FVector To=G.Pos+Dir*FMath::Min(Delta.Size(),(59.+i*9)*Dt);
            To.X=FMath::Clamp(To.X,-179.,179.);To.Y=FMath::Clamp(To.Y,170.,314.);
            if(To.Y>257)To.X=FMath::Clamp(To.X,-153.,153.);
            bool Clear=true;for(auto& Other:Guests)if(&Other!=&G && (Other.Pos-To).Size()<56)Clear=false;
            if(Clear){Step=(To-G.Pos).Size();G.Pos=To;G.Distance+=Step;}
        }
        if(G.Wait>0||Step>.01)G.Blocked=0;else if((G.Blocked+=Dt)>1.6){G.Wait=.35;G.Blocked=0;}
        G.Weight+=(double(Step>0)-G.Weight)*(1-exp(-12*Dt));
        const double Phase=G.Distance*PI/46.,Swing=sin(Phase)*G.Weight;
        Walker[i]->SetRelativeLocationAndRotation(G.Pos+FVector(0,0,-90+.88*(1-cos(2*Phase))*G.Weight),FRotator(0,G.Yaw,0));
        const double Gesture=G.Wait>0&&G.Goal>=10?26*(1+sin(3*Age+i)):0;
        for(int j=0;j<2;j++){
            if(Arms[i][j].IsValid())Arms[i][j]->SetRelativeRotation(FRotator(0,0,(j?-17.:17.)*Swing-(j?Gesture:0)));
            if(Legs[i][j].IsValid())Legs[i][j]->SetRelativeRotation(FRotator(0,0,(j?15.:-15.)*Swing));
        }
    }
    return Out;
}
}
