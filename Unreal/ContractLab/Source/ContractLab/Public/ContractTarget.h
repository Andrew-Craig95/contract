#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ContractTarget.generated.h"
class UStaticMeshComponent;
UCLASS()
class CONTRACTLAB_API AContractTarget : public AActor {
    GENERATED_BODY()
public:
    AContractTarget();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Torso;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY(ReplicatedUsing=OnRep_Health) float Health=100.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bMoving=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) float Travel=150.f;
    void ResetDrill(bool Active);
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* DamageInstigator,AActor* Causer) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
    FVector Origin;
    float Angle=0.f;
    bool bDrill=false;
    FTimerHandle Reset;
    UFUNCTION() void OnRep_Health();
    void Restore();
};
