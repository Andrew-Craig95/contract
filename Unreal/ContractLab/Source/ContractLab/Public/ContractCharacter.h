#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "ContractWeaponMath.h"
#include "ContractCharacter.generated.h"
class UCameraComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class USoundBase;
class USoundAttenuation;

UCLASS()
class CONTRACTLAB_API AContractCharacter : public ACharacter {
    GENERATED_BODY()
public:
    AContractCharacter(const FObjectInitializer& Initializer);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* DamageInstigator,AActor* Causer) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UCameraComponent> View;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> ViewWeapon;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> WorldWeapon;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Contract|Input") float MouseSensitivity=.18f;
    UPROPERTY(ReplicatedUsing=OnRep_Health,BlueprintReadOnly) float Health=100.f;
    UPROPERTY(ReplicatedUsing=OnRep_Weapon,BlueprintReadOnly) uint8 WeaponIndex=2;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Ammo=25;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Reserve=75;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bReloading=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bFrozen=false;
    UPROPERTY(ReplicatedUsing=OnRep_Team,BlueprintReadOnly) int32 Team=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ConfirmedHits=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ConfirmedKills=0;
    UPROPERTY(BlueprintReadOnly) float PeakSpeed=0.f;
    UPROPERTY(BlueprintReadOnly) int32 HopCount=0;
    UPROPERTY(BlueprintReadOnly) float LocalKick=0.f;
    UPROPERTY(BlueprintReadOnly) float LastDamageFeedback=-100.f;
    bool IsAlive() const{return Health>0.f;}
    bool CanAct() const;
    void SetFrozen(bool bNew);
    void SetTeam(int32 NewTeam);
    void ApplyRoundWeapon(uint8 NewWeapon);
    FString WeaponLabel() const;
    float CurrentSpread() const;
    void ResetForPractice();
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnStartCrouch(float HalfHeightAdjust,float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust,float ScaledHalfHeightAdjust) override;
private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyParts;
    UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewMag;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewArmR;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewArmL;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> WorldMag;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Muzzle;
    UPROPERTY() TObjectPtr<USoundBase> MagOutSound;
    UPROPERTY() TObjectPtr<USoundBase> BoltSound;
    bool bArtV2=false,bDetailedOperator=false,bWasReloading=false;
    float ReloadElapsed=0.f,StridePhase=0.f;
    void PoseOperator(float Dt);
    void PlayCue(USoundBase* Sound,float Gain);
    float AudioGain() const;
    bool LocalInputAllowed() const;
    UPROPERTY() TObjectPtr<USoundAttenuation> SpatialAudio;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> ShotSounds;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> StepSounds;
    UPROPERTY() TObjectPtr<USoundBase> ReloadSound;
    UPROPERTY() TObjectPtr<USoundBase> HitSound;
    FVector ViewRest=FVector(23.f,15.f,-14.f);
    float NextLocalShot=0.f,NextServerShot=0.f,ShotFade=0.f,StepDistance=0.f,ViewBob=0.f;
    float LastLocalShot=-100.f,LastServerShot=-100.f,JumpBufferedUntil=-1.f;
    int32 LocalBurst=0,ServerBurst=0,PredictedAmmo=25,LastObservedAmmo=25,StepIndex=0,LastHopFrame=-1;
    bool bTrigger=false,bJumpHeld=false,bLocalDry=false, bLastGround=false;
    FTimerHandle ReloadTimer;
    TArray<FVector> BodyLocations;
    TArray<FVector> BodyScales;
    TArray<FRotator> BodyRotations;

    void MoveForward(float V); void MoveRight(float V); void Turn(float V); void Look(float V);
    void JumpPress(); void JumpRelease(); void WalkPress(); void WalkRelease();
    void CrouchPress(); void CrouchRelease();
    void FirePress(); void FireRelease(); void ReloadPress();
    void SelectPistol(); void SelectSMG(); void SelectRifle(); void Select(uint8 NewWeapon);
    void PracticeReset();
    void LocalFire();
    void FinishReload();
    void PlayShot(bool bFirstPerson);
    void RefreshModels();
    void RefreshBody(bool bCrouched);
    UStaticMeshComponent* Part(const FName Name,const FVector& Location,const FVector& Dimensions,bool bHead=false);
    UFUNCTION() void OnRep_Weapon();
    UFUNCTION() void OnRep_Health();
    UFUNCTION() void OnRep_Team();
    UFUNCTION(Server,Reliable) void ServerFire(FVector_NetQuantizeNormal Aim);
    UFUNCTION(Server,Reliable) void ServerReload();
    UFUNCTION(Server,Reliable) void ServerSelect(uint8 NewWeapon);
    UFUNCTION(Server,Reliable) void ServerPracticeReset();
    UFUNCTION(NetMulticast,Unreliable) void MulticastShot(FVector_NetQuantize Impact,bool bHit);
    UFUNCTION(Client,Unreliable) void ClientHit(bool bKill,bool bHead);
    UFUNCTION(NetMulticast,Unreliable) void MulticastReload();
};
