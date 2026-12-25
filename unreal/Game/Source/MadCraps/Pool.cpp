#include "Pool.h"
#include "PoolAI.h"
#include "LoungeMesh.h"
#include "SportsBar.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
namespace Pool {
using namespace PoolSim;
// Centre of the playing surface in world cm. Floor is Z=-90, so the cloth is 80 cm up (regulation 29.25-31 in).
// Long axis runs along X. About 1.4 m of cue room all round, clear of the golf bay on the Y=-472 wall.
static const FVector Centre(-110,-1390,-10);

static Match M; static Thinker Brain;
static AActor* Owner=nullptr;
static UProceduralMeshComponent* Balls[16]; static FQuat Spin[16];
static UProceduralMeshComponent *Cue=nullptr,*GuideA=nullptr,*GuideB=nullptr,*Ghost=nullptr;
static bool bBuilt=false,bActive=false,bLocal=false,bRolling=false,bCharging=false,bOverhead=false,bPlanned=false,bStarted=false;
static double Aim=0,Power=0,Follow=0,SideSpin=0,Acc=0,ThinkTime=0,Stroke=-1,StrokeSpeed=0,Clock=0;
static unsigned Seed=1;

static bool Bot(){return !bLocal && M.Turn==1;}
static FVector W(Vec p,double z){return Centre+FVector(p.X,p.Y,z);}
static const TCHAR* Who(int p){return bLocal?(p?TEXT("PLAYER 2"):TEXT("PLAYER 1")):(p?TEXT("RICO"):TEXT("YOU"));}

static UTexture2D* Texture(int Wd,int Ht,TFunctionRef<FColor(int,int)> Pixel){
    UTexture2D* T=UTexture2D::CreateTransient(Wd,Ht,PF_B8G8R8A8);
    FColor* D=static_cast<FColor*>(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
    for(int y=0;y<Ht;y++) for(int x=0;x<Wd;x++) D[y*Wd+x]=Pixel(x,y);
    T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); return T;
}
static UMaterialInterface* Surface(UTexture2D* Tex,FLinearColor Tint,float Rough,float Spec=.5f){
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_PoolSurface.M_PoolSurface"));
    if(!Base) return nullptr;
    auto* D=UMaterialInstanceDynamic::Create(Base,Owner);
    if(Tex) D->SetTextureParameterValue(TEXT("Texture"),Tex);
    D->SetVectorParameterValue(TEXT("Tint"),Tint);
    D->SetScalarParameterValue(TEXT("Roughness"),Rough); D->SetScalarParameterValue(TEXT("Specular"),Spec);
    return D;
}
static UMaterialInterface* Scan(const TCHAR* Name){
    return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Table/%s.%s"),Name,Name));
}
// Flat quad facing N. UVs are planar in cm/Scale, so grain and weave keep their real size.
static void Quad(Lounge::Surface& S,FVector A,FVector B,FVector C,FVector D,FVector N,double Scale=100){
    // Unreal front faces wind so that (C-A)^(B-A) points at the viewer.
    if((((C-A)^(B-A))|N)<0){ Swap(A,B); Swap(C,D); }
    const FVector Normal=((C-A)^(B-A)).GetSafeNormal(); const int Base=S.Points.Num();
    for(const FVector& P:{A,B,C,D}){
        S.Points.Add(P); S.Normals.Add(Normal); S.Tangents.Emplace(FVector::ForwardVector,false);
        S.UV.Add(FMath::Abs(Normal.Z)>.5?FVector2D(P.X,P.Y)/Scale:FMath::Abs(Normal.Y)>.5?FVector2D(P.X,P.Z)/Scale:FVector2D(P.Y,P.Z)/Scale);
    }
    S.Tri.Append({Base,Base+1,Base+2,Base+2,Base+1,Base+3});
}
static double HoleDist(double x,double y,int h){ return FMath::Sqrt(FMath::Square(x-Holes()[h].C.X)+FMath::Square(y-Holes()[h].C.Y)); }
// A flat sheet over [x0,x1]x[y0,y1] with the six pocket mouths cut out of it.
static void Sheet(Lounge::Surface& S,double x0,double x1,double y0,double y1,double z,double Cut,double Scale){
    const int nx=FMath::CeilToInt((x1-x0)/1.1), ny=FMath::CeilToInt((y1-y0)/1.1);
    for(int i=0;i<nx;i++) for(int j=0;j<ny;j++){
        const double a=x0+(x1-x0)*i/nx,b=x0+(x1-x0)*(i+1)/nx,c=y0+(y1-y0)*j/ny,d=y0+(y1-y0)*(j+1)/ny;
        FVector P[4]={{a,c,z},{b,c,z},{a,d,z},{b,d,z}};
        int Inside=0;
        for(auto& V:P) for(int h=0;h<6;h++){
            const double R0=Holes()[h].Radius+Cut, Dist=HoleDist(V.X,V.Y,h);
            if(Dist<R0 && Dist>1e-3){ // pull the corner out onto the circle so the mouth is round
                V.X=Holes()[h].C.X+(V.X-Holes()[h].C.X)*R0/Dist; V.Y=Holes()[h].C.Y+(V.Y-Holes()[h].C.Y)*R0/Dist; ++Inside; }
        }
        if(Inside<4) Quad(S,P[0],P[1],P[2],P[3],FVector::UpVector,Scale);
    }
}
static void BuildTable(){
    Lounge::Surface Bed,Rail,Wood,Dark,Brass,Ivory;
    const double CL=HalfL+CushionW, CW=HalfW+CushionW, OL=CL+RailW, OW=CW+RailW, Top=4.4;
    Sheet(Bed,-CL,CL,-CW,CW,0,0,40);
    // Cushions follow the physics noses and facings exactly.
    const auto& Seg=Cushions();
    for(int i=0;i<Seg.size();i+=3){
        const FVector A(Seg[i].A.X,Seg[i].A.Y,0),B(Seg[i].B.X,Seg[i].B.Y,0);
        const FVector A2(Seg[i+1].B.X,Seg[i+1].B.Y,0),B2(Seg[i+2].B.X,Seg[i+2].B.Y,0);
        const FVector In=(A+B-A2-B2).GetSafeNormal(), Z=FVector::UpVector;
        Quad(Bed,A+Z*3.6,B+Z*3.6,A2+Z*Top,B2+Z*Top,Z,40);                    // top
        Quad(Bed,A-In*1.6+Z*.6,B-In*1.6+Z*.6,A+Z*3.6,B+Z*3.6,In-Z,40);       // undercut face
        Quad(Bed,A-In*1.6,B-In*1.6,A-In*1.6+Z*.6,B-In*1.6+Z*.6,In,40);
        Quad(Bed,A-In*1.6,A2,A+Z*3.6,A2+Z*Top,(A-B).GetSafeNormal()*-1,40);  // facings
        Quad(Bed,B-In*1.6,B2,B+Z*3.6,B2+Z*Top,(B-A).GetSafeNormal()*-1,40);
    }
    // Walnut cap rails, pocket mouths cut through, then the apron down to the legs.
    Sheet(Rail,-OL,OL,CW,OW,Top,1.3,100); Sheet(Rail,-OL,OL,-OW,-CW,Top,1.3,100);
    Sheet(Rail,CL,OL,-CW,CW,Top,1.3,100); Sheet(Rail,-OL,-CL,-CW,CW,Top,1.3,100);
    for(int s:{-1,1}){
        Quad(Wood,{-OL,s*OW,-22},{OL,s*OW,-22},{-OL,s*OW,Top},{OL,s*OW,Top},{0,double(s),0});
        Quad(Wood,{s*OL,-OW,-22},{s*OL,OW,-22},{s*OL,-OW,Top},{s*OL,OW,Top},{double(s),0,0});
        Brass.Pad({0,s*(OW+.3),1.5},{OL+.4,.5,.7},0,0,.2); Brass.Pad({s*(OL+.3),0,1.5},{.5,OW+.4,.7},0,0,.2);
        Brass.Pad({0,s*(OW+.3),-20},{OL+.4,.5,.9},0,0,.2); Brass.Pad({s*(OL+.3),0,-20},{.5,OW+.4,.9},0,0,.2);
        // Sight diamonds at the eighths of the long rail and quarters of the short.
        for(int k:{-3,-2,-1,1,2,3}) Ivory.Pad({k*HalfL/4,s*(CW+RailW*.55),Top+.05},{.85,.85,.12},0,0,1);
        for(int k:{-1,0,1}) Ivory.Pad({s*(CL+RailW*.55),k*HalfW/2,Top+.05},{.85,.85,.12},0,0,1);
    }
    // Underside, so the cabinet reads as solid from low down.
    Quad(Wood,{-OL,-OW,-22},{OL,-OW,-22},{-OL,OW,-22},{OL,OW,-22},{0,0,-1});
    for(int h=0;h<6;h++){
        const FVector C(Holes()[h].C.X,Holes()[h].C.Y,0); const double R0=Holes()[h].Radius;
        for(int k=0;k<28;k++){
            const double a=2*PI*k/28,b=2*PI*(k+1)/28;
            const FVector U(cos(a),sin(a),0),V(cos(b),sin(b),0);
            Quad(Dark,C+U*(R0+.2)+FVector(0,0,-10),C+V*(R0+.2)+FVector(0,0,-10),C+U*(R0+.2),C+V*(R0+.2),-U);
            Quad(Dark,C+FVector(0,0,-9),C+FVector(0,0,-9),C+U*R0+FVector(0,0,-9),C+V*R0+FVector(0,0,-9),{0,0,1});
        }
        // Leather-lined lip on the rail side of each mouth.
        const bool Side=h%3==1;
        const double From=Side?(h<3?PI:0.):FMath::Atan2(double(C.Y),double(C.X))-PI*.62, Span=Side?PI:PI*1.24;
        Dark.Grid(30,8,[&](double u,double v){ const double a=From+Span*u, r=R0+1.3+1.05*cos(2*PI*v);
            return C+FVector(r*cos(a),r*sin(a),Top+.2+.8*sin(2*PI*v)); });
    }
    for(int i:{-1,1}) for(int j:{-1,1}){
        const FVector P(i*(OL-15),j*(OW-13),-80);
        Wood.Turn(P,{{.01,0},{5.6,0},{6.4,2},{4.6,8},{6.2,26},{8.6,46},{7.4,52},{9,58},{.01,58}},32);
        Brass.Turn(P,{{.01,0},{5.8,0},{6.7,2.2},{6,3.4},{.01,3.4}},24);
    }
    // Weave: fine two-way thread noise in worsted tournament green.
    FRandomStream Fibre(771);
    UTexture2D* Weave=Texture(512,512,[&](int x,int y){
        const int V=232+((x%3==0)?9:0)-((y%3==0)?9:0)+Fibre.RandRange(-20,20);
        const uint8 B=uint8(FMath::Clamp(V,0,255)); return FColor(B,B,B); });
    UMaterialInterface* Cloth=Surface(Weave,FLinearColor(.012,.2,.105),.93f,.12f);
    UMaterialInterface* Walnut=Scan(TEXT("M_Walnut"));
    Bed.Attach(Owner,Centre,Cloth);
    Rail.Attach(Owner,Centre,Walnut); Wood.Attach(Owner,Centre,Walnut);
    Dark.Attach(Owner,Centre,Scan(TEXT("M_Gunmetal")));
    Brass.Attach(Owner,Centre,Scan(TEXT("M_AgedBrass")));
    Ivory.Attach(Owner,Centre,Surface(nullptr,FLinearColor(.8,.75,.6),.3f));
}
// Equirectangular ball print: white number discs on opposite sides, stripes as an equatorial band.
static UTexture2D* BallPrint(int n){
    static const FColor Colour[8]={{236,232,214},{236,180,14},{16,52,150},{190,22,26},{78,30,120},{224,92,14},{10,110,58},{118,20,34}};
    static const uint8 Glyph[10][7]={{14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},
        {31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12}};
    const FColor Ivory(238,233,214),Ink(14,14,16),Body=n==0?Ivory:n==8?FColor(14,14,16):Colour[n>8?n-8:n];
    FString Text=FString::FromInt(n);
    return Texture(512,256,[&](int x,int y)->FColor{
        const double Lon=(x+.5)/512*2*PI, Lat=((y+.5)/256-.5)*PI;
        FColor C=(n>8 && FMath::Abs(Lat)>.6)?Ivory:Body;
        if(!n){ // cue ball: six red spots so spin can be read
            const FVector D(cos(Lat)*cos(Lon),cos(Lat)*sin(Lon),sin(Lat));
            if(D.GetAbsMax()>.992) C=FColor(170,30,30);
            return C;
        }
        for(double At:{PI*.5,PI*1.5}){
            const double du=FMath::UnwindRadians(Lon-At)*cos(Lat), dv=Lat;
            if(du*du+dv*dv>.43*.43) continue;
            C=Ivory;
            const double Cell=.064, Wide=Text.Len()*6-1;
            const int gx=FMath::FloorToInt(du/Cell+Wide*.5), gy=FMath::FloorToInt(dv/Cell+3.5);
            if(gx>=0&&gx<Wide&&gy>=0&&gy<7&&gx%6<5 && (Glyph[Text[gx/6]-'0'][gy]&(16>>(gx%6)))) C=Ink;
        }
        return C;
    });
}
static UProceduralMeshComponent* Mesh(Lounge::Surface& S,UMaterialInterface* Mat){
    auto* C=NewObject<UProceduralMeshComponent>(Owner);
    C->SetupAttachment(Owner->GetRootComponent()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false);
    C->CreateMeshSection(0,S.Points,S.Tri,S.Normals,S.UV,TArray<FColor>(),S.Tangents,false);
    C->SetMaterial(0,Mat); C->RegisterComponent(); return C;
}
static void NewGame(bool Local){
    bLocal=Local; M.New(++Seed,0); bRolling=bCharging=bPlanned=false; Aim=0; Power=Follow=SideSpin=0; Stroke=-1; bStarted=true;
    for(auto& Q:Spin) Q=FQuat(FVector(1,0,0),PI*.5)*FQuat(FVector(0,0,1),FMath::FRandRange(-.5f,.5f));
}
void Build(AActor* Root){
    if(bBuilt||!Root) return; bBuilt=true; Owner=Root;
    BuildTable();
    for(int n=0;n<16;n++){
        Lounge::Surface S;
        S.Grid(48,32,[](double u,double v){const double a=2*PI*u,t=(v-.5)*PI; return FVector(R*cos(t)*cos(a),R*cos(t)*sin(a),R*sin(t));});
        for(int i=0;i<S.Points.Num();i++){ S.Normals[i]=S.Points[i].GetSafeNormal(); S.UV[i].Y=1-S.UV[i].Y; }
        Balls[n]=Mesh(S,Surface(BallPrint(n),FLinearColor::White,.09f,.6f));
    }
    {   // 57 in cue: tip on the local origin, butt toward -X.
        Lounge::Surface Shaft,Butt,Tip;
        auto Along=[](Lounge::Surface& S){ for(auto& V:S.Points)V=FVector(V.Z,V.X,V.Y); for(auto& N:S.Normals)N=FVector(N.Z,N.X,N.Y); };
        Shaft.Turn(FVector::ZeroVector,{{.85,-95},{.64,-2},{.01,-2}},20);
        Butt.Turn(FVector::ZeroVector,{{.01,-145},{1.5,-145},{1.55,-138},{1.12,-95},{.01,-95}},20);
        Tip.Turn(FVector::ZeroVector,{{.01,-2},{.65,-2},{.65,-.6},{.45,-.1},{.01,0}},20);
        Along(Shaft); Along(Butt); Along(Tip);
        Cue=Mesh(Shaft,Surface(nullptr,FLinearColor(.62,.4,.19),.22f));
        Cue->CreateMeshSection(1,Butt.Points,Butt.Tri,Butt.Normals,Butt.UV,TArray<FColor>(),Butt.Tangents,false); Cue->SetMaterial(1,Scan(TEXT("M_Walnut")));
        Cue->CreateMeshSection(2,Tip.Points,Tip.Tri,Tip.Normals,Tip.UV,TArray<FColor>(),Tip.Tangents,false); Cue->SetMaterial(2,Surface(nullptr,FLinearColor(.02,.16,.55),.8f));
    }
    {   // Aim guides are unit-length strips, scaled along X each frame.
        auto Strip=[](){ Lounge::Surface S; Quad(S,{0,-.18,0},{1,-.18,0},{0,.18,0},{1,.18,0},FVector::UpVector); return Mesh(S,Surface(nullptr,FLinearColor(.85,.85,.8),.9f)); };
        GuideA=Strip(); GuideB=Strip();
        Lounge::Surface S; S.Ring(FVector::ZeroVector,R,.16); Ghost=Mesh(S,Surface(nullptr,FLinearColor(.9,.9,.85),.9f));
    }
    // Two soft lamps high enough to leave the screens' sight line alone.
    for(int s:{-1,1}){
        auto* L=NewObject<UPointLightComponent>(Owner); L->SetupAttachment(Owner->GetRootComponent());
        L->SetRelativeLocation(Centre+FVector(s*55,0,190)); L->SetLightColor(FLinearColor(1,.92,.8)); L->SetIntensity(520); L->SetAttenuationRadius(330);
        L->SetCastShadows(true); L->SetSourceRadius(12); L->RegisterComponent();
    }
    NewGame(false); bStarted=false;
    for(int n=0;n<16;n++){ Balls[n]->SetRelativeLocationAndRotation(W(M.W.B[n].P,R),Spin[n]); }
    Cue->SetVisibility(false); GuideA->SetVisibility(false); GuideB->SetVisibility(false); Ghost->SetVisibility(false);
}
bool Active(){return bActive;}
void Enter(){ if(!bBuilt) return; bActive=true; bCharging=false; if(!bStarted) NewGame(false); }
bool Near(const FVector& P){ return FMath::Abs(P.X-Centre.X)<210 && FMath::Abs(P.Y-Centre.Y)<165; }
static void Leave(){ bActive=false; bCharging=false; Cue->SetVisibility(false); GuideA->SetVisibility(false); GuideB->SetVisibility(false); Ghost->SetVisibility(false); }

static void Guides(bool Show){
    GuideA->SetVisibility(Show); Ghost->SetVisibility(Show); GuideB->SetVisibility(false);
    if(!Show) return;
    const Vec c=M.W.B[0].P,d{cos(Aim),sin(Aim)};
    double Best=400; int Hit=0;
    for(int n=1;n<16;n++){
        if(M.W.B[n].Down) continue;
        const Vec to=M.W.B[n].P-c; const double along=Dot(to,d), off=Dot(to,to)-along*along;
        if(along<=0||off>=4*R*R) continue;
        const double at=along-FMath::Sqrt(4*R*R-off); if(at<Best){Best=at;Hit=n;}
    }
    for(int k=0;k<2;k++){ const double p=k?c.Y:c.X, v=k?d.Y:d.X, lim=(k?HalfW:HalfL)-R;
        if(FMath::Abs(v)>1e-6){ const double at=((v>0?lim:-lim)-p)/v; if(at<Best){Best=FMath::Max(0.,at);Hit=0;} } }
    const Vec g=c+d*Best;
    auto Line=[](UProceduralMeshComponent* C,Vec From,Vec To){
        const Vec v=To-From; C->SetRelativeLocationAndRotation(W(From,.25),FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(v.Y,v.X)),0));
        C->SetRelativeScale3D(FVector(FMath::Max(.01,Len(v)),1,1)); };
    Line(GuideA,c+d*R,g); Ghost->SetRelativeLocation(W(g,.3));
    if(Hit){ const Vec o=M.W.B[Hit].P, u=Unit(o-g); GuideB->SetVisibility(true); Line(GuideB,o,o+u*22); }
}
static void Fire(double Speed){ Stroke=0; StrokeSpeed=Speed; bCharging=false; }

bool Run(Io& In){
    if(!bBuilt) return false;
    static const bool Review=FParse::Param(FCommandLine::Get(),TEXT("PoolReview"));
    if(Review){
        Clock+=In.Dt;
        static int Step=0;
        auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);};
        auto At=[&](double T){ if(Clock>=T && Clock-In.Dt<T){++Step;return true;} return false; };
        if(At(1.)){ SportsBar::Toggle(); }
        if(At(5.)) Shot(TEXT("PoolRoom.png"));
        if(At(6.)){ Enter(); NewGame(false); }
        if(At(9.)) Shot(TEXT("PoolAim.png"));
        if(At(9.5)) bOverhead=true;
        if(At(11.)) Shot(TEXT("PoolTop.png"));
        if(At(11.5)){ bOverhead=false; Power=1; Fire(820); }
        if(At(12.4)) Shot(TEXT("PoolBreak.png"));
        if(At(20.)){ bOverhead=true; }
        if(At(22.)) Shot(TEXT("PoolAfter.png"));
        if(At(24.)) FPlatformMisc::RequestExit(false);
    }
    if(!bActive) return false;
    auto* PC=In.PC;
    auto Press=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    auto Down=[PC](FKey K){return PC->IsInputKeyDown(K);};
    if(Press(EKeys::Q)||Press(EKeys::Escape)){ Leave(); return true; }
    if(Press(EKeys::One)) NewGame(false);
    if(Press(EKeys::Two)) NewGame(true);
    if(Press(EKeys::V)) bOverhead=!bOverhead;
    PC->bShowMouseCursor=true;

    const bool Ready=!bRolling && Stroke<0 && M.Winner<0;
    if(Ready && Bot()){
        if(!bPlanned){ Brain.Plan(M); bPlanned=true; ThinkTime=0; }
        ThinkTime+=In.Dt;
        const bool Done=Brain.Think(M,3);
        if(Done && ThinkTime>1.2){
            const PoolSim::Shot& S=Brain.Best;
            if(S.Place){ M.W.B[0]=Ball{}; M.W.B[0].P=S.Cue; }
            Aim=S.Angle+FMath::FRandRange(-.005f,.005f); Follow=SideSpin=0; Fire(S.Speed); bPlanned=false;
        }
    }else if(Ready){
        const double Turn=(Down(EKeys::LeftShift)?.06:.8)*In.Dt;
        if(Down(EKeys::Right)) Aim+=Turn;
        if(Down(EKeys::Left)) Aim-=Turn;
        if(Press(EKeys::LeftMouseButton)){
            FVector O,D;
            if(PC->DeprojectMousePositionToWorld(O,D) && D.Z<-1e-3){
                const FVector P=O+D*((Centre.Z+R-O.Z)/D.Z)-Centre; const Vec c=M.W.B[0].P;
                if(FMath::Abs(P.X)<HalfL+15 && FMath::Abs(P.Y)<HalfW+15) Aim=FMath::Atan2(P.Y-c.Y,P.X-c.X);
            }
        }
        if(M.InHand){
            // Move relative to the view; on the break the ball stays behind the head string.
            const FRotator View(0,In.Camera->GetActorRotation().Yaw,0);
            const FVector Local((Down(EKeys::W)?1:0)-(Down(EKeys::S)?1:0),(Down(EKeys::D)?1:0)-(Down(EKeys::A)?1:0),0);
            FVector Way=View.RotateVector(Local)*40*In.Dt;
            if(bOverhead) Way=FVector(-Local.Y,Local.X,0)*40*In.Dt;
            Vec p=M.W.B[0].P+Vec{Way.X,Way.Y};
            p.X=FMath::Clamp(p.X,-HalfL+R,M.Break?HeadString:HalfL-R); p.Y=FMath::Clamp(p.Y,-HalfW+R,HalfW-R);
            if(M.W.Free(p)) M.W.B[0].P=p;
        }else{
            const double Tip=.6*In.Dt;
            Follow=FMath::Clamp(Follow+Tip*((Down(EKeys::W)?1:0)-(Down(EKeys::S)?1:0)),-.5,.5);
            SideSpin=FMath::Clamp(SideSpin+Tip*((Down(EKeys::D)?1:0)-(Down(EKeys::A)?1:0)),-.5,.5);
            if(Press(EKeys::X)) Follow=SideSpin=0;
        }
        // Hold Space: power climbs and falls; release to strike.
        if(Press(EKeys::SpaceBar)){ bCharging=true; ThinkTime=0; }
        if(bCharging){
            ThinkTime+=In.Dt;
            Power=1-FMath::Abs(1-FMath::Fmod(ThinkTime*.8,2.));
            if(!Down(EKeys::SpaceBar)) Fire(25+Power*Power*850);
        }
    }else if(M.Winner>=0 && Press(EKeys::SpaceBar)) NewGame(bLocal);

    if(Stroke>=0){
        Stroke+=In.Dt/.16;
        if(Stroke>=1){
            M.W.Strike(Aim,StrokeSpeed,Follow,SideSpin); Stroke=-1; bRolling=true; Acc=0;
            if(In.Sound) In.Sound(TEXT("knock"),FMath::Clamp(StrokeSpeed/500.,.25,1.));
        }
    }
    if(bRolling){
        Acc+=In.Dt;
        const double dt=1./600;
        while(Acc>=dt){
            Acc-=dt; M.W.Step(dt);
            for(int n=0;n<16;n++){
                const Ball& B=M.W.B[n]; const FVector Av(B.Wx,B.Wy,B.Wz); const double A=Av.Size();
                if(!B.Down && A>1e-3) Spin[n]=(FQuat(Av/A,A*dt)*Spin[n]).GetNormalized();
            }
        }
        Events& E=M.W.E;
        static double Quiet=0; Quiet-=In.Dt;
        if(In.Sound){
            if(E.Drop>0) In.Sound(TEXT("fold_toss"),.9f);
            else if(E.Click>15 && Quiet<=0){ In.Sound(TEXT("chips_stack"),FMath::Clamp(E.Click/500.,.12,.8)); Quiet=.18; }
        }
        E.Click=E.Thud=E.Drop=0;
        if(!M.W.Moving()){ M.W.Rest(); M.Resolve(); bRolling=false; bPlanned=false; Power=Follow=SideSpin=0; }
    }
    for(int n=0;n<16;n++){
        const Ball& B=M.W.B[n];
        Balls[n]->SetVisibility(!B.Down);
        Balls[n]->SetRelativeLocationAndRotation(W(B.P,R),Spin[n]);
    }
    const Vec c=M.W.B[0].P; const FVector Dir(cos(Aim),sin(Aim),0);
    const bool Aiming=!bRolling && M.Winner<0;
    Cue->SetVisibility(Aiming);
    if(Aiming){
        const double Pull=Stroke>=0?(1-Stroke)*(4+Power*20):bCharging?2+Power*20:2;
        const FRotator Rot(-6,FMath::RadiansToDegrees(Aim),0);
        const FVector Right(-Dir.Y,Dir.X,0);
        Cue->SetRelativeLocationAndRotation(W(c,R+Follow*R)+Right*SideSpin*R-Rot.Vector()*(R+Pull),Rot);
    }
    Guides(Aiming && Stroke<0 && !Bot());

    FVector Eye,At; float Fov;
    if(bOverhead){ Eye=Centre+FVector(0,-1,262); At=Centre; Fov=56; }
    else if(bRolling||M.Winner>=0){ Eye=Centre+FVector(-20,-175,135); At=Centre+FVector(0,5,-5); Fov=64; }
    else{
        const FVector B=W(c,R);
        Eye=B-Dir*92+FVector(0,0,52); At=B+Dir*62; Fov=66;
    }
    const float Alpha=1-FMath::Exp(-7*In.Dt);
    const FRotator Look=bOverhead?FRotator(-89.8,90,0):(At-Eye).Rotation();
    In.Camera->SetActorLocationAndRotation(FMath::Lerp(In.Camera->GetActorLocation(),Eye,double(Alpha)),
        FQuat::Slerp(In.Camera->GetActorQuat(),Look.Quaternion(),Alpha));
    auto* Lens=In.Camera->GetCameraComponent();
    Lens->SetFieldOfView(FMath::Lerp(Lens->FieldOfView,Fov,Alpha));
    return true;
}
void Draw(AHUD* Hud,UCanvas* Canvas){
    const float Wd=Canvas->SizeX,Ht=Canvas->SizeY,K=FMath::Min(Wd/1440.f,Ht/810.f);
    const FLinearColor Cream(.96,.89,.73),Gold(1,.65,.22),Mint(.22,1,.66),Back(.004,.008,.012,.8);
    auto Box=[&](const FString& T,float X,float Y,float Width,FLinearColor C){
        float A,B; Hud->GetTextSize(T,A,B,nullptr,1.14f*K);
        Hud->DrawRect(Back,X-Width*K*.5f,Y-17*K,Width*K,34*K);
        Hud->DrawText(T,C,X-A*.5f,Y-B*.5f,nullptr,1.14f*K);
    };
    for(int p=0;p<2;p++){
        const TCHAR* G=M.Of[p]==Group::Open?TEXT("open table"):M.OnEight(p)?TEXT("on the 8"):M.Of[p]==Group::Solids?TEXT("solids"):TEXT("stripes");
        const FString Left=M.Of[p]==Group::Open||M.OnEight(p)?FString():FString::Printf(TEXT("  %d left"),M.Left(M.Of[p]));
        Box(FString::Printf(TEXT("%s%s   /   %s%s"),M.Turn==p&&M.Winner<0?TEXT("> "):TEXT(""),Who(p),G,*Left),p?Wd-180*K:180*K,34*K,330,M.Turn==p?Mint:Cream);
    }
    Box(UTF8_TO_TCHAR(M.Note),Wd*.5f,34*K,430,Gold);
    if(M.Winner>=0) Box(FString::Printf(TEXT("%s WIN%s   /   Space: rematch"),Who(M.Winner),!bLocal&&M.Winner==0?TEXT(""):TEXT("S")),Wd*.5f,80*K,430,Mint);
    else if(Bot()) Box(TEXT("Rico is lining it up"),Wd*.5f,80*K,330,Cream);
    else if(M.InHand) Box(M.Break?TEXT("Break: WASD places the cue ball behind the line"):TEXT("Ball in hand: WASD moves the cue ball"),Wd*.5f,80*K,520,Cream);
    if(!Bot() && M.Winner<0){
        const float X=Wd*.5f-150*K,Y=Ht-92*K;
        Hud->DrawRect(Back,X-6*K,Y-8*K,312*K,30*K);
        Hud->DrawRect(Gold,X,Y-2*K,300*K*(bCharging||Stroke>=0?Power:0),18*K);
        Box(FString::Printf(TEXT("tip: %s %d%%  /  %s %d%%"),Follow<0?TEXT("draw"):TEXT("follow"),int(FMath::Abs(Follow)*200+.5),SideSpin<0?TEXT("left"):TEXT("right"),int(FMath::Abs(SideSpin)*200+.5)),Wd-190*K,Ht-92*K,340,Cream);
    }
    Box(TEXT("Left/Right aim (Shift fine) or click  /  Hold Space for power  /  W,S follow-draw  /  A,D side  /  X centre  /  V view  /  1 vs Rico  /  2 players  /  Q leave"),Wd*.5f,Ht-30*K,1420,Cream);
}
}
