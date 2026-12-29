#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ContractStartTrial.h"
#include "ContractMovement.generated.h"

UCLASS(ClassGroup=(Movement),meta=(BlueprintSpawnableComponent))
class CONTRACTLAB_API UContractMovement : public UCharacterMovementComponent {
    GENERATED_BODY()
public:
    UContractMovement();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float RunSpeed=550.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float WalkSpeed=205.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float GroundAccel=5.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float GroundStopFriction=5.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float StrafeAccel=12.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float AirProjectionCap=76.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contract|Movement") float HopLimit=1.14f;
    bool bWalkRequested=false;
    float LandingWindow=0.f;
#if !UE_BUILD_SHIPPING
    bool bTrialFastStart=false;
    ContractStartTrial::Launch TrialLaunch;
#endif
    // Run speed for the held weapon. Overridden by characters other than AContractCharacter.
    virtual float LoadoutSpeed() const;
    virtual float GetMaxSpeed() const override;
    virtual void CalcVelocity(float DeltaTime,float Friction,bool bFluid,float BrakingDeceleration) override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    /** After each step of the motor, and a number a predicted move has to start from again when it is repeated. */
    virtual void Stepped(float Step){}
    virtual float StepState() const{return 0;}
    virtual void SetStepState(float Value){}
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
};
