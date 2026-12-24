#include "People.h"
#include "Floor.h"
#include "Slots.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
namespace Floor {
static constexpr int Machines=8;
struct Cell { TWeakObjectPtr<UStaticMeshComponent> Plate; TWeakObjectPtr<UTextRenderComponent> Glyph; int Shown=-1; };
struct Seat {
    int Kind=0;
    int Stop[5]{};
    float From[5]{}, To[5]{}, Spin=0, Cool=1;
    int Win=0, Stake=0;
    bool Mine=false;
    float Wallet=0;
    uint64_t Rng=1;
    FVector At=FVector::ZeroVector;
    Cell Grid[5][3],Top[5][3];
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
static FLinearColor InkOf(int Sym){
    static const FLinearColor C[]={
        FLinearColor(1,.78,.22),FLinearColor(.86,.08,.08),FLinearColor(.92,.9,.84),FLinearColor(.98,.72,.12),
        FLinearColor(.55,.18,.72),FLinearColor(1,.42,.05),FLinearColor(.86,.9,.22),FLinearColor(.72,.04,.1),FLinearColor(.35,.85,1)
    };
    return C[FMath::Clamp(Sym,0,8)];
}
static const TCHAR* Letter(int Sym){
    static const TCHAR* L[]={TEXT("W"),TEXT("7"),TEXT("="),TEXT("B"),TEXT("P"),TEXT("O"),TEXT("L"),TEXT("C"),TEXT("*")};
    return L[FMath::Clamp(Sym,0,8)];
}
static void Show(Seat& S,int Reel,int Row,int Sym){
    auto& G=S.Grid[Reel][Row];
    if(G.Shown==Sym) return;
    G.Shown=Sym;
    if(G.Plate.IsValid()) if(auto* Mat=Cast<UMaterialInstanceDynamic>(G.Plate->GetMaterial(0)))
        Mat->SetVectorParameterValue(TEXT("Color"),InkOf(Sym));
    if(G.Glyph.IsValid()) G.Glyph->SetText(FText::FromString(Letter(Sym)));
    auto& Mirror=S.Top[Reel][Row];
    if(Mirror.Plate.IsValid())if(auto* Mat=Cast<UMaterialInstanceDynamic>(Mirror.Plate->GetMaterial(0)))Mat->SetVectorParameterValue(TEXT("Color"),InkOf(Sym));
    if(Mirror.Glyph.IsValid())Mirror.Glyph->SetText(FText::FromString(Letter(Sym)));
}
static int Symbol(const Seat& S,int Reel,float Stop,int Row){
    const int Base=FMath::FloorToInt(Stop);
    const int Stops=S.Kind?Slots::Bells::Stops:Slots::Lights::Stops;
    const int Index=(Base+Row-1+Stops)%Stops;
    return S.Kind?Slots::Bells::At(Reel,Index):Slots::Lights::At(Reel,Index);
}
int Count(){ return Machines; }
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
        for(int Reel=0;Reel<Reels;Reel++) Out+=FString::Printf(TEXT(" %s"),Letter(Symbol(S,Reel,S.Spin>0?FMath::Lerp(S.From[Reel],S.To[Reel],1.f-S.Spin*S.Spin):S.Stop[Reel],Row)));
        if(Row<2) Out+=TEXT("\n");
    }
    return Out;
}
static void Paint(Seat& S){
    const int Reels=S.Kind?3:5;

    for(int Reel=0;Reel<Reels;Reel++){
        const float T=FMath::Min(1.f,(1.f-S.Spin)/(.66f+.34f*Reel/(Reels-1)));
        const float U=T*(2.f-T);
        const float Stop=S.Spin>0?FMath::Lerp(S.From[Reel],S.To[Reel],U):float(S.Stop[Reel]);
        for(int Row=0;Row<3;Row++) Show(S,Reel,Row,Symbol(S,Reel,Stop,Row));
    }
}
void Build(AActor* T){
    if(!T || Built) return;
    Built=true;
    const FLinearColor Cabinet(.03,.02,.045), Brass(.72,.54,.22), Screen(.01,.012,.02);
    for(int i=0;i<Machines;i++){
        auto& S=Bank[i];
        S.Kind=i%2;
        S.Rng=0x51F000 + uint64_t(i+1)*0x9E3779B97F4A7C15ull;
        S.Wallet=380.f+70.f*i;
        S.Cool=0.8f+0.37f*i;
        const float X=(i-3.5f)*92.f;
        S.At=FVector(X,438,0);
        Box(T,S.At+FVector(0,0,8),{64,42,168},Cabinet);
        Box(T,S.At+FVector(0,-22,34),{54,3,40},Screen);
        Box(T,S.At+FVector(0,-23,58),{58,4,6},Brass);
        auto* Label=NewObject<UTextRenderComponent>(T);
        Label->SetupAttachment(T->GetRootComponent());
        Label->SetRelativeLocation(S.At+FVector(0,-24,62));
        Label->SetRelativeRotation(FRotator(0,-90,0));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetTextRenderColor(FColor(255,214,120));
        Label->SetWorldSize(3.4f);
        Label->SetText(FText::FromString(S.Kind?TEXT("RAIL BELLS"):TEXT("NUGGET LIGHTS")));
        Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Label->ComponentTags.Add(TEXT("SlotBank"));
        Label->RegisterComponent();
        const int Reels=S.Kind?3:5;
        const bool Topper=i==2||i==3||i==4||i==5;
        if(Topper){
            Box(T,S.At+FVector(0,-32,109),{80,6,50},Brass);
            Box(T,S.At+FVector(0,-36,109),{77,3,47},Screen);
        }
        for(int Reel=0;Reel<Reels;Reel++) for(int Row=0;Row<3;Row++){
            const FVector P=S.At+FVector((Reel-(Reels-1)/2.f)*8.6f,-24.2f,42.f-Row*9.2f);
            auto* Plate=Box(T,P,{7.6,1.2,8.2},InkOf(0));
            auto* Glyph=NewObject<UTextRenderComponent>(T);
            Glyph->SetupAttachment(T->GetRootComponent());
            Glyph->SetRelativeLocation(P+FVector(0,-1.1f,0));
            Glyph->SetRelativeRotation(FRotator(0,-90,0));
            Glyph->SetHorizontalAlignment(EHTA_Center);
            Glyph->SetVerticalAlignment(EVRTA_TextCenter);
            Glyph->SetTextRenderColor(FColor(12,8,10));
            Glyph->SetWorldSize(4.6f);
            Glyph->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Glyph->ComponentTags.Add(TEXT("SlotBank"));
            Glyph->RegisterComponent();
            S.Grid[Reel][Row]={Plate,Glyph,-1};
            if(Topper){
                const FVector Q=S.At+FVector((Reel-(Reels-1)*.5)*14,-38.5,123-Row*14);
                auto* Tile=Box(T,Q,{13,1.5,13},InkOf(0));
                auto* Mark=NewObject<UTextRenderComponent>(T);Mark->SetupAttachment(T->GetRootComponent());
                Mark->SetRelativeLocation(Q+FVector(0,-1.1,0));Mark->SetRelativeRotation(FRotator(0,-90,0));
                Mark->SetHorizontalAlignment(EHTA_Center);Mark->SetVerticalAlignment(EVRTA_TextCenter);
                Mark->SetTextRenderColor(FColor(14,9,12));Mark->SetWorldSize(10);Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Mark->RegisterComponent();S.Top[Reel][Row]={Tile,Mark,-1};
            }
        }
        auto* Lamp=NewObject<UPointLightComponent>(T);
        Lamp->SetupAttachment(T->GetRootComponent());
        Lamp->SetRelativeLocation(S.At+FVector(0,-30,36));
        Lamp->SetIntensity(0);
        Lamp->SetAttenuationRadius(90);
        Lamp->SetLightColor(FLinearColor(1,.72,.3));
        Lamp->SetCastShadows(false);
        Lamp->ComponentTags.Add(TEXT("SlotBank"));
        Lamp->RegisterComponent();
        S.Lamp=Lamp;
        if(i!=0){
            S.Body=People::Spawn(T,S.At+FVector(0,-55,-90),180,i);
        }
        for(int Reel=0;Reel<5;Reel++) S.Stop[Reel]=int(Slots::Mix(S.Rng)%(S.Kind?Slots::Bells::Stops:Slots::Lights::Stops));
        Paint(S);
    }
    for(int i=0;i<Machines;i++) if(i==0){
        for(int Reel=0;Reel<5;Reel++) Bank[0].Stop[Reel]=int(Slots::Mix(Bank[0].Rng)%Slots::Lights::Stops);
        Paint(Bank[0]);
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
    LineCents=FMath::Clamp(LineCents,100,1000);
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
    if(S.Kind) Units=Slots::Bells::Evaluate(Target).Units;
    else { auto R=Slots::Lights::Evaluate(Target); Units=R.Units; }
    S.Win=Units*LineCents;
    for(int i=0;i<Reels;i++){
        S.From[i]=float(S.Stop[i]);
        S.To[i]=float(Target[i]+Stops);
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
            S.Spin=FMath::Max(0.f,S.Spin-Dt/1.35f);
            if(S.Spin==0.f){
                if(S.Mine){
                    Out.PlayerDone=true; Out.WinCents=S.Win; Out.StakeCents=S.Stake;
                    S.Mine=false;
                }else S.Wallet+=S.Win/100.f;
                S.Cool=S.Win?1.6f:2.8f+0.2f*i;
            }
        }else if(i!=PlayerAt && i!=0){
            S.Cool-=Dt;
            if(S.Cool<=0.f){
                const int Line=S.Wallet>80.f?200:100;
                const int Stake=Line*(S.Kind?1:9);
                if(S.Wallet*100.f<Stake) S.Wallet+=250.f;
                FString Ignored;
                if(Spin(i,S.Wallet,Line,Ignored)) S.Mine=false;
            }
        }
        Paint(S);
        if(S.Lamp.IsValid()) S.Lamp->SetIntensity(S.Spin>0?400.f:(S.Win>S.Stake && S.Cool>1.f?1800.f:40.f));
        if(S.Body.IsValid()){
            S.Body->SetVisibility(i!=PlayerAt,true);
            const float Lean=S.Spin>0?5.f:FMath::Sin(Age*1.3f+i)*1.4f;
            S.Body->SetRelativeRotation(FRotator(Lean, 180+FMath::Sin(Age*.7f+i)*6.f, 0));
        }
    }
    Age+=Dt;
    for(int i=0;i<3;i++) if(Walker[i].IsValid()){
        // Stadium-shaped aisle between the history board, service ledges and columns.
        constexpr double R=48.,L=208.,Arc=PI*R,Loop=2*(L+Arc);
        const double Distance=Age*72.+i*Loop/3.;
        double u=FMath::Fmod(Distance,Loop);bool Back=u>=L+Arc;if(Back)u-=L+Arc;
        const double Angle=FMath::Max(0.,(u-L)/R),Sign=Back?-1.:1.;
        const double X=u<L?u-L*.5:L*.5+R*sin(Angle);
        double Phase=Distance*PI/46.;
        Walker[i]->SetRelativeLocationAndRotation(FVector(Sign*X,224-Sign*R*cos(Angle),-90+.95*(1-cos(2*Phase))),FRotator(0,90+FMath::RadiansToDegrees(Angle)+(Back?180:0),0));
        for(int j=0;j<2;j++)if(Arms[i][j].IsValid())Arms[i][j]->SetRelativeRotation(FRotator(0,0,(j?-17.:17.)*sin(Phase)));
        for(int j=0;j<2;j++)if(Legs[i][j].IsValid())Legs[i][j]->SetRelativeRotation(FRotator(0,0,(j?15.:-15.)*sin(Phase)));
    }
    return Out;
}
}
