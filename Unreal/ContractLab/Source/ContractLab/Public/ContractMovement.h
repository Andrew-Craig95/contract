#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ContractMovement.generated.h"

UCLASS(ClassGroup=(Movement),meta=(BlueprintSpawnableComponent))
class CONTRACTLAB_API UContractMovement : public UCharacterMovementComponent {
    GENERATED_BODY()
public:
    UContractMovement();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float RunSpeed=550.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float WalkSpeed=205.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float GroundAccel=10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float GroundStopFriction=6.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float StrafeAccel=13.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float AirProjectionCap=65.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float HopLimit=1.4f;
    bool bWalkRequested=false;
    float LandingWindow=0.f;
    virtual float GetMaxSpeed() const override;
    virtual void CalcVelocity(float DeltaTime,float Friction,bool bFluid,float BrakingDeceleration) override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
};
