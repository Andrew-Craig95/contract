#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorSentry.generated.h"

class AOperatorCharacter;
class UStaticMeshComponent;

/** Ines' gift: a gun on a post at the defenders' strong site. It wears people down rather than killing outright, and can be shot to pieces. */
UCLASS()
class CONTRACTLAB_API AOperatorSentry : public AActor {
    GENERATED_BODY()
public:
    AOperatorSentry();
    virtual void Tick(float Dt) override;
    virtual void BeginPlay() override;
    virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* From,AActor* Causer) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool Works() const{return Health>0;}
    FVector Core() const{return GetActorLocation()+FVector(0,0,112);}
    static constexpr float Reach=1700;
    UPROPERTY(Replicated) int8 Team=1;
    UPROPERTY(ReplicatedUsing=OnRep_Health) float Health=160;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Post;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Barrel;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Eye;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Drum;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Legs[3];
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Look;
    UPROPERTY(Replicated) FVector_NetQuantize Aim;
    UPROPERTY(Replicated) bool bLocked=false;
    TWeakObjectPtr<AOperatorCharacter> Target;
    float ThinkAt=0,SeenFor=0,FireAt=0;
    int32 Burst=0;
    UFUNCTION() void OnRep_Health();
    UFUNCTION(NetMulticast,Unreliable) void MulticastShot(FVector_NetQuantize End,bool bHit);
};
