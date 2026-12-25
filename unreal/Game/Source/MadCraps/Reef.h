#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"

// The sports-bar marine tank. Vertex-painted meshes; fish bend as they swim. Local units: cm.
// Viewer is on -Y. Interior: X +-150, Y -18..13, Z -62 (sand) .. 66 (surface).
namespace Reef {

struct Mesh {
    TArray<FVector> P,N; TArray<FColor> C; TArray<int32> T;
    int Vert(const FVector& Pos,const FVector& Norm,const FLinearColor& Col){ P.Add(Pos); N.Add(Norm); C.Add(Col.ToFColor(false)); return P.Num()-1; }
    // Triangle order matches Lounge::Surface so outward normals face the viewer.
    template<class F,class G> void Grid(int U,int V,F Pos,G Col){
        const int Base=P.Num();
        for(int j=0;j<=V;j++) for(int i=0;i<=U;i++){
            const double a=double(i)/U,b=double(j)/V;
            const FVector X=Pos(a+.001,b)-Pos(a-.001,b), Y=Pos(a,FMath::Min(1.,b+.001))-Pos(a,FMath::Max(0.,b-.001));
            Vert(Pos(a,b),FVector::CrossProduct(X,Y).GetSafeNormal(),Col(a,b));
            if(i&&j){ const int d=Base+j*(U+1)+i,c=d-1,h=d-U-1,l=h-1; T.Append({l,c,h,h,c,d}); }
        }
    }
    void Tri(FVector A,FVector B,FVector D,FLinearColor Ca,FLinearColor Cb,FLinearColor Cd){
        FVector Nm=FVector::CrossProduct(B-A,D-A).GetSafeNormal(); if(Nm.Y>0) Nm=-Nm;
        const int i=Vert(A,Nm,Ca); Vert(B,Nm,Cb); Vert(D,Nm,Cd); T.Append({i,i+1,i+2});
    }
    // Tapered tube along a curve.
    template<class F> void Tube(int Sides,int Rings,F Path,double R0,double R1,FLinearColor A,FLinearColor B){
        Grid(Sides,Rings,[&](double u,double v){
            const double s=FMath::Clamp(v,0.,1.);
            const FVector Dir=(Path(s+.01)-Path(s-.01)).GetSafeNormal();
            FVector S=FVector::CrossProduct(Dir,FVector(0,1,0)).GetSafeNormal(); if(S.IsNearlyZero()) S=FVector(1,0,0);
            const FVector Q=FVector::CrossProduct(Dir,S);
            const double R=FMath::Lerp(R0,R1,s)*(s>.96?.55:1.);
            return Path(s)+(S*FMath::Cos(u*2*PI)-Q*FMath::Sin(u*2*PI))*R;
        },[&](double,double v){ return FMath::Lerp(A,B,float(v*v)); });
    }
};

static UProceduralMeshComponent* Spawn(AActor* Owner,const FVector& At,const TCHAR* Material,const Mesh& M){
    auto* Out=NewObject<UProceduralMeshComponent>(Owner);
    Out->SetupAttachment(Owner->GetRootComponent()); Out->SetRelativeLocation(At);
    Out->SetCollisionEnabled(ECollisionEnabled::NoCollision); Out->SetCanEverAffectNavigation(false); Out->SetCastShadow(false);
    Out->CreateMeshSection(0,M.P,M.T,M.N,TArray<FVector2D>(),M.C,TArray<FProcMeshTangent>(),false);
    if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,Material)) Out->SetMaterial(0,Mat);
    else UE_LOG(LogTemp,Warning,TEXT("Reef material missing: %s"),Material);
    Out->RegisterComponent(); return Out;
}
static void Update(UProceduralMeshComponent* M,const Mesh& Data){
    M->UpdateMeshSection(0,Data.P,Data.N,TArray<FVector2D>(),Data.C,TArray<FProcMeshTangent>());
}
static const TCHAR* Solid=TEXT("/Game/Table/M_Reef.M_Reef");
static const TCHAR* Clear=TEXT("/Game/Table/M_ReefFin.M_ReefFin");

static FLinearColor Mix(FLinearColor A,FLinearColor B,double t){ FLinearColor O=FMath::Lerp(A,B,float(FMath::Clamp(t,0.,1.))); return O; }
static double Band(double x,double Centre,double Half,double Soft=.012){ return FMath::Clamp((Half-FMath::Abs(x-Centre))/Soft+.5,0.,1.); }
static double Noise(const FVector& P){ return FMath::PerlinNoise3D(P); }

// ---------- fish ----------
enum ESpecies { Clown, BlueTang, YellowTang, Emperor, Idol, Butterfly, Gramma, Mandarin, Chromis };
struct Shape { double Len,Height,Width,Dorsal,Anal; };
static const Shape Shapes[9]={
    {13,.40,.19,.14,.10},{19,.52,.14,.11,.09},{17,.60,.13,.16,.13},{22,.56,.14,.12,.11},{17,.70,.11,.55,.22},
    {15,.64,.12,.16,.13},{10,.34,.17,.10,.08},{11,.34,.22,.22,.12},{7,.38,.16,.12,.09}};

// s runs 0 (tail root) to 1 (snout); h runs -1 (belly) to 1 (back).
static FLinearColor Paint(int Sp,double s,double h,double Grain){
    const FLinearColor Black(.008,.008,.012), White(.86,.87,.84);
    FLinearColor O;
    switch(Sp){
    case Clown:{
        O=FLinearColor(.90,.19,.006);
        const double W=FMath::Max3(Band(s,.74-.04*h*h,.052),Band(s,.45+.07*(1-h*h),.065),Band(s,.09,.045));
        const double Edge=FMath::Max3(Band(s,.74-.04*h*h,.074),Band(s,.45+.07*(1-h*h),.088),Band(s,.09,.064));
        O=Mix(Mix(O,Black,Edge),White,W); break; }
    case BlueTang:{
        O=FLinearColor(.008,.09,.66);
        const double Palette=FMath::Max(Band(h,.42,.2,.08)*Band(s,.50,.30,.05),Band(s,.30,.07,.04)*Band(h,0,.5,.1));
        O=Mix(O,Black,Palette*(1-Band(s,.52,.13,.04)*Band(h,.05,.2,.08)));
        O=Mix(O,FLinearColor(.95,.72,.01),Band(s,.03,.14,.04)); break; }
    case YellowTang:
        O=Mix(FLinearColor(.95,.66,.004),FLinearColor(.99,.82,.03),h);
        O=Mix(O,White,Band(s,.14,.035)*Band(h,0,.07,.03)); break;
    case Emperor:{
        O=FLinearColor(.012,.035,.33);
        const double Stripe=FMath::Clamp(FMath::Sin((h*1.35+s*.22)*21)*3.2,0.,1.);
        O=Mix(O,FLinearColor(.92,.63,.008),Stripe*Band(s,.40,.31,.04));
        O=Mix(O,Black,Band(s,.79,.055));
        O=Mix(O,FLinearColor(.25,.55,.8),Band(s,.86,.022)+Band(s,.725,.015));
        O=Mix(O,FLinearColor(.95,.7,.01),Band(s,.02,.08,.03)); break; }
    case Idol:
        O=Mix(White,FLinearColor(.96,.72,.02),Band(s,.20,.16,.1));
        O=Mix(O,Black,FMath::Max3(Band(s,.67-.05*h,.12),Band(s,.33+.04*h,.085),Band(s,.035,.05)));
        O=Mix(O,FLinearColor(.95,.35,.01),Band(s,.90,.045)*Band(h,.12,.3,.1)); break;
    case Butterfly:
        O=Mix(White,FLinearColor(.98,.70,.008),Band(s,.20,.26,.2));
        O=Mix(O,FLinearColor(.12,.1,.08),FMath::Clamp(FMath::Sin((s*2.1-h)*17)*2-1.2,0.,1.)*Band(s,.55,.24,.05));
        O=Mix(O,Black,Band(s,.82,.035)); break;
    case Gramma:
        O=Mix(FLinearColor(.98,.66,.008),FLinearColor(.32,.012,.45),Band(s,.83,.34,.18)); break;
    case Mandarin:{
        const double Swirl=FMath::Sin(s*23+4*Noise(FVector(s*5,h*3,0))+h*5);
        O=Mix(FLinearColor(.006,.10,.42),FLinearColor(.9,.2,.004),Swirl*2.5-.6);
        O=Mix(O,FLinearColor(.02,.62,.36),-Swirl*3-1.6); break; }
    default:
        O=Mix(FLinearColor(.14,.62,.50),FLinearColor(.02,.20,.46),h*.8+.2); break;
    }
    // counter-shading and scale grain
    const double Shade=1.04-.20*FMath::Max(0.,h)+.10*FMath::Max(0.,-h)*.4;
    return O*float(Shade*(1.+.09*Grain));
}
static double Profile(double s){ // body half-height, 0..1
    static const double Key[9][2]={{0,.19},{.08,.24},{.22,.52},{.4,.89},{.55,1.0},{.70,.92},{.83,.69},{.93,.42},{1,.07}};
    for(int i=0;i<8;i++) if(s<=Key[i+1][0]){
        const double t=FMath::Clamp((s-Key[i][0])/(Key[i+1][0]-Key[i][0]),0.,1.);
        const double a=Key[FMath::Max(0,i-1)][1],b=Key[i][1],c=Key[i+1][1],d=Key[FMath::Min(8,i+2)][1];
        return .5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t*t*t);
    }
    return .07;
}
struct Fish {
    int Sp=0; double Size=1,Phase=0,Wait=0,Speed=10; FVector Pos,Vel,Goal; FRotator Face=FRotator::ZeroRotator;
    Mesh Rest,Now,FinRest,FinNow; TArray<float> Flap;
    TWeakObjectPtr<UProceduralMeshComponent> Body,Fins;
};
static void Model(AActor* Owner,const FVector& At,Fish& F){
    const Shape& K=Shapes[F.Sp];
    const double L=K.Len*F.Size, H=L*K.Height*.5, W=L*K.Width*.5;
    auto X=[L](double s){ return (s-.46)*L; };
    const bool Small=F.Sp==Chromis;
    F.Rest.Grid(Small?12:36,Small?14:40,[&](double u,double v){
        const double a=u*2*PI, r=Profile(v), c=FMath::Cos(a), s=FMath::Sin(a);
        return FVector(X(v),W*r*FMath::Sign(c)*FMath::Pow(FMath::Abs(c),.85),H*r*s+H*.06*FMath::Sin(v*PI));
    },[&](double u,double v){
        const double h=FMath::Sin(u*2*PI);
        return Paint(F.Sp,v,h,Noise(FVector(v*29,u*37,F.Sp*3.3)));
    });
    // eyes: gold ring, black pupil, catch-light, one each side
    const double EyeS=.83, R=FMath::Max(.34,H*.13);
    for(int Side:{-1,1}){
        const FVector C(X(EyeS),Side*(W*Profile(EyeS)*.93),H*.22);
        auto Ball=[&](FVector Centre,double Rad,double Depth,FLinearColor Col){
            F.Rest.Grid(12,6,[&](double u,double v){
                const double a=-u*2*PI*Side, t=v*PI*.5;
                return Centre+FVector(Rad*FMath::Cos(a)*FMath::Cos(t),Side*Depth*FMath::Sin(t),Rad*FMath::Sin(a)*FMath::Cos(t));
            },[&](double,double){ return Col; });
        };
        Ball(C,R*1.3,R*.45,F.Sp==Clown?FLinearColor(.95,.45,.05):FLinearColor(.75,.62,.2));
        Ball(C+FVector(R*.1,Side*R*.35,0),R*.82,R*.34,FLinearColor(.004,.004,.008));
        Ball(C+FVector(R*.35,Side*R*.68,R*.32),R*.2,R*.1,FLinearColor(1,1,1));
    }
    auto FinCol=[&](double s,double h){ FLinearColor C=Paint(F.Sp,s,h,0); C.A=.93f; return C; };
    auto Rim=[&](FLinearColor C){ FLinearColor O=Mix(C,FLinearColor(.5,.75,.9),.3); O.A=.38f; return O; };
    auto Add=[&](FVector A,FVector B,FVector D,FLinearColor Ca,FLinearColor Cb,FLinearColor Cd,float Fa=0,float Fb=0,float Fd=0){
        F.FinRest.Tri(A,B,D,Ca,Cb,Cd); F.Flap.Append({Fa,Fb,Fd});
    };
    // dorsal and anal fins: rayed strips following the back and belly
    for(int Side:{1,-1}){
        const double From=Side>0?.16:.14, To=Side>0?.72:.48, Tall=L*(Side>0?K.Dorsal:K.Anal);
        const int Rays=14;
        auto Root=[&](double t){ const double s=FMath::Lerp(From,To,t); return FVector(X(s),0,Side*H*Profile(s)*.93+H*.06*FMath::Sin(s*PI)); };
        auto Tip=[&](int i){ const double t=double(i)/Rays; const double Lift=Tall*FMath::Pow(FMath::Sin(PI*FMath::Clamp(t*.82+.09,0.,1.)),.7)*(i%2?.9:1.);
            return Root(t)+FVector(-Tall*.55,0,Side*Lift); };
        for(int i=0;i<Rays;i++){
            const double a=double(i)/Rays,b=double(i+1)/Rays;
            const FLinearColor Ra=FinCol(FMath::Lerp(From,To,a),Side*.9), Rb=FinCol(FMath::Lerp(From,To,b),Side*.9);
            const FLinearColor Tone=i%2?Ra*.82f:Ra;
            Add(Root(a),Root(b),Tip(i+1),Ra,Rb,Rim(Rb));
            Add(Root(a),Tip(i+1),Tip(i),Tone,Rim(Rb),Rim(Tone));
        }
    }
    if(F.Sp==Idol) for(int i=0;i<8;i++){   // the trailing banner
        auto Q=[&](int k){ const double t=k/8.; return FVector(X(.58)-t*L*.95,0,H*.9+L*.55*FMath::Sin(t*2.2)); };
        const double Wa=L*.045*(1-i/8.), Wb=L*.045*(1-(i+1)/8.);
        const FLinearColor C(.9,.9,.86,.92f);
        Add(Q(i),Q(i+1),Q(i+1)+FVector(-Wb,0,-Wb*.3),C,C,C); Add(Q(i),Q(i+1)+FVector(-Wb,0,-Wb*.3),Q(i)+FVector(-Wa,0,-Wa*.3),C,C,C);
    }
    // tail: fan with individual rays
    const double Span=H*(F.Sp==Mandarin?1.05:.88), Reach=L*.25;
    for(int i=0;i<16;i++){
        auto Edge=[&](int k){ const double t=k/16.*2-1; const bool Fork=F.Sp==Chromis||F.Sp==Emperor;
            return FVector(X(0)-Reach*(Fork?.55+.5*t*t:1.-.22*t*t)*(k%2?.95:1.),0,t*Span); };
        auto Base=[&](int k){ return FVector(X(.02),0,(k/16.*2-1)*H*.19); };
        const FLinearColor Ca=FinCol(.02,(i/16.)*1.4-.7), Cb=i%2?Ca*.8f:Ca;
        Add(Base(i),Edge(i),Edge(i+1),Cb,Rim(Cb),Rim(Ca)); Add(Base(i),Edge(i+1),Base(i+1),Cb,Rim(Ca),Ca);
    }
    // pectoral fins, which scull
    for(int Side:{-1,1}){
        const FVector Root(X(.66),Side*W*Profile(.66)*.97,-H*.22);
        for(int i=0;i<6;i++){
            auto E=[&](int k){ const double t=k/6.; return Root+FVector(-L*.17*(1-.3*FMath::Abs(t-.5)),Side*L*.055,H*(.22-.6*t)); };
            FLinearColor A=Rim(FinCol(.66,-.2)); FLinearColor B=A; B.A=.18f;
            Add(Root,E(i),E(i+1),A,B,B,0,Side,Side);
        }
    }
    F.Now=F.Rest; F.FinNow=F.FinRest;
    F.Body=Spawn(Owner,At+F.Pos,Solid,F.Now);
    F.Fins=Spawn(Owner,At+F.Pos,Clear,F.FinNow);
}

// ---------- tank life ----------
struct Sway { FVector Root; double Len,Rad,Lean,Phase; FLinearColor A,B; };
struct Bubble { double X,Y,Z,R,Speed,Phase; };
static TArray<Fish> School;
static TArray<Sway> Tentacles,Blades;
static TArray<Bubble> Bubbles;
static TWeakObjectPtr<UProceduralMeshComponent> TentacleMesh,BladeMesh,BubbleMesh,SurfaceMesh;
static double Time=0;
static FVector Centre;

static void Wave(Mesh& M,const TArray<Sway>& Set,bool Flat){
    M=Mesh();
    for(const Sway& S:Set){
        auto Path=[&](double t){
            const double a=FMath::Sin(Time*1.25+S.Phase+t*3.1), b=FMath::Sin(Time*.8+S.Phase*1.7+t*2.3);
            return S.Root+FVector(S.Len*(S.Lean*t+.17*a*t*t),S.Len*.07*b*t*t,S.Len*t*(1-.12*t*FMath::Abs(S.Lean)));
        };
        if(!Flat){ M.Tube(6,7,Path,S.Rad,S.Rad*.55,S.A,S.B); continue; }
        M.Grid(2,9,[&](double u,double v){
            const double Twist=v*3+S.Phase, Half=S.Rad*FMath::Sin(PI*(.12+.86*FMath::Clamp(v,0.,1.)));
            return Path(v)+FVector(FMath::Cos(Twist),.35*FMath::Sin(Twist),0)*((u-.5)*2*Half);
        },[&](double u,double v){ FLinearColor C=Mix(S.A,S.B,v)*float(u>.3&&u<.7?1.25:1.); C.A=.4f; return C; });
    }
}
static void Fizz(Mesh& M){
    M=Mesh();
    for(const Bubble& B:Bubbles){
        const double Grow=1+.35*(B.Z+62)/128.;
        const FVector C(B.X+1.1*FMath::Sin(Time*4.2+B.Phase)*FMath::Min(1.,(B.Z+62)/30.),B.Y,B.Z);
        const double R=B.R*Grow;
        auto Q=[&](int k,double r){ const double a=k*2*PI/10; return C+FVector(r*FMath::Cos(a),0,r*.9*FMath::Sin(a)); };
        const FLinearColor Core(.25,.6,.75,.07f), Mid(.55,.85,.95,.18f), Edge(.92,.99,1,.85f);
        for(int k=0;k<10;k++){
            M.Tri(C,Q(k,R*.68),Q(k+1,R*.68),Core,Mid,Mid);
            M.Tri(Q(k,R*.68),Q(k,R),Q(k+1,R),Mid,Edge,Edge); M.Tri(Q(k,R*.68),Q(k+1,R),Q(k+1,R*.68),Mid,Edge,Mid);
        }
        const FVector G=C+FVector(-R*.34,-.05,R*.36);
        const FLinearColor Glint(1,1,1,.95f);
        M.Tri(G+FVector(-R*.2,0,0),G+FVector(0,0,R*.2),G+FVector(R*.2,0,0),Glint,Glint,Glint);
        M.Tri(G+FVector(-R*.2,0,0),G+FVector(R*.2,0,0),G+FVector(0,0,-R*.2),Glint,Glint,Glint);
    }
}
static void Ripple(Mesh& M){
    M=Mesh();
    M.Grid(120,3,[&](double u,double v){
        const double x=u*300-150, y=-18+v*31;
        return FVector(x,y,64+.9*FMath::Sin(x*.11+Time*1.9+y*.2)+.6*FMath::Sin(x*.23-Time*2.7));
    },[&](double u,double v){
        const double g=FMath::Sin(u*75+Time*1.7)*FMath::Sin(u*31-Time*1.1+v*5);
        return FLinearColor(.55,.85,1,float(.22+.5*FMath::Max(0.,g)));
    });
}

static FVector Spot(int Sp){
    if(Sp==Clown) return FVector(FMath::FRandRange(48.f,112.f),FMath::FRandRange(-11.f,3.f),FMath::FRandRange(-30.f,5.f));
    if(Sp==Mandarin||Sp==Gramma) return FVector(FMath::FRandRange(-125.f,125.f),FMath::FRandRange(-11.f,4.f),FMath::FRandRange(-42.f,-8.f));
    return FVector(FMath::FRandRange(-132.f,132.f),FMath::FRandRange(-10.f,6.f),FMath::FRandRange(-22.f,48.f));
}

static void Scenery(AActor* Owner){
    Mesh M;
    // deep-water backdrop, lit from above with faint distant reef
    M.Grid(120,48,[](double u,double v){ return FVector(u*304-152,14,v*140-70); },[](double u,double v){
        const double Far=.24+.13*Noise(FVector(u*9,3.1,0))+.07*Noise(FVector(u*31,1.7,0));
        FLinearColor C=Mix(FLinearColor(.002,.014,.045),FLinearColor(.012,.17,.34),FMath::Pow(v,1.6));
        if(v<Far) C=Mix(C,FLinearColor(.004,.028,.045),.75);
        const double Ray=FMath::Max(0.,Noise(FVector((u+v*.18)*17,7.7,0)))*v*v;
        C=C+FLinearColor(.02,.14,.2)*float(Ray); C.A=.12f; return C; });
    // sand bed with ripples and grain
    auto Floor=[](double x,double y){ return -60+2.4*Noise(FVector(x*.045,y*.09,0))+.55*FMath::Sin(x*.33+3*Noise(FVector(x*.03,y*.05,2)))+(y+4)*.16; };
    M.Grid(300,40,[&](double u,double v){ const double x=u*304-152,y=-19+v*33; return FVector(x,y,Floor(x,y)); },[](double u,double v){
        const double g=FMath::Frac(FMath::Sin(u*9123.7+v*4771.3)*43758.5);
        FLinearColor C=Mix(FLinearColor(.34,.25,.14),FLinearColor(.66,.55,.36),g);
        if(g>.965) C=FLinearColor(.82,.78,.7); if(g<.03) C=FLinearColor(.1,.07,.05);
        C.A=.75f; return C; });
    M.Grid(300,4,[&](double u,double v){ const double x=u*304-152; return FVector(x,-19,FMath::Lerp(-70.,Floor(x,-19),v)); },[](double u,double v){
        const double g=FMath::Frac(FMath::Sin(u*7411.1+v*997.3)*24634.6); FLinearColor C=Mix(FLinearColor(.14,.1,.055),FLinearColor(.42,.33,.2),g); C.A=.1f; return C; });
    auto Rock=[&](FVector C,FVector R,double Seed){
        M.Grid(48,28,[&](double u,double v){
            const double a=u*2*PI, t=(FMath::Clamp(v,0.,1.)-.5)*PI;
            const FVector D(FMath::Cos(t)*FMath::Cos(a),FMath::Cos(t)*FMath::Sin(a),FMath::Sin(t));
            const double k=1+.38*Noise(D*2.1+Seed)+.19*Noise(D*5.3+Seed)+.09*Noise(D*13+Seed);
            return C+D*R*k;
        },[&](double u,double v){
            const double a=u*2*PI, t=(v-.5)*PI;
            const FVector D(FMath::Cos(t)*FMath::Cos(a),FMath::Cos(t)*FMath::Sin(a),FMath::Sin(t));
            FLinearColor Col=Mix(FLinearColor(.035,.025,.028),FLinearColor(.17,.125,.11),.5+Noise(D*7+Seed)*1.3);
            Col=Mix(Col,FLinearColor(.34,.045,.20),Noise(D*3.4+Seed*2)*3.4-.45);
            Col=Mix(Col,FLinearColor(.075,.20,.035),Noise(D*4.6+Seed*3)*3.2-.75);
            Col=Mix(Col,FLinearColor(.5,.37,.2),Noise(D*17+Seed)*4-1.5);
            Col.A=.8f; return Col; });
    };
    // two reef mounds with open swimming water between them
    Rock({-112,3,-52},{30,12,20},1.3); Rock({-86,6,-50},{22,9,27},4.7); Rock({-126,6,-34},{15,8,22},8.1); Rock({-60,7,-60},{20,8,11},2.2);
    Rock({112,4,-52},{27,11,18},6.4); Rock({130,7,-34},{16,8,28},3.9); Rock({80,6,-58},{20,9,13},9.6); Rock({12,8,-61},{25,7,10},5.5);
    auto Stag=[&](FVector Root,double Len,FLinearColor Col,int Seed){
        FRandomStream Rand(Seed);
        TFunction<void(FVector,FVector,double,double,int)> Grow=[&](FVector A,FVector D,double L,double R,int Depth){
            const FVector Bend(Rand.FRandRange(-.25f,.25f),Rand.FRandRange(-.1f,.1f),.3);
            auto Path=[&](double t){ return A+(D*t+Bend*(t*t*.6))*L; };
            const FLinearColor Low=Col*.45f, Tip=Depth?Col:Mix(Col,FLinearColor(.95,.95,.85),.7);
            M.Tube(7,6,Path,R,R*.65,Mix(Low,Col,1-Depth/3.),Tip);
            if(Depth) for(int k=0;k<3;k++){
                const FVector Next=(D+FVector(Rand.FRandRange(-.9f,.9f),Rand.FRandRange(-.3f,.3f),Rand.FRandRange(-.1f,.7f))).GetSafeNormal();
                Grow(Path(.4+k*.3),Next,L*.68,R*.65*(1-k*.1),Depth-1);
            }
        };
        for(int k=-1;k<=1;k++) Grow(Root+FVector(k*3.,0,0),FVector(k*.55,0,1).GetSafeNormal(),Len,Len*.13,2);
    };
    Stag({-101,0,-36},15,FLinearColor(.95,.16,.06),11); Stag({-70,3,-52},12,FLinearColor(.85,.55,.03),23);
    Stag({123,2,-20},16,FLinearColor(.33,.08,.62),37); Stag({98,-3,-42},9,FLinearColor(.02,.42,.5),41); Stag({24,6,-54},11,FLinearColor(.9,.13,.32),53);
    auto Brain=[&](FVector C,double R,FLinearColor Col){
        M.Grid(60,24,[&](double u,double v){ const double a=u*2*PI,t=FMath::Clamp(v,0.,1.)*PI*.5; const FVector D(FMath::Cos(t)*FMath::Cos(a),FMath::Cos(t)*FMath::Sin(a),FMath::Sin(t)*.72);
            return C+D*R*(1+.05*FMath::Sin(9*D.X+5*Noise(D*3)+8*D.Z)); },[&](double u,double v){
            const double a=u*2*PI,t=v*PI*.5; const FVector D(FMath::Cos(t)*FMath::Cos(a),FMath::Cos(t)*FMath::Sin(a),FMath::Sin(t)*.72);
            const double Groove=FMath::Abs(FMath::Sin(11*D.X+7*Noise(D*3.5)+10*D.Z+3*D.Y));
            FLinearColor O=Mix(Col*.25f,Col,Groove*1.7); O.A=.8f; return O; });
    };
    Brain({-42,-6,-60},12,FLinearColor(.16,.7,.16)); Brain({62,-7,-61},9,FLinearColor(.75,.36,.03)); Brain({-138,-7,-59},10,FLinearColor(.1,.45,.68));
    // gorgonian sea fans against the back glass
    auto Fan=[&](FVector Root,double Len,FLinearColor Col,int Seed){
        FRandomStream Rand(Seed);
        TFunction<void(FVector,double,double,int)> Grow=[&](FVector A,double Ang,double L,int Depth){
            const FVector E=A+FVector(FMath::Sin(Ang),0,FMath::Cos(Ang))*L;
            M.Tube(4,1,[&](double t){ return A+(E-A)*t; },.18+Depth*.2,.14+Depth*.17,Col*.7f,Col);
            if(Depth) for(int k:{-1,0,1}) Grow(A+(E-A)*(k?.7:1.),Ang+k*.55+Rand.FRandRange(-.22f,.22f),L*.76,Depth-1);
        };
        Grow(Root,0,Len,4);
    };
    Fan({-52,11,-60},17,FLinearColor(.75,.06,.04),5); Fan({52,11,-58},14,FLinearColor(.86,.42,.02),9);
    Spawn(Owner,Centre,Solid,M);
    // anemones and weed move
    FRandomStream Rand(77);
    auto Anemone=[&](FVector C,double R,double Len,FLinearColor A,FLinearColor B){
        for(int i=0;i<64;i++){
            const double a=i*2.39996, r=R*FMath::Sqrt((i+.5)/64.);
            Tentacles.Add({C+FVector(r*FMath::Cos(a),r*.55*FMath::Sin(a),-r*.25),Len*Rand.FRandRange(.7f,1.2f),.62,FMath::Cos(a)*r/R*.75,Rand.FRandRange(0.f,6.28f),A,B});
        }
    };
    Anemone({80,-6,-45},11,14,FLinearColor(.42,.09,.16),FLinearColor(.98,.55,.66));
    Anemone({103,-8,-46},8,11,FLinearColor(.06,.24,.08),FLinearColor(.55,.95,.35));
    Anemone({-20,0,-56},7,9,FLinearColor(.12,.08,.34),FLinearColor(.62,.52,.98));
    for(double Clump:{-144.,-72.,-30.,38.,143.}) for(int i=0;i<11;i++)
        Blades.Add({FVector(Clump+Rand.FRandRange(-7.f,7.f),Rand.FRandRange(4.f,11.f),-60),Rand.FRandRange(28.f,78.f),Rand.FRandRange(1.f,1.9f),Rand.FRandRange(-.18f,.18f),Rand.FRandRange(0.f,6.28f),FLinearColor(.012,.09,.018),FLinearColor(.18,.55,.05)});
}

void Build(AActor* Owner,const FVector& At){
    if(!Owner||School.Num()) return;
    Centre=At;
    Scenery(Owner);
    Mesh M;
    Wave(M,Tentacles,false); TentacleMesh=Spawn(Owner,At,Solid,M);
    Wave(M,Blades,true); BladeMesh=Spawn(Owner,At,Clear,M);
    const int Cast[]={Clown,Clown,Clown,BlueTang,BlueTang,YellowTang,YellowTang,YellowTang,Emperor,Idol,Idol,Butterfly,Butterfly,Gramma,Gramma,Mandarin};
    for(int i=0;i<30;i++){
        Fish F; F.Sp=i<16?Cast[i]:Chromis; F.Size=FMath::FRandRange(.85f,1.12f);
        F.Pos=i<16?Spot(F.Sp):FVector(-20+FMath::FRandRange(-30.f,30.f),FMath::FRandRange(-8.f,5.f),22+FMath::FRandRange(-12.f,14.f));
        F.Goal=Spot(F.Sp); F.Phase=FMath::FRandRange(0.f,6.28f); F.Vel=FVector(FMath::RandBool()?8:-8,0,0); F.Face=F.Vel.Rotation();
        School.Add(MoveTemp(F)); Model(Owner,At,School.Last());
    }
    // three airstones hidden in the rockwork
    const double Stones[3]={-134,-6,139};
    for(int s=0;s<3;s++) for(int i=0;i<(s==1?26:44);i++)
        Bubbles.Add({Stones[s]+FMath::FRandRange(-3.f,3.f),FMath::FRandRange(-9.f,2.f),FMath::FRandRange(-58.f,62.f),FMath::Pow(FMath::FRand(),2.f)*1.5+.45,FMath::FRandRange(19.f,34.f),FMath::FRandRange(0.f,6.28f)});
    Fizz(M); BubbleMesh=Spawn(Owner,At,Clear,M);
    Ripple(M); SurfaceMesh=Spawn(Owner,At,Clear,M);
    // front pane: only the two glints a real pane would show
    Mesh G;
    auto Glint=[&](double x,double w,float A){
        const FLinearColor C(.7,.85,1,A), Z(.7,.85,1,0);
        G.Tri({x,-19.5,62},{x+w,-19.5,62},{x-44+w,-19.5,-56},C,Z,Z); G.Tri({x,-19.5,62},{x-44+w,-19.5,-56},{x-44,-19.5,-56},C,Z,Z);
    };
    Glint(-80,20,.07f); Glint(-50,7,.05f); Glint(118,12,.045f);
    Spawn(Owner,At,Clear,G);
}

void Tick(float Dt){
    if(!School.Num()) return;
    Dt=FMath::Min(Dt,.05f); Time+=Dt;
    FVector Flock=FVector::ZeroVector, Heading=FVector::ZeroVector; int N=0;
    for(const Fish& F:School) if(F.Sp==Chromis){ Flock+=F.Pos; Heading+=F.Vel; ++N; }
    if(N){ Flock/=N; Heading/=N; }
    const FVector Lead(70*FMath::Sin(Time*.17)+25*FMath::Sin(Time*.41),-2,20+20*FMath::Sin(Time*.23+2));
    for(int i=0;i<School.Num();i++){
        Fish& F=School[i];
        if(!F.Body.IsValid()||!F.Fins.IsValid()) continue;
        const Shape& K=Shapes[F.Sp];
        FVector Want;
        if(F.Sp==Chromis){
            Want=(Lead-F.Pos)*.22+(Flock-F.Pos)*.35+Heading*.6+FVector(FMath::Sin(Time*1.7+F.Phase)*5,FMath::Sin(Time*1.1+F.Phase*2)*3,FMath::Sin(Time*1.3+F.Phase*3)*4);
            Want=Want.GetClampedToSize(7,22);
        }else{
            // each fish picks its own spot, dawdles there, then moves on
            F.Wait-=Dt;
            if(F.Wait<=0){ F.Goal=Spot(F.Sp); F.Wait=FMath::FRandRange(3.f,10.f); F.Speed=FMath::FRandRange(6.f,F.Sp==Mandarin?9.f:19.f); }
            const FVector To=F.Goal-F.Pos;
            Want=To.GetSafeNormal()*FMath::Min(F.Speed,To.Size()*.45+2.2);
        }
        for(int j=0;j<School.Num();j++) if(i!=j){
            const FVector Away=F.Pos-School[j].Pos; const double D=Away.Size(), Near=(K.Len+Shapes[School[j].Sp].Len)*.55;
            if(D<Near&&D>.01) Want+=Away/D*(Near-D)*1.4;
        }
        Want.Z=FMath::Clamp(Want.Z,-6.,6.);
        F.Vel+=(Want-F.Vel)*FMath::Min(1.f,Dt*1.6f);
        F.Pos+=F.Vel*Dt;
        F.Pos.X=FMath::Clamp(F.Pos.X,-138.,138.); F.Pos.Y=FMath::Clamp(F.Pos.Y,-12.,6.); F.Pos.Z=FMath::Clamp(F.Pos.Z,-46.,54.);
        const double Sp=F.Vel.Size();
        FRotator To=F.Vel.Rotation(); To.Pitch=FMath::Clamp(To.Pitch,-20.f,20.f);
        const FRotator Before=F.Face;
        if(Sp>.6) F.Face=FMath::RInterpConstantTo(F.Face,To,Dt,130.f);
        const double Turn=FRotator::NormalizeAxis(F.Face.Yaw-Before.Yaw)/FMath::Max(Dt,.001f);
        F.Phase+=Dt*(3.5+Sp*.55)*FMath::Clamp(14./K.Len,.6,1.6);
        const double L=K.Len*F.Size, Amp=L*(.028+.0024*FMath::Min(Sp,16.));
        auto Bend=[&](double x){ const double t=FMath::Clamp(.62-x/L,0.,1.3); return Amp*t*t*FMath::Sin(F.Phase+x/L*5.2)+Turn*.00012*L*t*t; };
        for(int v=0;v<F.Rest.P.Num();v++){ F.Now.P[v]=F.Rest.P[v]; F.Now.P[v].Y+=Bend(F.Rest.P[v].X); }
        for(int v=0;v<F.FinRest.P.Num();v++){
            FVector P=F.FinRest.P[v]; P.Y+=Bend(P.X);
            if(F.Flap[v]!=0){ P.Y+=F.Flap[v]*L*.045*FMath::Sin(Time*9+i); P.X+=L*.02*FMath::Cos(Time*9+i); }
            F.FinNow.P[v]=P;
        }
        Update(F.Body.Get(),F.Now); Update(F.Fins.Get(),F.FinNow);
        const FVector World=Centre+F.Pos;
        F.Body->SetRelativeLocationAndRotation(World,F.Face); F.Fins->SetRelativeLocationAndRotation(World,F.Face);
    }
    for(Bubble& B:Bubbles){ B.Z+=B.Speed*(.7+.3*B.R)*Dt; if(B.Z>62){ B.Z=-58+FMath::FRandRange(0.f,5.f); B.R=FMath::Pow(FMath::FRand(),2.f)*1.5+.45; } }
    Mesh M;
    if(BubbleMesh.IsValid()){ Fizz(M); Update(BubbleMesh.Get(),M); }
    if(TentacleMesh.IsValid()){ Wave(M,Tentacles,false); Update(TentacleMesh.Get(),M); }
    if(BladeMesh.IsValid()){ Wave(M,Blades,true); Update(BladeMesh.Get(),M); }
    if(SurfaceMesh.IsValid()){ Ripple(M); Update(SurfaceMesh.Get(),M); }
}
}
