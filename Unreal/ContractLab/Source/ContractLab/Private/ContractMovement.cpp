#include "ContractMovement.h"
#include "ContractMoveMath.h"
#include "ContractCharacter.h"
#include "GameFramework/Character.h"
namespace {
class FContractSavedMove : public FSavedMove_Character {
public:
    using Super=FSavedMove_Character;
    bool bSavedWalk=false;
    float SavedLanding=0.f,SavedState=0.f;
    virtual void Clear() override { Super::Clear(); bSavedWalk=false;SavedLanding=SavedState=0.f; }
    virtual uint8 GetCompressedFlags() const override {
        return Super::GetCompressedFlags() | (bSavedWalk?FLAG_Custom_0:0);
    }
    virtual bool CanCombineWith(const FSavedMovePtr& NewMove,ACharacter* C,float MaxDelta) const override {
        const auto* Next=static_cast<const FContractSavedMove*>(NewMove.Get());
        return SavedLanding==0.f&&Next->SavedLanding==0.f&&Next->bSavedWalk==bSavedWalk &&
            Super::CanCombineWith(NewMove,C,MaxDelta);
    }
    virtual void SetMoveFor(ACharacter* C,float Delta,const FVector& Accel,FNetworkPredictionData_Client_Character& Data) override {
        Super::SetMoveFor(C,Delta,Accel,Data);
        const auto* Motor=CastChecked<UContractMovement>(C->GetCharacterMovement());
        bSavedWalk=Motor->bWalkRequested;SavedLanding=Motor->LandingWindow;SavedState=Motor->StepState();
    }
    virtual void PrepMoveFor(ACharacter* C) override {
        Super::PrepMoveFor(C);
        auto* Motor=CastChecked<UContractMovement>(C->GetCharacterMovement());
        Motor->bWalkRequested=bSavedWalk;Motor->LandingWindow=SavedLanding;Motor->SetStepState(SavedState);
    }
    virtual void CombineWith(const FSavedMove_Character* Old,ACharacter* C,APlayerController* PC,const FVector& From) override {
        Super::CombineWith(Old,C,PC,From);   // Both are walked again from where the first began.
        SavedState=static_cast<const FContractSavedMove*>(Old)->SavedState;
        CastChecked<UContractMovement>(C->GetCharacterMovement())->SetStepState(SavedState);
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
    JumpZVelocity=ContractMotor::JumpImpulse;
    GravityScale=ContractMotor::Gravity/980.f;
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
float UContractMovement::LoadoutSpeed() const {
    const auto* C=Cast<AContractCharacter>(CharacterOwner);
    return C?C->WeaponRunSpeed():550.f;
}
float UContractMovement::GetMaxSpeed() const {
    if(IsMovingOnGround() || IsFalling()){
        const float Ratio=LoadoutSpeed()/550.f;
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
    const float Speed=Grounded?GetMaxSpeed():RunSpeed*LoadoutSpeed()/550.f; // no instant midair speed loss when crouching/walking
    ContractMotor::Tuning T;
    T.groundAccel=GroundAccel; T.friction=GroundStopFriction; T.airAccel=StrafeAccel;
    T.airProjection=AirProjectionCap; T.maxHop=HopLimit;
#if !UE_BUILD_SHIPPING
    if(bTrialFastStart && GetNetMode()==NM_Standalone && CharacterOwner->IsPlayerControlled()){
        T.groundAccel=TrialLaunch.Select(GroundAccel,ContractStartTrial::Candidate,
            {float(Velocity.X),float(Velocity.Y)},{float(A.X),float(A.Y)},Speed,
            Grounded && !bWalkRequested && !IsCrouching() && LandingWindow<=0);
    }else TrialLaunch.active=false;
#endif
    // Explicit substeps make frame-rate comparisons meaningful, even on a slow frame.
    for(float Left=FMath::Min(Dt,0.125f); Left>0.000001f;) {
        const float Step=FMath::Min(Left,1.f/128.f);
        const float Grace=ContractMotor::ConsumeLanding(LandingWindow,Grounded,Step);
        const auto Next=ContractMotor::Step({float(Velocity.X),float(Velocity.Y)},
            {float(A.X),float(A.Y)},Fraction,Speed,Grounded,Step,T,bWalkRequested||IsCrouching()?0.f:Grace);
        Velocity.X=Next.x; Velocity.Y=Next.y;
        Stepped(Step);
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
