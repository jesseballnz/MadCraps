#include "People.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace People {
static void Paint(USkinnedMeshComponent* Mesh, UMaterialInterface* Skin, UMaterialInterface* Eye, UMaterialInterface* Teeth, UMaterialInterface* Lash, FLinearColor Tone){
    if(!Mesh) return;
    const int N=Mesh->GetNumMaterials();
    for(int i=0;i<N;i++){
        const FString Slot=Mesh->GetMaterialSlotNames().IsValidIndex(i)?Mesh->GetMaterialSlotNames()[i].ToString():FString();
        const FString Name=Slot.ToLower();
        UMaterialInterface* Pick=Skin;
        if(Name.Contains(TEXT("eye"))) Pick=Eye?Eye:Skin;
        else if(Name.Contains(TEXT("teeth"))||Name.Contains(TEXT("saliva"))||Name.Contains(TEXT("cartilage"))) Pick=Teeth?Teeth:Skin;
        else if(Name.Contains(TEXT("lash"))) Pick=Lash?Lash:Skin;
        if(!Pick) continue;
        auto* Mid=UMaterialInstanceDynamic::Create(Pick, Mesh);
        if(!Mid){ Mesh->SetMaterial(i,Pick); continue; }
        Mid->SetVectorParameterValue(TEXT("Color"), Tone);
        Mid->SetVectorParameterValue(TEXT("Basecolor Face Frontal Main"), Tone);
        Mesh->SetMaterial(i, Mid);
    }
}
static void Cloth(AActor* Owner, USceneComponent* Body, FName Bone, FVector Loc, FVector Size, FLinearColor Color, bool Round){
    auto* M=NewObject<UStaticMeshComponent>(Owner);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Round?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
    M->SetRelativeLocation(Loc);
    M->SetRelativeScale3D(Size/100.f);
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        if(auto* Mat=M->CreateDynamicMaterialInstance(0, Base)) Mat->SetVectorParameterValue(TEXT("Color"), Color);
    M->SetCastShadow(true);
    M->RegisterComponent();
}
USceneComponent* Spawn(AActor* Owner, FVector Feet, float Yaw, int Variant){
    if(!Owner) return nullptr;
    auto* BodyMesh=LoadObject<USkeletalMesh>(nullptr, TEXT("/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body.SKM_Body"));
    auto* FaceMesh=LoadObject<USkeletalMesh>(nullptr, TEXT("/MetaHumanCharacter/Face/SKM_Face.SKM_Face"));
    auto* Skin=LoadObject<UMaterialInterface>(nullptr, TEXT("/MetaHumanCharacter/Lookdev_UHM/Skin/Materials/MI_skin_unified_MH_preset.MI_skin_unified_MH_preset"));
    auto* Eye=LoadObject<UMaterialInterface>(nullptr, TEXT("/MetaHumanCharacter/Lookdev_UHM/Eye/Materials/MI_eye_eyeball_unified_MH_preset.MI_eye_eyeball_unified_MH_preset"));
    auto* Teeth=LoadObject<UMaterialInterface>(nullptr, TEXT("/MetaHumanCharacter/Lookdev_UHM/Teeth/Materials/MI_teeth_unified_MH_preset.MI_teeth_unified_MH_preset"));
    auto* Lash=LoadObject<UMaterialInterface>(nullptr, TEXT("/MetaHumanCharacter/Materials/M_Eyelashes_Cards.M_Eyelashes_Cards"));
    if(!BodyMesh || !FaceMesh){
        UE_LOG(LogTemp, Error, TEXT("HUMAN_MISSING body=%d face=%d"), BodyMesh!=nullptr, FaceMesh!=nullptr);
        return nullptr;
    }
    auto* Root=NewObject<USceneComponent>(Owner);
    Root->SetupAttachment(Owner->GetRootComponent());
    Root->SetRelativeLocation(Feet);
    Root->SetRelativeRotation(FRotator(0,Yaw,0));
    Root->RegisterComponent();
    auto* Body=NewObject<UPoseableMeshComponent>(Owner);
    Body->SetupAttachment(Root);
    Body->SetSkinnedAssetAndUpdate(BodyMesh);
    Body->SetForcedLOD(1);
    Body->SetRelativeScale3D(FVector(0.94f+0.03f*(Variant%3)));
    Body->SetCastShadow(false);
    Body->SetVisibility(false);
    Body->RegisterComponent();
    auto* Face=NewObject<UPoseableMeshComponent>(Owner);
    Face->SetSkinnedAssetAndUpdate(FaceMesh);
    Face->SetForcedLOD(1);
    Face->SetupAttachment(Root);
    Face->SetRelativeLocation(FVector(0,0,0));
    Face->SetRelativeRotation(FRotator(0,0,0));
    Face->SetRelativeScale3D(FVector(1));
    Face->SetCastShadow(true);
    Face->RegisterComponent();
    const FLinearColor Tones[]={
        FLinearColor(.55f,.34f,.24f), FLinearColor(.79f,.58f,.42f),
        FLinearColor(.36f,.20f,.13f), FLinearColor(.66f,.42f,.30f)
    };
    const FLinearColor Tone=Tones[Variant%4];
    auto* Flat=LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto Tint=[&](USkinnedMeshComponent* Mesh, FLinearColor Color){
        if(!Mesh||!Flat) return;
        for(int i=0;i<Mesh->GetNumMaterials();i++){
            auto* Mid=UMaterialInstanceDynamic::Create(Flat, Mesh);
            Mid->SetVectorParameterValue(TEXT("Color"), Color);
            Mesh->SetMaterial(i, Mid);
        }
    };
    Tint(Body, FLinearColor(.05f,.045f,.04f));
    Paint(Face, Skin?Skin:Flat, Eye, Teeth, Lash, Tone);
    if(!Skin) Tint(Face, Tone);
    const FLinearColor Suit[]={
        FLinearColor(.04f,.05f,.08f), FLinearColor(.10f,.02f,.03f),
        FLinearColor(.02f,.07f,.06f), FLinearColor(.16f,.12f,.08f)
    };
    const FLinearColor Wool=Suit[Variant%4];
    Cloth(Owner, Root, NAME_None, {0,0,100}, {42,24,36}, Wool, false);
    Cloth(Owner, Root, NAME_None, {0,0,64}, {36,22,40}, Wool, false);
    Cloth(Owner, Root, NAME_None, {-9,0,30}, {16,16,44}, Wool, true);
    Cloth(Owner, Root, NAME_None, {9,0,30}, {16,16,44}, Wool, true);
    Cloth(Owner, Root, NAME_None, {-22,0,100}, {12,12,36}, Wool, true);
    Cloth(Owner, Root, NAME_None, {22,0,100}, {12,12,36}, Wool, true);
    const FVector HeadAt=Body->GetBoneLocation(TEXT("head"), EBoneSpaces::ComponentSpace);
    UE_LOG(LogTemp, Display, TEXT("HUMAN_READY slots=%d bones=%d head=%s"), Face->GetNumMaterials(), Body->GetNumBones(), *HeadAt.ToString());
    return Root;
}
}
