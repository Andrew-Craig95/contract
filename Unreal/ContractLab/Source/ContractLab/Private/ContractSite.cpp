#include "ContractSite.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
AContractSite::AContractSite(){
    auto* Root=CreateDefaultSubobject<USceneComponent>(TEXT("SiteOrigin"));SetRootComponent(Root);
    Ring=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CaptureArea"));Ring->SetupAttachment(Root);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);Ring->SetCastShadow(false);Ring->SetVisibility(false);
    Terminal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));Terminal->SetupAttachment(Root);
    Terminal->SetCollisionEnabled(ECollisionEnabled::NoCollision);Terminal->SetCastShadow(false);Terminal->SetVisibility(false);
    RingMarks=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BoundaryMarkings"));RingMarks->SetupAttachment(Root);
    RingMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);RingMarks->SetCastShadow(false);RingMarks->SetCanEverAffectNavigation(false);
    Sign=CreateDefaultSubobject<UTextRenderComponent>(TEXT("SiteLabel"));Sign->SetupAttachment(Root);
    Sign->SetHorizontalAlignment(EHTA_Center);Sign->SetVerticalAlignment(EVRTA_TextCenter);Sign->SetWorldSize(72.f);
    Sign->SetRelativeLocation(FVector(0,0,3));Sign->SetRelativeRotation(FRotator(90,0,0));
    Sign->SetTextRenderColor(FColor(231,191,99));Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AContractSite::OnConstruction(const FTransform& Transform){
    Super::OnConstruction(Transform);RefreshMarker();
}
void AContractSite::BeginPlay(){
    Super::BeginPlay();RefreshMarker();
}
void AContractSite::RefreshMarker(){
    // An instanced, low-profile dashed capture perimeter rather than a huge
    // solid-colour disc. Preserve the old components for existing saved levels.
    Ring->SetVisibility(false);Terminal->SetVisibility(false);RingMarks->ClearInstances();
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(Cube){
        RingMarks->SetStaticMesh(Cube);
        const float Radius=FMath::Max(1.f,CaptureRadius),R=FMath::Max(1.f,Radius-2.f);
        constexpr int32 Segments=40;
        for(int32 I=0;I<Segments;++I){
            const float Angle=2.f*PI*I/Segments;
            const FVector Pos(FMath::Cos(Angle)*R,FMath::Sin(Angle)*R,1.f);
            const FRotator Rot(0,Angle*180.f/PI+90.f,0);
            const float Len=2.f*PI*R/Segments*.72f;
            RingMarks->AddInstance(FTransform(Rot,Pos,FVector(Len/100.f,.035f,.012f)),false);
        }
    }
    if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ContractArtV2/Materials/M_Target.M_Target"),nullptr,LOAD_NoWarn|LOAD_Quiet))RingMarks->SetMaterial(0,M);
    Sign->SetText(FText::FromString(SiteIndex==0?TEXT("A"):TEXT("B")));
    Sign->SetWorldSize(72.f);Sign->SetRelativeLocation(FVector(0,0,3));Sign->SetRelativeRotation(FRotator(90,0,0));
}
