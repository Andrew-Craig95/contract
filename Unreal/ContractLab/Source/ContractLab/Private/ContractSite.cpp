#include "ContractSite.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
AContractSite::AContractSite(){
    auto* Root=CreateDefaultSubobject<USceneComponent>(TEXT("SiteOrigin"));SetRootComponent(Root);
    Ring=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CaptureArea"));Ring->SetupAttachment(Root);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);Ring->SetCastShadow(false);
    Terminal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));Terminal->SetupAttachment(Root);
    Terminal->SetCollisionEnabled(ECollisionEnabled::NoCollision);Terminal->SetCastShadow(false);
    Sign=CreateDefaultSubobject<UTextRenderComponent>(TEXT("SiteLabel"));Sign->SetupAttachment(Root);
    Sign->SetHorizontalAlignment(EHTA_Center);Sign->SetWorldSize(44.f);Sign->SetRelativeLocation(FVector(0,0,160));
}
void AContractSite::BeginPlay(){
    Super::BeginPlay();
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    Ring->SetStaticMesh(Cylinder);Ring->SetRelativeScale3D(FVector(CaptureRadius/50.f,CaptureRadius/50.f,.025f));
    Terminal->SetStaticMesh(Cube);Terminal->SetVisibility(false);Terminal->SetRelativeScale3D(FVector(.23f,.23f,.95f));Terminal->SetRelativeLocation(FVector(0,0,49));
    auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ContractArtV2/Materials/M_Target.M_Target"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if(M){Ring->SetMaterial(0,M);Terminal->SetMaterial(0,M);}
    Sign->SetText(FText::FromString(SiteIndex==0?TEXT("A / FREIGHT"):TEXT("B / CONTROL")));
}
