// Included inside House. All table coordinates are relative to PokerAt.
namespace PokerArt {
using Mesh = UStaticMeshComponent;
using Label = UTextRenderComponent;
const FLinearColor Ebony(.012,.009,.016), Wine(.125,.018,.033), Gold(.79,.48,.15),
    Ivory(.97,.94,.82), Navy(.009,.031,.09), Ruby(.69,.012,.035), Jade(.012,.205,.145);
static FRotator Flat(){ return FRotationMatrix::MakeFromXZ(FVector::UpVector,FVector::RightVector).Rotator(); }
static USceneComponent* Cluster(AActor* Owner,USceneComponent* Parent,FVector P){
    auto* Node=NewObject<USceneComponent>(Owner);
    Node->SetupAttachment(Parent); Node->SetRelativeLocation(P); Node->RegisterComponent();
    return Node;
}
static Mesh* Part(AActor* Owner,USceneComponent* Parent,FVector P,FVector D,FLinearColor C,bool Disc=false,double Angle=0){
    auto* M=Box(Owner,P,D,C,Disc);
    M->AttachToComponent(Parent,FAttachmentTransformRules::KeepRelativeTransform);
    if(Angle!=0) M->SetRelativeRotation(FRotator(0,Angle,0));
    M->SetCastShadow(false);
    return M;
}
struct PlayingCard {
    TWeakObjectPtr<USceneComponent> Base,Front,Back,Tag;
    TWeakObjectPtr<Label> Index,Small,Choice;
    TWeakObjectPtr<Mesh> Mark[5],Tab;
    int Last=-1;
    void Make(AActor* Owner,USceneComponent* Table,bool Hero,bool Rival){
        Last=-1;
        Base=Cluster(Owner,Table,FVector::ZeroVector);
        Front=Cluster(Owner,Base.Get(),FVector(0,0,.21));
        Part(Owner,Base.Get(),{.12,-.14,.035},{12.1,17.1,.06},Ebony);
        Part(Owner,Base.Get(),{0,0,.125},{12,17,.16},Ivory);
        Index=InkOn(Owner,Front.Get(),{-2.65,4.65,.06},Flat(),TEXT(""),6.4,FColor::Black);
        Small=InkOn(Owner,Front.Get(),{3.75,-6.1,.06},Flat(),TEXT(""),3.6,FColor::Black);
        for(int I=0;I<5;++I) Mark[I]=Part(Owner,Front.Get(),{0,0,0},{1,1,.02},Navy,I<3);
        if(Rival){
            Back=Cluster(Owner,Base.Get(),FVector(0,0,.21));
            Part(Owner,Back.Get(),{0,0,.02},{11,16,.03},Navy);
            Part(Owner,Back.Get(),{0,0,.05},{10,15,.02},Gold);
            Part(Owner,Back.Get(),{0,0,.08},{9.6,14.6,.02},Wine);
            for(int S:{-1,1}) Part(Owner,Back.Get(),{0,S*4.9,.11},{2,2,.02},Gold,false,45);
            Part(Owner,Back.Get(),{0,0,.11},{5.5,5.5,.02},Gold,false,45);
            Part(Owner,Back.Get(),{0,0,.14},{4.7,4.7,.02},Navy,false,45);
            InkOn(Owner,Back.Get(),{0,0,.18},Flat(),TEXT("M"),4,FColor(255,216,137));
        }
        if(Hero){
            Tag=Cluster(Owner,Base.Get(),{0,-8.5,.32});
            Tab=Part(Owner,Tag.Get(),{0,0,0},{11.9,3.9,.11},Jade);
            Choice=InkOn(Owner,Tag.Get(),{0,0,.09},Flat(),TEXT(""),2.95,FColor::White);
        }
        Base->SetVisibility(false,true);
    }
    void Show(Cards::Card C,FVector P,double Scale,bool Hidden,int Selection){
        if(!Base.IsValid()) return;
        const int Key=C.Rank+16*C.Suit+64*int(Hidden)+128*Selection;
        if(Key==Last && Base->GetRelativeLocation().Equals(P)) return;
        Last=Key;
        Base->SetRelativeLocation(P); Base->SetRelativeScale3D(FVector(Scale));
        const bool Active=C.Rank>=2 && C.Rank<=14;
        Base->SetVisibility(Active,true);
        if(!Active) return;
        if(Back.IsValid()) Back->SetVisibility(Hidden,true);
        Front->SetVisibility(!Hidden,true);
        if(Hidden) return;
        if(Tag.IsValid()){
            Tag->SetVisibility(Selection!=0,true);
            Choice->SetText(FText::FromString(Selection==2?TEXT("DROP"):TEXT("HOLD")));
            Tab->SetVectorParameterValueOnMaterials(TEXT("Color"),FVector(Selection==2?Ruby.R:Jade.R,Selection==2?Ruby.G:Jade.G,Selection==2?Ruby.B:Jade.B));
        }
        const bool Red=C.Suit==1 || C.Suit==2;
        const FString Value=C.Rank==10?TEXT("10"):FString::FromInt(C.Rank);
        const TCHAR* Courts[]={TEXT("J"),TEXT("Q"),TEXT("K"),TEXT("A")};
        for(Label* L:{Index.Get(),Small.Get()}){
            L->SetTextRenderColor(Red?FColor(191,12,32):FColor(9,16,30));
            L->SetText(FText::FromString(C.Rank>10?FString(Courts[C.Rank-11]):Value));
        }
        // Construct the pip from overlapping solids, independent of font glyph coverage.
        for(auto& M:Mark) M->SetVisibility(false);
        auto Shape=[&](int I,double X,double Y,double W,double H,double A=0.){
            auto* M=Mark[I].Get(); M->SetVisibility(true);
            M->SetRelativeLocation({X,Y-1,.025+.009*I});
            M->SetRelativeScale3D(FVector(W,H,.025)/100.);
            M->SetRelativeRotation(FRotator(0,A,0));
            M->SetVectorParameterValueOnMaterials(TEXT("Color"),FVector(Red?Ruby.R:Navy.R,Red?Ruby.G:Navy.G,Red?Ruby.B:Navy.B));
        };
        if(C.Suit==2) Shape(3,0,0,5.25,5.25,45);
        else {
            const int Dir=C.Suit==1?1:-1;
            Shape(0,-1.64,Dir*1.03,4,4); Shape(1,1.64,Dir*1.03,4,4);
            if(C.Suit==3) Shape(2,0,1.83,4,4);
            else Shape(3,0,-Dir*.48,4.55,4.55,45);
            if(Dir<0) Shape(4,0,-2.43,1.35,3.15);
        }
    }
};
static PlayingCard Hands[4][5],Community[5];
static TWeakObjectPtr<Label> Plates[3],Pool;
static TWeakObjectPtr<USceneComponent> Towers[5][3];
static void Letter(Label* L,const FString& S){
    if(L && L->Text.ToString()!=S) L->SetText(FText::FromString(S));
}
static FVector SeatPos(int S){ return FVector((S-2)*55.,S==2?34.:17.,66.08); }
static void RackAt(AActor* Owner,USceneComponent* Table,int S,FVector P){
    const FLinearColor Colors[]={Ruby,Navy,FLinearColor(.025,.39,.29)};
    if(S!=4){
        Part(Owner,Table,P,{20,8,.5},Gold);
        Part(Owner,Table,P+FVector(0,0,.24),{19.5,7.5,.25},Ebony);
    }
    for(int I=0;I<3;++I){
        auto* T=Cluster(Owner,Table,P+FVector((I-1)*6.2,0,S==4?0.:.38));
        Towers[S][I]=T;
        for(int J=0;J<7;++J){
            Part(Owner,T,{0,0,J+.5},{5.8,5.8,.98},Colors[I],true);
            Part(Owner,T,{0,0,J+.93},{5.84,5.84,.12},Ivory,true);
        }
        Part(Owner,T,{0,0,7.04},{5.8,5.8,.1},Colors[I],true);
        for(int J=0;J<6;++J){
            const double A=J*PI/3.;
            Part(Owner,T,{2.48*FMath::Cos(A),2.48*FMath::Sin(A),7.12},{.8,.74,.06},Ivory,false,J*60.);
        }
        Part(Owner,T,{0,0,7.14},{3.55,3.55,.08},Ivory,true);
        Part(Owner,T,{0,0,7.21},{2.8,2.8,.07},Colors[I],true);
        T->SetVisibility(false,true);
    }
}
} // PokerArt

static void BuildPoker(AActor* Root){
    using namespace PokerArt;
    auto* Table=Cluster(Root,Root->GetRootComponent(),PokerAt);
    auto Oval=[&](double W,double D,double Top,double H,FLinearColor C){
        return Box(Root,PokerAt+FVector(0,0,Top-H*.5),{W,D,H},C,true);
    };
    auto* Walnut=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Walnut.M_Walnut"));
    auto* Padding=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_Rail.M_Rail"));
    Oval(300,215,18,2,Wine)->SetMaterial(0,Padding); Oval(287,202,18.3,.35,Gold); Oval(284,199,18.6,.35,Ebony);
    for(int S:{-1,1}){
        Part(Root,Table,{S*59.,0,39},{23,38,41},Wine,true);
        Part(Root,Table,{S*59.,0,21},{31,47,4},Gold,true);
    }
    Oval(215,129,57,9,Ebony)->SetMaterial(0,Walnut); Oval(219,133,58,1.2,Gold); Oval(221,135,64,6.1,Wine)->SetMaterial(0,Padding);
    // Layered rim profiles stop below the cloth; the centre must stay unobstructed.
    Oval(224,138,64.5,1.1,Ebony); Oval(222,136,64.9,.5,Wine);
    Oval(219,133,65.1,.3,FLinearColor(.24,.04,.052)); Oval(216,130,65.25,.2,Wine);
    Oval(202,116,65.42,.2,Ebony); Oval(198,112,65.55,.17,Gold);
    Oval(195,109,65.72,.2,FLinearColor(.008,.115,.089));
    {
        auto* Print=Box(Root,PokerAt+FVector(0,0,66.1),{195,109,1},Wine);
        Print->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
        Print->SetRelativeScale3D(FVector(1.95,1.09,1));
        Print->SetRelativeRotation(FRotator(0,180,0));
        if(auto* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Table/M_PokerCloth.M_PokerCloth"))) Print->SetMaterial(0,Cloth);
        else UE_LOG(LogTemp,Error,TEXT("Missing poker cloth material"));
        Print->SetCastShadow(false);
    }
    for(int I=0;I<64;++I){
        const double A=I*PI/32.;
        Part(Root,Table,{105*FMath::Cos(A),62*FMath::Sin(A),65.32},{I%4?1.6:3.,.38,.12},Gold,false,
             FMath::RadiansToDegrees(FMath::Atan2(62*FMath::Cos(A),-105*FMath::Sin(A))));
    }
    for(int S=1;S<=3;++S){
        const int Side=S-2;
        const FVector Seat=SeatPos(S);
        if(auto* Guest=People::Spawn(Root,PokerAt+FVector(Side*96.,Side?53.:81.,-33),-Side*57,S)) Guest->SetRelativeScale3D(FVector(.94));
        Sit[S-1]=Sitter(); Sit[S-1].R=People::Last; Sit[S-1].Seed=S*1.7f;
        const FVector Plaque=Seat+FVector(0,9,0);
        Part(Root,Table,Plaque,{34,5.9,.25},Gold);
        Part(Root,Table,Plaque+FVector(0,0,.13),{33.5,5.4,.1},Ebony);
        Plates[S-1]=InkOn(Root,Table,Plaque+FVector(0,0,.23),Flat(),TEXT(""),4,FColor(255,222,148));
        RackAt(Root,Table,S,Side?FVector(Side*76.,-1,65.9):FVector(-30,35,65.9));
    }
    RackAt(Root,Table,0,{-48,-30,65.9}); RackAt(Root,Table,4,{0,13,66.06});
    Pool=InkOn(Root,Table,{0,20.4,66.07},Flat(),TEXT(""),4.3,FColor(255,228,157));
    for(int S=0;S<4;++S) for(auto& Card:Hands[S]) Card.Make(Root,Table,S==0,S!=0);
    for(auto& Card:Community) Card.Make(Root,Table,false,false);
    // Dealer puck and a lowball on a brass coaster.
    Part(Root,Table,{31,32,66.7},{11,11,1.8},Ebony,true);
    Part(Root,Table,{31,32,67.7},{10.6,10.6,.4},Ivory,true);
    InkOn(Root,Table,{31,32,68},Flat(),TEXT("D"),7,FColor(22,14,11));
    Part(Root,Table,{52,-28,66.2},{15,15,.85},Gold,true);
    Part(Root,Table,{52,-28,66.7},{14,14,.3},Ebony,true);
    Part(Root,Table,{52,-28,71.3},{10,10,9},FLinearColor(.33,.085,.012),true);
    Part(Root,Table,{52,-28,75.9},{10.3,10.3,.42},Ivory,true);
    Part(Root,Table,{52,-28,76.14},{9.35,9.35,.12},FLinearColor(.66,.19,.018),true);
    for(int I:{-1,1}) Part(Root,Table,{52+I*1.94,-28+I*.8,76.5},{3,3,1.1},FLinearColor(.81,.66,.46),false,I*23.);
    auto* Light=NewObject<UPointLightComponent>(Root); Light->SetupAttachment(Table);
    Light->SetRelativeLocation({0,-8,160}); Light->SetLightColor(FLinearColor(1,.88,.72));
    Light->SetIntensity(1400); Light->SetAttenuationRadius(420); Light->SetCastShadows(false); Light->RegisterComponent();
}

static void PaintPoker(const Poker::Game& G){
    using namespace PokerArt;
    const int Count=G.Kind==0?2:G.Kind==1?4:5;
    for(int S=0;S<4;++S){
        if(S){
            const FString Move=G.Folded[S]?FString(TEXT("FOLD")):FString(UTF8_TO_TCHAR(G.Action[S].c_str())).ToUpper();
            Letter(Plates[S-1].Get(),Move.Left(14));
        }
        for(int I=0;I<5;++I){
            const int Pick=!S && G.Stage==5?(G.Discard[I]?2:1):0;
            const double Offset=I-(Count-1)*.5;
            const FVector P=S?SeatPos(S)+FVector(Offset*8.1,0,0):FVector(Offset*13.,-30,66.06);
            const bool Dealt=G.Stage!=0 && I<Count && !G.Folded[S];
            Hands[S][I].Show(Dealt?G.Hand[S][I]:Cards::Card{},P,S?.63:1.,S && !G.Reveal,Pick);
        }
    }
    for(int I=0;I<5;++I){
        const bool FaceUp=G.Stage && G.Kind!=2 && I<G.Visible;
        Community[I].Show(FaceUp?G.Board[I]:Cards::Card{},FVector((I-2)*12.5,-3,66.06),.95,false,0);
    }
    Letter(Pool.Get(),G.Pot>0?FString::Printf(TEXT("POT  $%d"),G.Pot):FString());
    for(int S=0;S<5;++S) for(int I=0;I<3;++I){
        if(auto* T=Towers[S][I].Get()){
            const float Amount=S==4?float(G.Pot):G.Stack[S];
            const float Unit=S==4?35.f:310.f;
            const float Height=FMath::Clamp((Amount-I*Unit)/Unit,.16f,1.f);
            const bool Show=Amount>I*Unit;
            if(T->IsVisible()!=Show) T->SetVisibility(Show,true);
            T->SetRelativeScale3D(FVector(1,1,Height));
        }
    }
}
