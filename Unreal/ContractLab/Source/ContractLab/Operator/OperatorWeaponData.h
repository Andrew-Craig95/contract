#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OperatorWeaponData.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USoundBase;

UENUM(BlueprintType)
enum class EOperatorGrip : uint8 { Rifle, Pistol };
/** What moves when a gun works. A slide or carrier goes back on every shot, a handle only on a reload, a turned bolt is worked after each shot. */
UENUM(BlueprintType)
enum class EOperatorBolt : uint8 { None, Slide, Carrier, Handle, Turn, Cylinder };
class UStaticMesh;
class UTexture2D;

/**
 * Everything that makes one gun feel different from another.
 * Edit /Game/Operator/Weapons/DA_* in the editor; no rebuild is needed.
 */
UCLASS(BlueprintType)
class CONTRACTLAB_API UOperatorWeaponData : public UDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Identity") FText DisplayName;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Identity") EOperatorGrip Grip=EOperatorGrip::Rifle;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Identity") TObjectPtr<USkeletalMesh> Mesh;
    /** Shown in place of Mesh, which then only holds it. Grip at the origin, barrel along +Y. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<UStaticMesh> Model;
    /** The magazine, in the same place as on the gun. Without one, a reload plays the shared clip. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<UStaticMesh> MagazineModel;
    /** Where a hand takes it, which way it goes in, and half its width. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FVector MagAt=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FVector MagWay=FVector::UpVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") float MagHalf=1.5f;
    /** The slide, bolt, handle or cylinder, in the same place as on the gun. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<UStaticMesh> BoltModel;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") EOperatorBolt BoltKind=EOperatorBolt::None;
    /** How far back it goes, cm. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") float BoltTravel=0;
    /** Stays back on an empty magazine. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") bool bBoltLock=false;
    /** The line along the barrel that it turns about. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FVector BoltAxis=FVector::ZeroVector;
    /** Where a hand pulls it. Zero if the left hand can't. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FVector BoltAt=FVector::ZeroVector;
    /** End of the barrel on Model, cm. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FVector MuzzleAt=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Shop") int32 Price=0;
    /** Why anyone would buy it, in a few words. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Shop") FText Pitch;
    /** Finish worn over the mesh. Empty keeps its own. */
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Look") TObjectPtr<class UMaterialInterface> Skin;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire") bool bAutomatic=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(ClampMin=30)) float RoundsPerMinute=600.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(ClampMin=1)) int32 Magazine=25;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire") int32 Reserve=75;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(Units="s")) float ReloadTime=2.2f;
    /** Fraction of the reload at which the rounds count. Swapping after this keeps them. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(ClampMin=0,ClampMax=1)) float ReloadCommit=.72f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(Units="s")) float EquipTime=.55f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Fire",meta=(Units="cm/s")) float RunSpeed=550.f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float Damage=38.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float HeadScale=2.8f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float LimbScale=.82f;
    /** Share of the damage that gets through armour. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage",meta=(ClampMin=0,ClampMax=1)) float Pierce=.75f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage",meta=(Units="cm")) float FalloffStart=1500.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage",meta=(Units="cm")) float FalloffEnd=8000.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float FalloffScale=.76f;

    /** Reach in cm for a blade, 0 for a gun. A blade needs no ammunition. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float Melee=0;
    /** Damage of a blade from behind. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage") float BackStab=0;

    /** Half-angles in degrees. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float SpreadStanding=.12f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float SpreadRunning=3.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float SpreadAirborne=6.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float SpreadPerShot=.07f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float CrouchScale=.75f;
    /** Magnification of the scope, 0 without one. SpreadHip is added while not looking through it. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float Zoom=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Accuracy") float SpreadHip=0;

    /** Per-shot kick in degrees. X is right, Y is up. The last six entries repeat. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Recoil") TArray<FVector2D> Pattern;
    /** How quickly each kick reaches the camera. Higher is snappier. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Recoil") float KickSpeed=42.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Recoil") float RecoverySpeed=8.f;
    /** Seconds without firing before the pattern has fully reset. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Recoil") float PatternReset=.38f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") FVector Seat=FVector::ZeroVector;      // Where this model sits in the right hand.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") FTransform LeftHand;                         // The left wrist, measured on the model.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") TArray<FQuat> Fingers;                       // Left then right: thumb, index, middle, ring, pinky, three bones each. Tools/fit_grips.py works these out.
    /** Where the grip sits in front of the eye, cm. X forward, Y right, Z up. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") FVector ViewOffset=FVector(35.f,10.5f,-19.5f);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") FRotator ViewTurn=FRotator::ZeroRotator;
    /** Visual gun kick only. X back in cm, Y climb in degrees, Z random roll in degrees. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="View") FVector ViewKick=FVector(2.6f,1.1f,1.3f);

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TObjectPtr<UAnimSequence> Idle;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TObjectPtr<UAnimSequence> Fire;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TObjectPtr<UAnimSequence> ReloadClip;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TObjectPtr<UAnimSequence> Equip;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TObjectPtr<UAnimSequence> Air;
    /** Eight directions, clockwise from forward. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TArray<TObjectPtr<UAnimSequence>> Walk;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TArray<TObjectPtr<UAnimSequence>> Jog;
    /** X is strides in the clip, Y is the point in the stride where the left foot is highest. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TArray<FVector2D> WalkStride;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Animation") TArray<FVector2D> JogStride;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Audio") TArray<TObjectPtr<USoundBase>> Close;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Audio") TObjectPtr<USoundBase> Far;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Audio") float Loudness=1.f;
    /** Suppressed: heard from a third of the distance. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Audio") bool bQuiet=false;
    /** Reload cue times as a fraction of the reload: magazine out, magazine in, bolt. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Audio") FVector ReloadCues=FVector(.19f,.49f,.70f);

    float Interval() const{return 60.f/FMath::Max(30.f,RoundsPerMinute);}
    FVector2D Kick(int32 Shot) const;
    /** Where the magazine is during a reload, from its place on the gun. T is the part of the reload that has passed. */
    FVector MagMove(float T,bool& bShown) const;
    /** Where the bolt is. T is the part of the reload that has passed, below 0 without one. */
    FTransform BoltMove(float ShotAge,float T,bool bEmpty,int32 Shots) const;
    /** How far back it has been pulled in a reload, 0 to 1. */
    float BoltPull(float T,bool bEmpty) const;
    float DamageAt(float Distance,float ZoneScale) const;
    float Spread(float SpeedFraction,bool bAir,bool bCrouched,float Heat) const;
    /** Pattern position after a pause. Runs identically on the owner and the server. */
    float Cool(float Heat,float Pause) const;
};
