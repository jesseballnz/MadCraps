// Positions are table-local centimetres. Each hand releases a stack over the rail.
void Crowd::Build(ACrapsTableActor* T){
    const FLinearColor Skin[]={{.54,.26,.146},{.86,.51,.32},{.29,.12,.069},{.71,.39,.25}};
    const FLinearColor Hair[]={{.044,.022,.012},{.39,.145,.047},{.23,.22,.21},{.026,.014,.012}};
    const FLinearColor Ink(.012,.009,.009),Ivory(.87,.79,.65),Gold(.8,.48,.13);
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    for(int i=0;i<4;i++){
        auto& G=People[i]; const double Side=i<2?1.:-1.;
        const double H=i==0?84:i==1?76:i==2?81:73;
        const double W=i%2?38:45;
        G.Base=FVector((i%2?77:138)*Side,118,0);
        const auto S=Skin[i],B=Hair[i],Accent=SeatColor(i),Coat=Accent*.17f;
        auto Oval=[&](FVector P,FVector Size,FLinearColor C,USceneComponent* Parent=nullptr){
            auto* M=Part(T,G.Base+P,Size,C); M->SetStaticMesh(Sphere);
            if(Parent){M->AttachToComponent(Parent,FAttachmentTransformRules::KeepWorldTransform);M->SetAbsolute(false,false,true);M->SetWorldScale3D(Size/100.);}
            return M;
        };
        Oval({0,0,5},{W-5,25,61},Ink);
        Oval({0,-2,H-48},{W,28,61},Coat);
        Oval({0,-4,H-32},{W+3,27,26},Coat);
        Oval({0,-13,H-39},{18,7,31},i%2?S:Ivory);
        for(int k:{-1,1}){
            Oval({k*11.,-14,H-41},{10,6,35},Coat)->SetRelativeRotation(FRotator(k*13,0,0));
            Oval({k*8.,-14,H-31},{6,5,16},Accent*.55f)->SetRelativeRotation(FRotator(k*27,0,0));
        }
        Oval({0,-6,H-21},{12,13,21},S);
        auto* Head=Oval({0,-8,H-8},{18,19,23},S); G.Head=Head;
        auto Face=[&](double X,double Y,double Z,FVector Size,FLinearColor C){return Oval({X,Y,H+Z},Size,C,Head);};
        Face(0,-11,-13,{15,14,15},S);
        Face(0,-6,-1,{19.8,20,11},B);
        Face(0,-1,i%2?-13:-6,{20,13,i%2?37.:18.},B);
        for(int k:{-1,1}){
            Face(k*8.8,-8,-10,{3.2,4,6},S);
            Face(k*3.65,-16.75,-9,{3.65,1.35,1.45},Ivory);
            Face(k*3.55,-17.31,-9.1,{1.55,.76,1.48},Ink);
            Face(k*3.7,-16.6,-7.15,{4.65,1.2,.8},B);
            if(i%2){ Face(k*9,-6,-11,{4,12,27},B);Face(k*9,-10,-13,{1.4,1.4,2.7},Gold); }
            if(i==2) Face(k*3.75,-17.55,-9,{7.2,1.25,4.8},Ink);
        }
        if(i==2) Face(0,-18,-9,{4,1,.6},Gold);
        if(i==0) Face(0,-12,-17,{15,12,9},B);
        Face(0,-17.4,-11,{3.1,4.3,5.2},S);
        Face(0,-18,-15,{5.6,1.1,1},FLinearColor(.24,.046,.032));
        Face(i==1?3:-3,-12,-2,{14,11,8},B);
        G.Shoulder=G.Base+FVector(-Side*W*.41,-6,H-31);
        G.Rest=G.Base+FVector(-Side*12,-29,20);
        G.Upper=Oval({0,0,0},{14,14,35},Coat); G.Lower=Oval({0,0,0},{10,10,32},S);
        G.Hand=Oval({0,0,0},{10,15,5},S);
        for(int f=0;f<4;f++){
            auto* Finger=Oval({(f-1.5)*2.12,-7,-.6},{2.1,8.-FMath::Abs(f-1.5),2.6},S,G.Hand.Get()); (void)Finger;
        }
        auto* Cuff=Oval({0,6,0},{11,5,7},Accent,G.Hand.Get());(void)Cuff;
        const FVector Elbow(Side*24,-5,18),Other(Side*13,-28,18);
        auto Segment=[&](FVector A,FVector D,double R,FLinearColor C){Oval((A+D)*.5,{R,R,(D-A).Size()+7},C)->SetRelativeRotation(FRotationMatrix::MakeFromZ(D-A).Rotator());};
        Segment({Side*W*.4,-5,H-31},Elbow,14,Coat); Segment(Elbow,Other,10,S);
        Oval(Other,{10,15,6},S);
        for(int k=0;k<3;k++) for(int j=0;j<5+k*2;j++) Part(T,G.Base+FVector(Side*(k*5-5),-30,13.6+j*.85),{4.6,4.6,.8},j%3?Accent:Ivory,true);
    }
    Update(0);
}
int Crowd::Update(float Dt,bool Finish){
    Age+=Dt; Clock=Finish?100.f:Clock+Dt;
    int Clicks=0;
    for(int i=0;i<4;i++){
        auto& G=People[i]; if(!G.Hand.IsValid()) continue;
        const double Side=i<2?1.:-1.;
        FVector Palm=G.Rest; double Reach=0;
        for(auto& M:G.Moves){
            if(!M.Mesh.IsValid()) continue;
            const float t=Clock-M.Start;
            if(t<0){M.Mesh->SetVisibility(false);continue;}
            const FVector Delta=M.Target-G.Rest;
            const FVector Release=G.Rest+FVector(Delta.X,Delta.Y,0).GetClampedToMaxSize(31.)+FVector(0,0,-7);
            const double u=FMath::SmoothStep(0.,.31,double(t));
            const double v=FMath::Clamp((t-.31)/.39,0.,1.);
            const FVector Carry=FMath::Lerp(G.Rest,Release,u)+FVector(0,0,9*FMath::Sin(PI*u));
            const FVector P=FMath::Lerp(Carry,M.Target+FVector(0,0,3),1-(1-v)*(1-v));
            M.Mesh->SetVisibility(true); M.Mesh->SetRelativeLocation(P-FVector(0,0,3));
            if(t<.61){Reach=u*(1-FMath::SmoothStep(.31,.61,double(t)));Palm=FMath::Lerp(Carry,G.Rest,FMath::SmoothStep(.31,.61,double(t)));}
            if(t>=.7 && M.Sound){Clicks|=1<<i;M.Sound=false;}
        }
        G.Moves.RemoveAll([&](const Motion& M){return Clock-M.Start>=.7;});
        const FVector Elbow=(G.Shoulder+Palm)*.5+FVector(-Side*10,8*(1-Reach),-13+Reach*12);
        auto Arm=[](UStaticMeshComponent* M,FVector A,FVector B,double R){M->SetRelativeLocationAndRotation((A+B)*.5,FRotationMatrix::MakeFromZ(B-A).Rotator());M->SetRelativeScale3D(FVector(R,R,(B-A).Size()+7)/100.);};
        Arm(G.Upper.Get(),G.Shoulder,Elbow,14);Arm(G.Lower.Get(),Elbow,Palm,10);
        G.Hand->SetRelativeLocation(Palm);
        G.Head->SetRelativeRotation(FRotator(0,-Side*19+5*FMath::Sin(Age*1.2+i),8+Reach*10+2*FMath::Sin(Age*2+i)));
    }
    return Clicks;
}
