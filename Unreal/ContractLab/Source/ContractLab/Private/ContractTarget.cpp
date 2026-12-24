#include "ContractTarget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

AContractTarget::AContractTarget(){
    bReplicates=true;SetReplicatingMovement(true);
    PrimaryActorTick.bCanEverTick=true;
    Torso=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Torso"));
    SetRootComponent(Torso);
    Torso->SetRelativeScale3D(FVector(.28f,.46f,.94f));
    Torso->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Torso->SetCollisionResponseToAllChannels(ECR_Ignore);
    Torso->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Head=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
    Head->SetupAttachment(Torso);
    Head->SetUsingAbsoluteScale(true);
    Head->SetRelativeLocation(FVector(0,0,65/.94f));
    Head->SetWorldScale3D(FVector(.29f));
    Head->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Head->SetCollisionResponseToAllChannels(ECR_Ignore);
    Head->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Head->ComponentTags.Add(TEXT("Head"));
}
void AContractTarget::BeginPlay(){
    Super::BeginPlay();Origin=GetActorLocation();
    Torso->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Head->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ContractArtV2/Materials/M_Target.M_Target"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if(M){Torso->SetMaterial(0,M);Head->SetMaterial(0,M);}
}
void AContractTarget::Tick(float Dt){
    Super::Tick(Dt);
    if(HasAuthority()&&bMoving&&Health>0){Angle+=Dt*1.6f;SetActorLocation(Origin+FVector(0,FMath::Sin(Angle)*Travel,0));}
}
float AContractTarget::TakeDamage(float Amount,const FDamageEvent&,AController*,AActor*){
    if(!HasAuthority()||Health<=0||Amount<=0)return 0;
    float Actual=FMath::Min(Health,Amount);Health-=Actual;
    if(Health<=0){OnRep_Health();if(!bDrill)GetWorldTimerManager().SetTimer(Reset,this,&AContractTarget::Restore,.65f,false);}
    ForceNetUpdate();return Actual;
}
void AContractTarget::OnRep_Health(){
    bool bUp=Health>0.f;
    Torso->SetVisibility(bUp);Head->SetVisibility(bUp);
    Torso->SetCollisionEnabled(bUp?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    Head->SetCollisionEnabled(bUp?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
}
void AContractTarget::ResetDrill(bool Active){
    if(!HasAuthority())return;
    GetWorldTimerManager().ClearTimer(Reset);
    bDrill=Active;Angle=0;SetActorLocation(Origin);Restore();
}
void AContractTarget::Restore(){Health=100.f;OnRep_Health();ForceNetUpdate();}
void AContractTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AContractTarget,Health);
}
