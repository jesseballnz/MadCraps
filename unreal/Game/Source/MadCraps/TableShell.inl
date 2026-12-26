// Rounded-end casino shell swept around the felt: diamond-rubber back wall, chip
// channel, padded armrest, apron and legs. Offsets are centimetres outward from
// the inner wall, so betting spots, dice paths and rail guests keep their places.
static void Shell(ACrapsTableActor* T,UMaterialInterface* Oak,UMaterialInterface* Pad)
{
    struct At { FVector2D P,N; double S; };
    TArray<At> Path;
    // Inner wall is the playing-surface stadium: radius 57, ends centred at |x|=137.5.
    const double R=57, CX=137.5, HY=R;
    auto Add=[&](FVector2D P,FVector2D N){
        const double S=Path.IsEmpty()?0:Path.Last().S+FVector2D::Distance(P+N*9,Path.Last().P+Path.Last().N*9);
        Path.Add({P,N,S});
    };
    auto Line=[&](FVector2D A,FVector2D B,FVector2D N,int Count){ for(int i=0;i<Count;i++) Add(FMath::Lerp(A,B,double(i)/Count),N); };
    auto Arc=[&](double X,double From,double Sweep){
        const int Count=32;
        for(int i=0;i<Count;i++){
            const double A=FMath::DegreesToRadians(From+i*Sweep/Count);
            const FVector2D N(FMath::Cos(A),FMath::Sin(A));
            Add(FVector2D(X,0)+N*R,N);
        }
    };
    // Far side breaks at |x|=55 for the dealer bank. Travel stays clockwise.
    Line({CX,HY},{55,HY},{0,1},8); Line({55,HY},{-55,HY},{0,1},12); Line({-55,HY},{-CX,HY},{0,1},8);
    Arc(-CX,90,180); Line({-CX,-HY},{CX,-HY},{0,-1},28);
    Arc(CX,-90,180); Add({CX,HY},{0,1});

    struct Mesh {
        TArray<FVector> P,N; TArray<int32> I; TArray<FVector2D> UV;
        void Tri(FVector A,FVector B,FVector C,FVector Out,FVector2D U=FVector2D::ZeroVector,FVector2D V=FVector2D::ZeroVector,FVector2D W=FVector2D::ZeroVector){
            FVector Face=FVector::CrossProduct(C-A,B-A).GetSafeNormal();
            if((Face|Out)<0){ Swap(B,C); Swap(V,W); Face=-Face; }
            const int First=P.Num(); P.Append({A,B,C}); N.Append({Face,Face,Face}); UV.Append({U,V,W}); I.Append({First,First+1,First+2});
        }
        void Draw(AActor* Owner,UMaterialInterface* Mat,FLinearColor Tint){
            auto* M=NewObject<UProceduralMeshComponent>(Owner); M->SetupAttachment(Owner->GetRootComponent());
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            M->CreateMeshSection(0,P,I,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
            if(Mat) M->SetMaterial(0,Mat);
            else if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))){
                auto* D=UMaterialInstanceDynamic::Create(Base,M); D->SetVectorParameterValue(TEXT("Color"),Tint); M->SetMaterial(0,D);
            }
            M->RegisterComponent();
        }
    };
    auto Point=[&](const At& A,double D,double Z){ return FVector(A.P.X+A.N.X*D,A.P.Y+A.N.Y*D,Z); };
    // Profiles run from the felt side outward, so the visible face is to the left of travel.
    auto Sweep=[&](Mesh& M,std::initializer_list<FVector2D> Profile,bool OpenAtBank=false){
        const FVector2D* Q=Profile.begin();
        double Across=0;
        for(int k=0;k+1<int(Profile.size());k++){
            const FVector2D Step=Q[k+1]-Q[k]; const double Next=Across+Step.Size();
            for(int i=0;i+1<Path.Num();i++){
                const At& A=Path[i]; const At& B=Path[i+1];
                if(OpenAtBank && A.P.Y>0 && FMath::Abs((A.P.X+B.P.X)*.5)<55) continue;
                const FVector Out(-Step.Y*A.N.X,-Step.Y*A.N.Y,Step.X);
                const FVector2D U0(A.S/180,Across/17),U1(B.S/180,Across/17),V0(A.S/180,Next/17),V1(B.S/180,Next/17);
                const FVector a=Point(A,Q[k].X,Q[k].Y),b=Point(B,Q[k].X,Q[k].Y),c=Point(B,Q[k+1].X,Q[k+1].Y),d=Point(A,Q[k+1].X,Q[k+1].Y);
                M.Tri(a,b,c,Out,U0,U1,V1); M.Tri(a,c,d,Out,U0,V1,V0);
            }
            Across=Next;
        }
    };
    Mesh Rubber,Wood,Leather,Brass;
    Sweep(Rubber,{{0,-.5},{0,12.6}});
    // Moulded pyramid rubber: diamonds about 3.4 cm wide, in offset rows.
    const double Length=Path.Last().S;
    const int Around=FMath::RoundToInt(Length/3.4);
    const double W=Length/Around,H=2.5;
    auto Wall=[&](double S,double Z,double Out){
        S=FMath::Fmod(S+Length,Length); int i=0; while(i+2<Path.Num() && Path[i+1].S<S) i++;
        const double F=(S-Path[i].S)/FMath::Max(.001,Path[i+1].S-Path[i].S);
        const FVector2D P=FMath::Lerp(Path[i].P,Path[i+1].P,F),N=FMath::Lerp(Path[i].N,Path[i+1].N,F).GetSafeNormal();
        return FVector(P.X-N.X*Out,P.Y-N.Y*Out,Z);
    };
    for(int Row=0;Row<9;Row++) for(int k=0;k<Around;k++){
        const double S=(k+(Row%2)*.5)*W,Z=2.7+Row*H*.5*.95;
        const FVector Tip=Wall(S,Z,1.5),L=Wall(S-W*.5,Z,.05),Rt=Wall(S+W*.5,Z,.05),Up=Wall(S,Z+H*.5,.05),Down=Wall(S,Z-H*.5,.05);
        const FVector In=Wall(S,Z,1)-Wall(S,Z,0);
        Rubber.Tri(L,Up,Tip,In); Rubber.Tri(Up,Rt,Tip,In); Rubber.Tri(Rt,Down,Tip,In); Rubber.Tri(Down,L,Tip,In);
    }
    // Top ledge and the grooved players' chip channel.
    Sweep(Wood,{{0,12.6},{-.4,13.4},{.2,14.1},{1.6,14.1},{2.2,13.2},{10.4,13.2},{10.8,14.2},{11.4,13.6}});
    Sweep(Brass,{{.3,14.15},{1.4,14.15}});
    // Padded leather armrest.
    Sweep(Leather,{{11,13},{11.5,15.3},{12.8,16.8},{14.6,17.4},{16.4,17},{18.1,15.6},{19,13.4},{18.8,11.6},{17.6,10.6}},true);
    // Apron: moulding, brass bead, panelled skirt and lower lip.
    Sweep(Wood,{{17.6,10.8},{17,8},{17,-2},{18,-3},{17,-5},{15.5,-6},{15.5,-24},{17,-25},{17,-28},{13,-30},{2,-30}});
    Sweep(Brass,{{17.15,6.2},{17.7,5.6},{17.15,5}});
    Sweep(Brass,{{15.65,-21},{16.1,-21.6},{15.65,-22.2}});
    // Close the armrest where it stops beside the dealer bank.
    for(double X:{55.,-55.}){
        const At E{{X,HY},{0,1},0};
        const FVector2D Cap[]={{11,13},{12.8,16.8},{14.6,17.4},{16.4,17},{18.1,15.6},{19,13.4},{17.6,10.6}};
        for(int k=1;k<6;k++) Leather.Tri(Point(E,Cap[0].X,Cap[0].Y),Point(E,Cap[k].X,Cap[k].Y),Point(E,Cap[k+1].X,Cap[k+1].Y),FVector(X>0?-1:1,0,0));
    }
    Rubber.Draw(T,nullptr,FLinearColor(.004,.045,.028));
    Wood.Draw(T,Oak,FLinearColor(.14,.041,.016));
    Leather.Draw(T,Pad,FLinearColor(.026,.012,.009));
    Brass.Draw(T,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_AgedBrass.M_AgedBrass")),FLinearColor(.76,.43,.12));
    for(double X:{-150.,0.,150.}) for(double Sy:{-1.,1.}){
        const double Ax=FMath::Abs(X);
        const FVector2D Radial=Ax>CX?FVector2D(X>0?X-CX:X+CX,Sy*FMath::Sqrt(FMath::Max(0.,R*R-FMath::Square(Ax-CX)))).GetSafeNormal():FVector2D(0,Sy);
        const FVector2D Foot=(Ax>CX?FVector2D(X>0?CX:-CX,0):FVector2D(X,0))+Radial*(R+7);
        const double Xf=Foot.X,Y=Foot.Y;
        Part(T,{Xf,Y,-34},{19,19,10},FLinearColor::Black,true)->SetMaterial(0,Oak);
        Part(T,{Xf,Y,-61},{12,12,46},FLinearColor::Black,true)->SetMaterial(0,Oak);
        Part(T,{Xf,Y,-86},{16,16,6},FLinearColor(.45,.27,.08),true);
    }
}
