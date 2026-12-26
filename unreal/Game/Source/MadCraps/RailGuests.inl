// Positions are table-local centimetres. Each hand releases a stack over the rail.
void Crowd::Build(ACrapsTableActor* T){
    const FLinearColor Ivory(.87,.79,.65);
    const FVector SeatAt[4]={{92,-96,0},{122,96,0},{-92,-96,0},{-122,96,0}};
    for(int i=0;i<4;i++){
        auto& G=People[i]; const double Side=i<2?1.:-1.;
        G.Base=SeatAt[i];
        const double Toward=G.Base.Y>0?-1.:1.;
        const auto Accent=SeatColor(i);
        auto Rig=::People::Rail(T,G.Base,i);
        G.Upper=Rig.Upper; G.Lower=Rig.Lower; G.Hand=Rig.Hand; G.Head=Rig.Head;
        if(Toward>0) Rig.Hand->SetRelativeRotation(FRotator(0,180,0));
        G.Shoulder=G.Base+FVector(-Side*(i%2?16:19),Toward*2,47);
        G.Rest=G.Base+FVector(-Side*14,Toward*29,17);
        if(i%2){
            const FVector Cup=G.Base+FVector(Side*23,Toward*32,13.6);
            Part(T,Cup+FVector(0,0,3.7),{6,6,7.4},FLinearColor(.29,.105,.023),true);
            for(double z:{.5,7.4})Part(T,Cup+FVector(0,0,z),{6.25,6.25,.5},Ivory,true);
        }
        for(int k=0;k<3;k++) for(int j=0;j<5+k*2;j++) Part(T,G.Base+FVector(Side*(k*5-5),Toward*30,13.6+j*.85),{4.6,4.6,.8},j%3?Accent:Ivory,true);
    }
    // Dealers and the boxman stand behind the bank. The stickman is offset to one end of the player rail.
    ::People::Rail(T,FVector(-40,92,0),0,false);
    ::People::Rail(T,FVector(40,92,0),1,false);
    ::People::Rail(T,FVector(0,135,0),3,false);
    ::People::Rail(T,FVector(-148,-96,0),2,false);
    const FVector Grip(-163,-62,19),Tip(-172,-11,9);
    auto* Stick=Part(T,(Grip+Tip)*.5,{1.4,1.4,(Tip-Grip).Size()},FLinearColor(.42,.2,.06),true);
    Stick->SetRelativeRotation(FRotationMatrix::MakeFromZ(Tip-Grip).Rotator());
    Part(T,Tip+FVector(0,0,-3),{1.4,1.4,7},FLinearColor(.42,.2,.06),true);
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
        const double Away=G.Base.Y>0?1.:-1.;
        const FVector Elbow=(G.Shoulder+Palm)*.5+FVector(-Side*10,Away*8*(1-Reach),-13+Reach*12);
        ::People::Bend(G.Upper.Get(),G.Shoulder,Elbow); ::People::Bend(G.Lower.Get(),Elbow,Palm);
        G.Hand->SetRelativeLocation(Palm);
        G.Head->SetRelativeRotation(FRotator(0,-Side*14+6*FMath::Sin(Age*.61+i),7+Reach*9+2*FMath::Sin(Age*.87+i)));
    }
    return Clicks;
}
