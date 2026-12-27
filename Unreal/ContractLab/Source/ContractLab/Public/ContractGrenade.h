#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ContractGrenade.generated.h"
class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
UCLASS()
class CONTRACTLAB_API AContractGrenade : public AActor {
    GENERATED_BODY()
public:
    AContractGrenade();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void Launch(uint8 Type,const FVector& Velocity);
    UPROPERTY(ReplicatedUsing=OnRep_Type) uint8 Type=0;
    UPROPERTY(ReplicatedUsing=OnRep_Detonated) bool bDetonated=false;
    static constexpr float SmokeRadius=250.f;
private:
    UPROPERTY() TObjectPtr<USphereComponent> Collision;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shell;
    UPROPERTY() TObjectPtr<UProjectileMovementComponent> Flight;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Cloud;
    UPROPERTY() TObjectPtr<class UPointLightComponent> BurstLight;
    float EffectAge=-1.f;
    FTimerHandle Fuse;
    UFUNCTION() void OnRep_Type();
    UFUNCTION() void OnRep_Detonated();
    UFUNCTION(NetMulticast,Unreliable) void BurstEffect();
    void Detonate();
};
