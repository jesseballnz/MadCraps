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
    void Draw(USceneComponent* Parent,C Tint,int Fabric=-1){
        if(!I.Num())return;
        N.Init(V::ZeroVector,P.Num());for(int k=0;k<I.Num();k+=3){int a=I[k],b=I[k+1],c=I[k+2];V D=V::CrossProduct(P[c]-P[a],P[b]-P[a]);N[a]+=D;N[b]+=D;N[c]+=D;}
        for(auto& D:N)D.Normalize();
        auto* M=NewObject<UProceduralMeshComponent>(Parent->GetOwner());M->SetupAttachment(Parent);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TArray<FVector2D> UV;
        if(Fabric>=0)for(auto Q:P)UV.Add(FVector2D((Q.X+.43*Q.Y)/16.,Q.Z/16.));
        M->CreateMeshSection(0,P,I,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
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
    Surface Face,Lips,Scalp,Eye,Iris,Brows;
    for(auto& Q:HeadPoints){V p(Q[0]*.01,Q[1]*.01,Q[2]*.01);Face.P.Add(p);}
    Lips.P=Face.P;
    for(auto& F:HeadFaces){V p=(Face.P[F[0]]+Face.P[F[1]]+Face.P[F[2]])/3.;
        bool lip=p.Y<-14.3 && FMath::Square(p.X/2.65)+FMath::Square((p.Z-6.9)/.88)<1;
        (lip?Lips:Face).Tri(F[0],F[1],F[2]);}
    Face.Draw(H,Skin[i]);Lips.Draw(H,i%2?C(.32,.042,.034):C(.29,.087,.065));
    for(double x:{-3.07,3.07}){
        Eye.Loft({{12.6,.1,.1,-12.6,x},{13.3,1.16,1.23,-12.6,x},{13.88,1.32,1.45,-12.6,x},{14.5,1.15,1.22,-12.6,x},{15.2,.1,.1,-12.6,x}});
        Iris.Loft({{13.18,.02,.02,-13.94,x},{13.56,.56,.16,-13.94,x},{14.1,.6,.18,-13.94,x},{14.44,.04,.02,-13.94,x}});
        Brows.Loft({{15.36,1.74,.19,-14.13,x},{15.65,2.04,.32,-14.12,x},{15.94,1.3,.12,-14.1,x}});
    }
    Eye.Draw(H,C(.57,.49,.41));Iris.Draw(H,C(.026,.016,.01));Brows.Draw(H,Hair[i]);
    // Hairline follows the temples, ears and nape rather than a separate hat.
    for(int r=0;r<=14;r++)for(int j=0;j<64;j++){
        double a=2*PI*j/64,front=FMath::Max(0.,-sin(a)),u=r/14.;
        double end=(i%2?-6.:7.)+(i%2?25.:12.)*FMath::SmoothStep(.22,.84,front)+.32*sin(5*a+i);
        double z=end+(27.9-end)*u;
        double rad=sqrt(FMath::Max(.0001,1-FMath::Square(FMath::Max(0.,z-16.)/11.91)));
        double strand=1+.018*cos(19*a+u*3)+.035*sin(3*a+i);
        int k=Scalp.P.Add(V(8.65*rad*cos(a)*strand-1.1*u*u,5.7*-1+11.26*rad*sin(a)*strand,z));
        if(r){int b=j==63?k-63:k+1;Scalp.Tri(k-64,b-64,b);Scalp.Tri(k-64,b,k);}
    }
    Scalp.Draw(H,Hair[i]);
    H->SetRelativeScale3D(V(i%2?.96:1.08,1.,i==2?.97:1.));
}
void Bend(USceneComponent* M,V A,V B){M->SetRelativeLocationAndRotation(A,FRotationMatrix::MakeFromZ(B-A).Rotator()); M->SetRelativeScale3D(V(1,1,(B-A).Size()/30.));}
Seated Last;
static Rig Dress(AActor* A,USceneComponent* Root,V Base,int i,bool RailSeat,bool Walking=false){
    Rig G;double side=i<2?1.:-1.; double w=i%2?16.:19.;
    auto* Body=Node(A,Root,Base);Surface Coat,Shirt,Trim;
    Coat.Loft({{-16,15,10},{-9,16,11},{10,w*.79,10},{28,w*.92,12,-1},{43,w,12,-2},{49,w+1,10,-2},{52,w-2,8,-2},{55,7,6,-2},{55.2,0,0,-2}});Coat.Draw(Body,Suit[i],i);
    Shirt.Loft({{24,.12,.15,-12.9},{39,4,1.35,-13.8},{48,6,2.2,-12},{54,6,3,-7},{57,5,4,-4}});Shirt.Draw(Body,i%2?C(.065,.024,.02):C(.78,.75,.66));
    for(int d:{-1,1}){
        Trim.Loft({{22,.1,.1,-12.4,d*1.},{38,2.4,.86,-13.4,d*6.},{46,3.2,1.16,-12.6,d*8.},{49,1.8,1.27,-11.8,d*7.},{53,2.2,1.8,-8,d*7.},{55,.1,.1,-6,d*6.}});
        auto* Hip=Node(A,Body,V::ZeroVector);Hip->ComponentTags.Add(d>0?TEXT("StrideR"):TEXT("StrideL"));
        Surface Pants; Pants.Loft({{-90,5.6,8,-4,d*10.},{-85,5.5,7,-2,d*10.},{-52,6.3,7,0,d*10.},{-26,7.5,9,0,d*8.},{-6,8,10,0,d*8.}});
        Pants.Draw(Hip,C(.018,.019,.023),i);
    }Trim.Draw(Body,Suit[i]*1.65f,i);
    G.Head=Node(A,Body,V(0,-1,55));Portrait(G.Head,i);
    if(!RailSeat&&!Walking){Last=Seated();Last.Body=Body;Last.Head=G.Head;Last.W=w;}
    for(int d:{-1,1}){
        bool active=RailSeat && d==-side;auto* Parent=active?Root:Body;
        if(Walking){
            Parent=Node(A,Body,V(d*w,-2,47));
            Parent->ComponentTags.Add(d>0?TEXT("SwingR"):TEXT("SwingL"));
        }
        auto* U=Node(A,Parent,V::ZeroVector);auto* L=Node(A,Parent,V::ZeroVector);auto* Hand=Node(A,Parent,V::ZeroVector);
        Surface Upper,Lower,Cuff,Fingers;
        Upper.Loft({{-5,.2,.2},{-3,4.7,4.7},{1,6.5,6.5},{12,6.2,6.2},{25,5.1,5.1},{30,5.3,5.3},{34,.1,.1}});Upper.Draw(U,Suit[i],i);
        Lower.Loft({{-4,.1,.1},{0,5.2,5.2},{7,5.35,5.35},{24,4.1,4.1},{28,4,4},{28.1,0,0}});Lower.Draw(L,Suit[i],i);
        Cuff.Loft({{27,3.7,3.7},{29.4,3.6,3.6},{29.5,0,0}});Cuff.Draw(L,C(.68,.62,.52));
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
Rig Rail(AActor* A,V Base,int i){return Dress(A,A->GetRootComponent(),Base,i,true);}
USceneComponent* Spawn(AActor* A,V Feet,float Yaw,int Variant){
    auto* Root=Node(A,A->GetRootComponent(),Feet);Root->SetRelativeRotation(FRotator(0,Yaw,0));Dress(A,Root,V(0,0,90),Variant%4,false,Variant>=100);return Root;
}
}
