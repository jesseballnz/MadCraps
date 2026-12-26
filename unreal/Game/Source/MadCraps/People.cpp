#include "People.h"
#include "Engine/Texture2D.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
namespace People {
#include "GuestHead.inl"
using C=FLinearColor;
using V=FVector;
static USceneComponent* Node(AActor* A,USceneComponent* Parent,V P){
    auto* M=NewObject<USceneComponent>(A); M->SetupAttachment(Parent); M->SetRelativeLocation(P); M->RegisterComponent();return M;
}
struct Band {double Z,X,Y,Offset=0,Shift=0;};
struct Surface {
    TArray<V> P,N; TArray<int32> I;
    void Tri(int a,int b,int c){I.Append({a,c,b});}
    void Loft(std::initializer_list<Band> Rows){
        const int S=24; int r=0;
        for(auto B:Rows){int start=P.Num();for(int j=0;j<S;j++){
            double t=j*2*PI/S;P.Add(V(B.Shift+B.X*cos(t),B.Offset+B.Y*sin(t),B.Z));
            if(r){int a=start+j,b=start+(j+1)%S;Tri(a-S,b-S,b);Tri(a-S,b,a);}
        }r++;}
    }
    void Draw(USceneComponent* Parent,C Tint,int Fabric=-1,int PortraitLayer=0){
        if(!I.Num())return;
        N.Init(V::ZeroVector,P.Num());for(int k=0;k<I.Num();k+=3){int a=I[k],b=I[k+1],c=I[k+2];V D=V::CrossProduct(P[c]-P[a],P[b]-P[a]);N[a]+=D;N[b]+=D;N[c]+=D;}
        for(auto& D:N)D.Normalize();
        auto* M=NewObject<UProceduralMeshComponent>(Parent->GetOwner());M->SetupAttachment(Parent);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TArray<FVector2D> UV;
        if(Fabric>=0)for(auto Q:P)UV.Add(FVector2D((Q.X+.43*Q.Y)/16.,Q.Z/16.));
        TArray<FColor> Colours;
        if(PortraitLayer)for(auto q:P){
            const double x=FMath::Abs(q.X),z=q.Z;
            auto Spot=[&](double X,double Z,double W,double D){return exp(-FMath::Square((x-X)/W)-FMath::Square((z-Z)/D));};
            C T=Tint;
            if(PortraitLayer==1 && q.Y<-8){
                double Blush=Spot(4.4,10.5,2.5,2.)+.5*Spot(0,10,1.5,1.3);
                double Shade=.3*Spot(3,14,2.2,1.35)+.24*Spot(0,9,1.6,.52)+.15*Spot(0,5.9,2.8,.45);
                T*=float(1.-Shade);T.R*=1+.17*Blush;T.G*=1-.13*Blush;T.B*=1-.12*Blush;
                if(x<2.7 && FMath::Abs(z-6.95)<.86 && q.Y<-14.25){T.R*=.78;T.G*=.39;T.B*=.51;}
            }
            if(PortraitLayer==2)T*=float(.78+.17*cos(atan2(q.Y+5.7,q.X)*31+z*.27)+.12*sin(q.Z*.8));
            T.A=1;Colours.Add(T.ToFColor(false));
        }
        M->CreateMeshSection(0,P,I,N,UV,Colours,TArray<FProcMeshTangent>(),false);
        if(PortraitLayer){M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Portrait.M_Portrait")));M->RegisterComponent();return;}
        auto* Mat=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,Fabric>=0?TEXT("/Game/Table/M_Suiting.M_Suiting"):TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")),M);
        if(Fabric>=0){
            auto Path=FString::Printf(TEXT("/Game/Table/Suiting%d.Suiting%d"),Fabric,Fabric);
            Mat->SetTextureParameterValue(TEXT("Weave"),LoadObject<UTexture2D>(nullptr,*Path));Tint*=2.f;
        }
        Mat->SetVectorParameterValue(TEXT("Color"),Tint);M->SetMaterial(0,Mat);M->RegisterComponent();
    }
};
static const C Skin[]={{.46,.21,.115},{.74,.422,.27},{.245,.097,.046},{.61,.32,.19}};
static const C Hair[]={{.026,.013,.008},{.20,.054,.018},{.17,.14,.12},{.016,.009,.006}};
static const C Suit[]={{.019,.042,.071},{.19,.014,.035},{.046,.044,.051},{.009,.095,.079}};
static void Portrait(USceneComponent* H,int i){
    Surface Face,Scalp,Eye,Iris,Brows,Pupil,Glint;
    for(auto& Q:HeadPoints){V p(Q[0]*.01,Q[1]*.01,Q[2]*.01);if(p.Z<11){p.X*=1.+(i==2?.13:i==1?-.068:.03)*FMath::Clamp((11.-p.Z)/6.,0.,1.);}
        Face.P.Add(p);}
    for(auto& F:HeadFaces)Face.Tri(F[0],F[1],F[2]);
    Face.Draw(H,Skin[i]*(i==1?.67f:.88f),-1,1);
    for(double x:{-3.07,3.07}){
        Eye.Loft({{12.71,.12,.12,-12.83,x},{13.3,1.08,1.12,-12.83,x},{13.87,1.26,1.32,-12.83,x},{14.42,1.08,1.14,-12.83,x},{15.05,.12,.1,-12.83,x}});
        Iris.Loft({{13.37,.03,.04,-14.05,x},{13.53,.36,.11,-14.05,x},{13.86,.51,.17,-14.05,x},{14.19,.37,.13,-14.05,x},{14.36,.04,.05,-14.05,x}});
        Pupil.Loft({{13.63,.01,.02,-14.2,x},{13.86,.24,.07,-14.2,x},{14.11,.02,.02,-14.2,x}});
        Glint.Loft({{13.94,.01,.01,-14.27,x+.12},{14.,.064,.04,-14.27,x+.12},{14.06,.01,.01,-14.27,x+.12}});
        for(int a=0;a<24;a++){
            double u=a/23.,X=FMath::Sign(x)*(1.2+3.96*u),Z=15.53+.52*sin(u*PI)-.14*u,Y=-14.82+.98*u*u;
            double h=.16*(1.-u*u)+.035;
            Brows.Loft({{Z-h,.09,.08,Y,X},{Z,.15,.12,Y,X},{Z+h,.09,.08,Y,X}});
        }
    }
    Eye.Draw(H,C(.43,.37,.32));Iris.Draw(H,i%2?C(.055,.092,.072):C(.078,.033,.016));
    Pupil.Draw(H,C(.004,.003,.002));Glint.Draw(H,C(.93,.89,.79));Brows.Draw(H,Hair[i]*.55f);
    // Hairline follows the temples, ears and nape rather than a separate hat.
    for(int r=0;r<=14;r++)for(int j=0;j<64;j++){
        double a=2*PI*j/64,front=FMath::Max(0.,-sin(a)),u=r/14.;
        double end=(i%2?-6.:7.)+(i%2?25.:12.)*FMath::SmoothStep(.22,.84,front)+.32*sin(5*a+i);
        end+=1.2*sin(a*2.+i)*front+(i==2?2.0*front:0.);
        double z=end+(27.9-end)*u;
        double rad=sqrt(FMath::Max(.0001,1-FMath::Square(FMath::Max(0.,z-16.)/11.91)));
        double strand=1+.018*cos(19*a+u*3)+.035*sin(3*a+i);
        int k=Scalp.P.Add(V(8.65*rad*cos(a)*strand-1.1*u*u,5.7*-1+11.26*rad*sin(a)*strand,z));
        if(r){int b=j==63?k-63:k+1;Scalp.Tri(k-64,b-64,b);Scalp.Tri(k-64,b,k);}
    }
    // Sweep narrow overlapping locks down the temple, breaking up the silhouette.
    for(int side:{-1,1})for(int j=0;j<23;j++){
        double a=-.68+j*.089;
        int prev=0;
        for(int k=0;k<=12;k++){
            double u=k/12.,z=26.-u*(i%2?29.:17.)+u*(.65*sin(j*5.)+.7*cos(j));
            double r=sqrt(FMath::Max(.001,1.-FMath::Square(FMath::Max(0.,z-16.)/11.91)));
            int first=Scalp.P.Num();
            for(int n=-1;n<=1;n++){
                double angle=a+.14*sin(u*PI*1.5+j*.21)+n*(.073-.029*pow(u,4));
                double scale=r*(.93+(.116+.019*sin(2*j+u*6)-.012*abs(n))*FMath::SmoothStep(0.,.24,u)*(1.-FMath::SmoothStep(.77,1.,u)));
                Scalp.P.Add({side*8.75*scale*cos(angle)-.6*(1.-u),-5.7+11.36*scale*sin(angle),z});
            }
            if(k)for(int n=0;n<2;n++){
                int a0=prev+n,b=first+n;
                if(side>0){Scalp.Tri(a0,b,b+1);Scalp.Tri(a0,b+1,a0+1);}
                else{Scalp.Tri(a0,b+1,b);Scalp.Tri(a0,a0+1,b+1);}
            }
            prev=first;
        }
    }
    Scalp.Draw(H,Hair[i]*.70f,-1,2);
    H->SetRelativeScale3D(V(i%2?.96:1.08,1.,i==2?.97:1.));
}
void Bend(USceneComponent* M,V A,V B){M->SetRelativeLocationAndRotation(A,FRotationMatrix::MakeFromZ(B-A).Rotator()); M->SetRelativeScale3D(V(1,1,(B-A).Size()/30.));}
Seated Last;
static Rig Dress(AActor* A,USceneComponent* Root,V Base,int i,bool RailSeat,bool Walking=false,bool Perched=false,bool Animate=true){
    Rig G;double side=i<2?1.:-1.; double w=i%2?16.:19.;
    auto* Body=Node(A,Root,Base);Surface Coat,Shirt,Trim;
    if(RailSeat && Base.Y<0) Body->SetRelativeRotation(FRotator(0,180,0));
    Coat.Loft({{-16,15,10},{-9,16,11},{10,w*.79,10},{28,w*.92,12,-1},{43,w,12,-2},{49,w+1,10,-2},{52,w-2,8,-2},{55,7,6,-2},{55.2,0,0,-2}});Coat.Draw(Body,Suit[i],i);
    Shirt.Loft({{24,.12,.15,-12.9},{39,4,1.35,-13.8},{48,6,2.2,-12},{54,6,3,-7},{57,5,4,-4}});Shirt.Draw(Body,i%2?C(.065,.024,.02):C(.78,.75,.66));
    for(int d:{-1,1}){
        Trim.Loft({{22,.1,.1,-12.4,d*1.},{38,2.4,.86,-13.4,d*6.},{46,3.2,1.16,-12.6,d*8.},{49,1.8,1.27,-11.8,d*7.},{53,2.2,1.8,-8,d*7.},{55,.1,.1,-6,d*6.}});
        auto* Hip=Node(A,Body,V::ZeroVector);Hip->ComponentTags.Add(d>0?TEXT("StrideR"):TEXT("StrideL"));
        Surface Pants,Shoe;
        if(Perched){
            Pants.Loft({{-59,4.8,5,-28,d*10.},{-54,5,6,-27,d*10.},{-32,6,6,-30,d*10.},{-17,6,7,-32,d*10.},{-10,6.7,18,-20,d*9.},{-5,7.3,20,-17,d*9.},{.5,7.2,18,-16,d*9.},{4,6.7,10,-8,d*9.}});
            Shoe.Loft({{-61,5,11,-32,d*10.},{-59,5.2,12,-32,d*10.},{-55,5,10,-31,d*10.},{-53,4,5,-28,d*10.}});
            Shoe.Draw(Hip,C(.017,.009,.006));
        }else Pants.Loft({{-90,5.6,8,-4,d*10.},{-85,5.5,7,-2,d*10.},{-52,6.3,7,0,d*10.},{-26,7.5,9,0,d*8.},{-6,8,10,0,d*8.}});
        Pants.Draw(Hip,C(.018,.019,.023),i);
    }Trim.Draw(Body,Suit[i]*1.65f,i);
    Surface Collar,Pin;
    Collar.Loft({{51,7,6,-3},{54,7.5,6.5,-3},{57,6.9,6,-3},{57.3,5.7,5,-3}}); Collar.Draw(Body,i%2?C(.13,.04,.035):C(.71,.65,.54));
    Pin.Loft({{41,.1,.1,-13.7,9},{42,1,.55,-13.7,9},{43,.1,.1,-13.7,9}});Pin.Draw(Body,C(.73,.43,.09));
    G.Head=Node(A,Body,V(0,-1,55));Portrait(G.Head,i);
    if(!RailSeat&&!Walking){Last=Seated();Last.Body=Body;Last.Head=G.Head;Last.W=w;}
    for(int d:{-1,1}){
        bool active=RailSeat && Animate && d==(Base.Y<0?side:-side);auto* Parent=active?Root:Body;
        if(Walking){
            Parent=Node(A,Body,V(d*w,-2,47));
            Parent->ComponentTags.Add(d>0?TEXT("SwingR"):TEXT("SwingL"));
        }
        auto* U=Node(A,Parent,V::ZeroVector);auto* L=Node(A,Parent,V::ZeroVector);auto* Hand=Node(A,Parent,V::ZeroVector);
        Surface Upper,Lower,Cuff,Fingers;
        Upper.Loft({{-5,.2,.2},{-3,4.7,4.7},{1,6.5,6.5},{12,6.2,6.2},{25,5.1,5.1},{30,5.3,5.3},{34,.1,.1}});Upper.Draw(U,Suit[i],i);
        Lower.Loft({{-4,.1,.1},{0,5.2,5.2},{7,5.35,5.35},{24,4.1,4.1},{28,4,4},{28.1,0,0}});Lower.Draw(L,Suit[i],i);
        Cuff.Loft({{27,3.7,3.7},{29.4,3.6,3.6},{29.5,.01,.01}});Cuff.Draw(L,C(.68,.62,.52));
        Fingers.Loft({{-2,2,3,-2},{-.9,4.1,5.7,-2},{1,4,5.6,-2},{2.3,1,3,-2}});
        for(int f=0;f<4;f++){double x=(f-1.5)*1.87;Fingers.Loft({{-2.25,.48,2.3,-8,x},{-1,.91,4.8-abs(x)*.42,-8,x},{.4,.91,4.2-abs(x)*.42,-8,x},{1,.15,2,-7,x}});}
        Fingers.Loft({{-1.6,.1,.1,-4,-d*4.},{0,1.45,3.95,-4,-d*4.},{1.5,.1,.1,-4,-d*4.}});Fingers.Draw(Hand,Skin[i]);
        V shoulder(d*w,-2,47),elbow(d*(w+4),-5,18),palm(d*15,-29,17);
        if(Walking){shoulder=V::ZeroVector;elbow=V(d*4.,2,-29);palm=V(d*3.,-5,-55);Hand->SetRelativeRotation(FRotator(0,0,-90));}
        Bend(U,shoulder,elbow);Bend(L,elbow,palm);Hand->SetRelativeLocation(palm);
        if(active){G.Upper=U;G.Lower=L;G.Hand=Hand;}
        if(!RailSeat&&!Walking){int k=d>0;Last.U[k]=U;Last.L[k]=L;Last.H[k]=Hand;}
    }return G;
}
Seated WheelGuest(AActor* A,V Feet,float Yaw,int Variant,bool Sitting){
    auto* Root=Node(A,A->GetRootComponent(),Feet);Root->SetRelativeRotation(FRotator(0,Yaw,0));
    Root->SetRelativeScale3D(V(.94)); Dress(A,Root,V(0,0,Sitting?61.:90.),Variant,false,false,Sitting);return Last;
}
Rig Rail(AActor* A,V Base,int i,bool Animate){return Dress(A,A->GetRootComponent(),Base,i,true,false,false,Animate);}
USceneComponent* Spawn(AActor* A,V Feet,float Yaw,int Variant){
    auto* Root=Node(A,A->GetRootComponent(),Feet);Root->SetRelativeRotation(FRotator(0,Yaw,0));Dress(A,Root,V(0,0,90),Variant%4,false,Variant>=100);return Root;
}
}
