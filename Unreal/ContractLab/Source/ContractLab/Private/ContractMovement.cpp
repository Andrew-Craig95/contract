#include "ContractMovement.h"
#include "ContractMoveMath.h"
#include "ContractCharacter.h"
#include "GameFramework/Character.h"
namespace {
class FContractSavedMove : public FSavedMove_Character {
public:
    using Super=FSavedMove_Character;
    bool bSavedWalk=false;
    virtual void Clear() override { Super::Clear(); bSavedWalk=false; }
    virtual uint8 GetCompressedFlags() const override {
        return Super::GetCompressedFlags() | (bSavedWalk?FLAG_Custom_0:0);
    }
    virtual bool CanCombineWith(const FSavedMovePtr& NewMove,ACharacter* C,float MaxDelta) const override {
        return static_cast<const FContractSavedMove*>(NewMove.Get())->bSavedWalk==bSavedWalk &&
            Super::CanCombineWith(NewMove,C,MaxDelta);
    }
    virtual void SetMoveFor(ACharacter* C,float Delta,const FVector& Accel,FNetworkPredictionData_Client_Character& Data) override {
        Super::SetMoveFor(C,Delta,Accel,Data);
        bSavedWalk=CastChecked<UContractMovement>(C->GetCharacterMovement())->bWalkRequested;
    }
    virtual void PrepMoveFor(ACharacter* C) override {
        Super::PrepMoveFor(C);
        CastChecked<UContractMovement>(C->GetCharacterMovement())->bWalkRequested=bSavedWalk;
    }
};
class FContractPrediction : public FNetworkPredictionData_Client_Character {
public:
    explicit FContractPrediction(const UCharacterMovementComponent& Move):FNetworkPredictionData_Client_Character(Move){}
    virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FContractSavedMove()); }
};
}
UContractMovement::UContractMovement() {
    MaxWalkSpeed=RunSpeed;
    MaxWalkSpeedCrouched=170.f;
    MaxAcceleration=3500.f;
    GroundFriction=GroundStopFriction;
    BrakingDecelerationWalking=1800.f;
    JumpZVelocity=360.f;
    GravityScale=1.08f;
    AirControl=1.f;
    AirControlBoostMultiplier=1.f;
    FallingLateralFriction=0.f;
    BrakingDecelerationFalling=0.f;
    MaxStepHeight=32.f;
    MaxSimulationTimeStep=1.f/128.f;
    MaxSimulationIterations=16;
    NavAgentProps.bCanCrouch=true;
    bOrientRotationToMovement=false;
    bUseControllerDesiredRotation=false;
    SetCrouchedHalfHeight(55.f);
}
float UContractMovement::GetMaxSpeed() const {
    if(IsMovingOnGround() || IsFalling()){
        const auto* C=Cast<AContractCharacter>(CharacterOwner);const float Ratio=C?C->WeaponRunSpeed()/550.f:1.f;
        return (IsCrouching()?MaxWalkSpeedCrouched:bWalkRequested?WalkSpeed:RunSpeed)*Ratio;
    }
    return Super::GetMaxSpeed();
}
void UContractMovement::CalcVelocity(float Dt,float Friction,bool bFluid,float Braking) {
    if(!(IsMovingOnGround() || IsFalling()) || !CharacterOwner || HasAnimRootMotion()) {
        Super::CalcVelocity(Dt,Friction,bFluid,Braking); return;
    }
    const FVector A=Acceleration;
    const float Fraction=FMath::Clamp(A.Size2D()/FMath::Max(GetMaxAcceleration(),1.f),0.f,1.f);
    const bool Grounded=IsMovingOnGround();
    const auto* C=Cast<AContractCharacter>(CharacterOwner);
    const float Speed=Grounded?GetMaxSpeed():RunSpeed*(C?C->WeaponRunSpeed()/550.f:1.f); // no instant midair speed loss when crouching/walking
    ContractMotor::Tuning T;
    T.groundAccel=GroundAccel; T.friction=GroundStopFriction; T.airAccel=StrafeAccel;
    T.airProjection=AirProjectionCap; T.maxHop=HopLimit;
    // Explicit substeps make frame-rate comparisons meaningful, even on a slow frame.
    for(float Left=FMath::Min(Dt,0.125f); Left>0.000001f;) {
        const float Step=FMath::Min(Left,1.f/128.f);
        const auto Next=ContractMotor::Step({float(Velocity.X),float(Velocity.Y)},
            {float(A.X),float(A.Y)},Fraction,Speed,Grounded,Step,T);
        Velocity.X=Next.x; Velocity.Y=Next.y;
        Left-=Step;
    }
}
void UContractMovement::UpdateFromCompressedFlags(uint8 F) {
    Super::UpdateFromCompressedFlags(F);
    bWalkRequested=(F&FSavedMove_Character::FLAG_Custom_0)!=0;
}
FNetworkPredictionData_Client* UContractMovement::GetPredictionData_Client() const {
    if(!ClientPredictionData) {
        auto* Self=const_cast<UContractMovement*>(this);
        Self->ClientPredictionData=new FContractPrediction(*this);
    }
    return ClientPredictionData;
}
