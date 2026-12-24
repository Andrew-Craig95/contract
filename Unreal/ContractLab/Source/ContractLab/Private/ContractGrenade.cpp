#include "ContractGrenade.h"
#include "ContractCharacter.h"
#include "ContractCombatRules.h"
#include "ContractGame.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Engine/DamageEvents.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
AContractGrenade::AContractGrenade(){
    bReplicates=true;SetReplicatingMovement(true);SetNetUpdateFrequency(30.f);
    Collision=CreateDefaultSubobject<USphereComponent>(TEXT("GrenadeCollision"));SetRootComponent(Collision);Collision->InitSphereRadius(7.f);
    Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Collision->SetCollisionObjectType(ECC_WorldDynamic);
    Collision->SetCollisionResponseToAllChannels(ECR_Ignore);Collision->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);Collision->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Collision->SetGenerateOverlapEvents(false);
    Shell=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));Shell->SetupAttachment(Collision);Shell->SetRelativeScale3D(FVector(.13f,.13f,.18f));Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flight=CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Flight"));Flight->SetUpdatedComponent(Collision);Flight->bShouldBounce=true;Flight->Bounciness=.42f;
    Flight->Friction=.38f;Flight->ProjectileGravityScale=1.f;Flight->BounceVelocityStopSimulatingThreshold=55.f;Flight->bRotationFollowsVelocity=true;
    const FVector Centers[]={FVector(0,0,100),FVector(130,0,90),FVector(-130,0,90),FVector(0,130,100),FVector(0,-130,100),FVector(75,75,210),FVector(-75,-75,205)};
    for(int I=0;I<7;++I){auto* C=CreateDefaultSubobject<UStaticMeshComponent>(FName(*FString::Printf(TEXT("SmokeCloud%d"),I)));C->SetupAttachment(Collision);
        C->SetRelativeLocation(Centers[I]);C->SetRelativeScale3D(FVector(2.8f,2.8f,2.15f));C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->SetVisibility(false);Cloud.Add(C);}
}
void AContractGrenade::BeginPlay(){
    Super::BeginPlay();auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if(auto* Actual=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ContractArtV2/Weapons/SM_GrenadeBody.SM_GrenadeBody"),nullptr,LOAD_NoWarn|LOAD_Quiet)){Shell->SetStaticMesh(Actual);Shell->SetRelativeScale3D(FVector(1));}else Shell->SetStaticMesh(Mesh);
    auto* Smoke=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ContractArtV2/Materials/M_Smoke.M_Smoke"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    for(UStaticMeshComponent* C:Cloud){C->SetStaticMesh(Mesh);if(Smoke)C->SetMaterial(0,Smoke);}
    if(!HasAuthority())Flight->Deactivate();OnRep_Type();OnRep_Detonated();
}
void AContractGrenade::Launch(uint8 NewType,const FVector& Velocity){
    if(!HasAuthority())return;Type=FMath::Min<uint8>(NewType,2);OnRep_Type();Flight->Velocity=Velocity;
    GetWorldTimerManager().SetTimer(Fuse,this,&AContractGrenade::Detonate,Type==2?1.7f:1.4f,false);SetLifeSpan(20.f);ForceNetUpdate();
}
void AContractGrenade::OnRep_Type(){
    const TCHAR* Path=Type==0?TEXT("/Game/ContractArtV2/Materials/M_TeamBlue.M_TeamBlue"):Type==1?TEXT("/Game/ContractArtV2/Materials/M_TeamOrange.M_TeamOrange"):TEXT("/Game/ContractArtV2/Materials/M_GunSteel.M_GunSteel");
    if(auto* M=LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn|LOAD_Quiet)){
        if(Shell->GetNumMaterials()<=1)Shell->SetMaterial(0,M);
        else for(int I=0;I<Shell->GetNumMaterials();++I){auto* Old=Shell->GetStaticMesh()?Shell->GetStaticMesh()->GetMaterial(I):nullptr;if(Old&&(Old->GetName().Contains(TEXT("OperatorTeam"))||Old->GetName().Contains(TEXT("TeamBlue"))||Old->GetName().Contains(TEXT("TeamOrange"))))Shell->SetMaterial(I,M);}
    }if(bDetonated)OnRep_Detonated();
}
void AContractGrenade::OnRep_Detonated(){
    if(!bDetonated)return;Flight->StopMovementImmediately();Flight->Deactivate();Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);Shell->SetVisibility(false);
    if(Type==2)for(UStaticMeshComponent* C:Cloud)C->SetVisibility(true);
}
void AContractGrenade::BurstEffect_Implementation(){
    if(GetNetMode()==NM_DedicatedServer)return;
    auto* Sound=LoadObject<USoundBase>(nullptr,TEXT("/Game/ContractArtV2/Audio/S_Grenade.S_Grenade"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    float Gain=1;if(auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0)))Gain=PC->Volume;
    if(Sound){auto* Attenuation=NewObject<USoundAttenuation>(this);Attenuation->Attenuation.bAttenuate=true;Attenuation->Attenuation.bSpatialize=true;
        Attenuation->Attenuation.AttenuationShapeExtents=FVector(400,0,0);Attenuation->Attenuation.FalloffDistance=5000.f;Attenuation->Attenuation.bEnableOcclusion=true;Attenuation->Attenuation.OcclusionLowPassFilterFrequency=2300.f;Attenuation->Attenuation.OcclusionVolumeAttenuation=.55f;
        UGameplayStatics::PlaySoundAtLocation(this,Sound,GetActorLocation(),(Type==2?.25f:Type==0?.65f:1.f)*Gain,1.f,0.f,Attenuation);}
    // A brief visible burst remains distinct from the persistent smoke volume.
    if(Type!=2)DrawDebugSphere(GetWorld(),GetActorLocation(),Type==0?105.f:140.f,12,Type==0?FColor::White:FColor(255,180,60),false,.09f,0,2.f);
}
void AContractGrenade::Detonate(){
    if(!HasAuthority()||bDetonated)return;
    auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();auto* GS=GetWorld()->GetGameState<AContractState>();
    if(!GM||(!GM->IsPractice()&&(!GS||GS->Phase!=EContractPhase::Live))){Destroy();return;}
    bDetonated=true;SetActorRotation(FRotator::ZeroRotator);OnRep_Detonated();BurstEffect();ForceNetUpdate();
    if(Type==2){SetLifeSpan(13.f);return;}
    // Replicate the burst before destruction, and keep all damaging effects server-authoritative.
    SetLifeSpan(.45f);const FVector At=GetActorLocation();auto* OwnerPawn=Cast<AContractCharacter>(GetInstigator());AController* InstigatorController=OwnerPawn?OwnerPawn->GetController():nullptr;
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){auto* P=*It;if(!P->IsAlive())continue;
        const FVector Eye=Type==0?P->GetPawnViewLocation():P->GetActorLocation(),Delta=At-Eye;const float Dist=Delta.Size();const float Radius=Type==0?ContractCombat::FlashRadius:ContractCombat::BlastRadius;if(Dist>Radius)continue;
        FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(GrenadeSight),true,this);Params.AddIgnoredActor(P);
        if(GetWorld()->LineTraceSingleByObjectType(Hit,Eye,At,FCollisionObjectQueryParams(ECC_WorldStatic),Params))continue;
        if(Type==0){
            const float Facing=FVector::DotProduct(P->GetBaseAimRotation().Vector(),Delta.GetSafeNormal());
            const float Strength=ContractCombat::FlashStrength(Dist,Facing);
            if(Strength>.035f)P->ApplyFlash(FMath::Min(1.f,Strength*1.6f),.3f+Strength*2.8f);
        }else if(P==OwnerPawn||GM->CanDamage(InstigatorController,P->GetController())){
            FDamageEvent Event;P->TakeDamage(ContractCombat::BlastDamage(Dist),Event,InstigatorController,this);
        }
    }
}
void AContractGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AContractGrenade,Type);DOREPLIFETIME(AContractGrenade,bDetonated);}
