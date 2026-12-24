#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OperatorSurface.h"
#include "OperatorAudio.generated.h"

class UOperatorWeaponData;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;

/**
 * All sound made by one operator.
 *
 * A shot is built from layers: a close report, the gun's action, a tail that depends on
 * the space around the shooter, and for distant listeners a separate low report that
 * arrives late. Rounds that pass close to the listener crack.
 */
UCLASS(ClassGroup=(Operator),meta=(BlueprintSpawnableComponent))
class CONTRACTLAB_API UOperatorAudio : public UActorComponent {
    GENERATED_BODY()
public:
    UOperatorAudio();
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere,Category="Mix") float OwnShot=.72f;
    UPROPERTY(EditAnywhere,Category="Mix") float OtherShot=1.f;
    UPROPERTY(EditAnywhere,Category="Mix") float Tail=.5f;
    UPROPERTY(EditAnywhere,Category="Mix") float OwnStep=.34f;
    UPROPERTY(EditAnywhere,Category="Mix") float OtherStep=.95f;

    void Shot(const UOperatorWeaponData& Weapon,const FVector& Muzzle,bool bOwn);
    /** Crack or whizz if the round passed near the local listener. */
    void PassBy(const FVector& From,const FVector& To);
    void Impact(EOperatorSurface Surface,const FVector& At);
    void Step(EOperatorSurface Surface,const FVector& Feet,float Speed01,bool bQuiet,bool bOwn);
    void Land(EOperatorSurface Surface,const FVector& Feet,float Force,bool bOwn);
    void ReloadCue(int32 Stage,bool bOwn);
    void DryFire();
    void Swap(bool bOwn);
    void Confirm(bool bHead,bool bKill);
    void Hurt();

    /** 0 outdoors, 1 in a closed room. Measured with a few rays and cached briefly. */
    float Enclosure();
private:
    using FBank=TArray<TObjectPtr<USoundBase>>;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Steps;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Mech;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Cracks;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Whizzes;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Shells;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Cloth;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Impacts;   // Stone, metal, wood, flesh; three each.
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Reloads;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Ticks;
    UPROPERTY() TObjectPtr<USoundBase> TailIn;
    UPROPERTY() TObjectPtr<USoundBase> TailOut;
    UPROPERTY() TObjectPtr<USoundBase> Dry;
    UPROPERTY() TObjectPtr<USoundBase> Wound;
    UPROPERTY() TObjectPtr<USoundAttenuation> GunSpace;
    UPROPERTY() TObjectPtr<USoundAttenuation> FarSpace;
    UPROPERTY() TObjectPtr<USoundAttenuation> StepSpace;
    UPROPERTY() TObjectPtr<USoundAttenuation> SmallSpace;
    UPROPERTY() TObjectPtr<USoundConcurrency> TailVoices;
    UPROPERTY() TObjectPtr<USoundConcurrency> ShotVoices;
    UPROPERTY() TObjectPtr<USoundConcurrency> ImpactVoices;
    TMap<const void*,int32> LastPick;
    float EnclosedValue=0,EnclosedAt=-10;

    USoundBase* Pick(const FBank& Bank,int32 First=0,int32 Count=-1);
    float Master() const;
    bool Listener(FVector& At) const;
    void Flat(USoundBase* Sound,float Volume,float Pitch=1,USoundConcurrency* Voices=nullptr) const;
    void Placed(USoundBase* Sound,const FVector& At,float Volume,float Pitch,USoundAttenuation* Space,USoundConcurrency* Voices=nullptr) const;
    void Later(float Delay,TFunction<void()> Do) const;
};
