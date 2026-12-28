#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorGrenade.generated.h"

class AOperatorCharacter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A thrown flash, smoke, frag or fire bottle. Every machine works out the same bounces from the same throw;
 * the server decides when it goes off and what it does to people.
 */
UCLASS()
class CONTRACTLAB_API AOperatorGrenade : public AActor {
    GENERATED_BODY()
public:
    enum EKind : uint8 {Flash,Smoke,Frag,Fire,Kinds};
    AOperatorGrenade();
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    static AOperatorGrenade* Throw(AOperatorCharacter* Who,uint8 Kind,const FVector& Aim,bool bShort=false);
    /** Smoke that goes off on the spot, thrown by nobody. */
    static void Shape(UStaticMeshComponent* On,uint8 Kind);   // What each one looks like.
    static AOperatorGrenade* Trap(UWorld* World,const FVector& Where);
    /** Where a throw starts and how fast. The aiming line uses the same numbers. */
    static void Launch(const AOperatorCharacter* Who,const FVector& Aim,FVector& From,FVector& Speed,bool bShort=false);
    static void Step(const UWorld* World,FVector& At,FVector& Speed,bool& bGround,bool& bBounced);
    /** Is there smoke between these two points? */
    static bool Blocks(const UWorld* World,const FVector& A,const FVector& B);
    bool IsBurning(const FVector& Feet) const;
    /** Fire spreads along the ground, not through walls. */
    bool Spreads(const FVector& To) const;

    static constexpr float StepTime=1/60.f;
    static constexpr float SmokeSize=300;
    static constexpr float SmokeLife=16;
    static constexpr float FireSize=230;
    static constexpr float FireLife=6;
    UPROPERTY(Replicated) uint8 Kind=0;
    UPROPERTY(Replicated) FVector_NetQuantize10 From;
    UPROPERTY(Replicated) FVector_NetQuantize10 Speed;
    UPROPERTY(Replicated) float Born=0;                 // Server time.
    UPROPERTY(Replicated) FVector_NetQuantize10 At;     // Where it went off.
    UPROPERTY(ReplicatedUsing=OnRep_Gone) float Gone=0; // When, in server time. 0 in flight.
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Cloud;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flames;
    TArray<FVector> Roots;   // The ground under each flame.
    UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Look;
    TWeakObjectPtr<AOperatorCharacter> Thrower;
    FVector Spot=FVector::ZeroVector,Fly=FVector::ZeroVector;
    int32 Steps=-1;
    bool bGround=false,bDressed=false;
    float BurnAt=0,ShownAt=-10;
    float Clock() const;
    void Dress();
    void Pop();
    void Play(const TCHAR* Sound,float Reach,float Level) const;
    UFUNCTION() void OnRep_Gone();
};
