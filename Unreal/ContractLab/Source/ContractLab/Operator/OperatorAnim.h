#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "OperatorAnim.generated.h"

class UOperatorWeaponData;

/** One frame of character state. Written on the game thread, read by the animation worker. */
struct FOperatorPose {
    const UOperatorWeaponData* Weapon=nullptr;
    const UAnimSequence* Flinch=nullptr;
    FVector2f Velocity=FVector2f::ZeroVector;   // Smoothed, forward and right, cm/s.
    float Gait=0;                               // 0..1 over one full stride.
    float Clock=0;
    float Air=0,Crouch=0;                       // Blend weights.
    float Pitch=0;
    float ShotAge=10,ReloadAge=-1,EquipAge=10,FlinchAge=10;
    float RaiseFrom=0,Lower=0;                  // First person: when this gun starts to come up, and how far it has been put away.
    bool bFirstPerson=false,bEmpty=false;
    FTransform Grip;                            // The gun relative to the right hand.
};

/**
 * Drives both the visible body and the first-person arms from native code, so the pose
 * that players see is the pose bullets are traced against. There is no graph asset.
 */
UCLASS()
class CONTRACTLAB_API UOperatorAnim : public UAnimInstance {
    GENERATED_BODY()
public:
    FOperatorPose Pose;
    /** Where the left wrist should be on a long gun in first person, and the height of its handguard's underside. False without a fitted hold. */
    static bool SupportHold(const UOperatorWeaponData& W,FTransform& Wrist,float& Under);
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
