#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "ContractWeaponMath.h"
#include "ContractMatchRules.h"
#include "ContractTrial.h"
#include "ContractBreach.h"
#include "ContractCharacter.generated.h"
class UCameraComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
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
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 RoundPrimary=0;
    UPROPERTY(Replicated) uint8 CarriedPrimary=0;
    bool bHiredLife=false;
    int32 ReservationCost(int32 Id) const{return ContractMatch::ReservationPrice(Id,CarriedPrimary);}
    UPROPERTY(Replicated,BlueprintReadOnly) bool bScoped=false;
    UPROPERTY(Replicated) float BlindEndServerTime=-1.f;
    UPROPERTY(Replicated) float BlindDuration=0.f;
    UPROPERTY(Replicated) float BlindStrength=0.f;
    void ApplyFlash(float Strength,float Duration);
    bool IsLocalScoped() const{return bLocalScope&&WeaponIndex==4;}
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Armour=0;
    UPROPERTY(ReplicatedUsing=OnRep_Helmet,BlueprintReadOnly) bool bHelmet=false;
    UFUNCTION() void OnRep_Helmet();
    float HurtAt=-10.f;
    UPROPERTY(Replicated) uint8 LastSource=255;
    UPROPERTY(Replicated) int32 HitsTaken=0;
    UPROPERTY(Replicated) int32 LastLoss=0;
    UPROPERTY(Replicated) bool bLastHead=false;
    UPROPERTY(Replicated) bool bHelmetBroken=false;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 FlashCount=0;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 HECount=0;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 SmokeCount=0;
    uint8 GrenadeCount(uint8 Id) const;
    void SetGrenadeCount(uint8 Id,uint8 Count);
    int32 LoadoutCost() const;
    void SetSpectatorView(bool Hide);
    void RequestLoadout(uint8 Weapon){Select(Weapon);}
    void RequestArmour(){ArmourPress();}
    void RequestUtility(uint8 Id){UtilityPress(Id);}
    void BotShoot(const FVector& Direction);
    void BotReload();
    void TestReload(){ReloadPress();}
    void PracticeRange();
    void TestTriggerTap(){FirePress();FireRelease();}
    float WeaponRunSpeed() const{return ContractMatch::Speed(WeaponIndex);}
    UPROPERTY(Replicated,BlueprintReadOnly) bool bFrozen=false;
    UPROPERTY(ReplicatedUsing=OnRep_Team,BlueprintReadOnly) int32 Team=0;
    UPROPERTY(Replicated) int32 Attempts=0;
    UPROPERTY(Replicated) int32 HeadHits=0;
    UPROPERTY(Replicated) float DamageDealt=0.f;
    UPROPERTY(Replicated) uint8 OpeningStance=0;
    UPROPERTY(Replicated) int32 OpeningSpeed=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ConfirmedHits=0;
    bool bHitWasHead=false,bHitWasKill=false;
    bool SteadyAim() const;
    int32 MarkCount() const;
    int32 DisplayAmmo() const;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ConfirmedKills=0;
    ContractTrial::Timer Trial;
    ContractTrial::Hop Hops;
    ContractTrial::Range RangeTrial;
    int32 PracticeLane=0;
    bool bTrialMap=false;
    UPROPERTY(BlueprintReadOnly) float PeakSpeed=0.f;
    UPROPERTY(BlueprintReadOnly) int32 HopCount=0;
    UPROPERTY(BlueprintReadOnly) float LocalKick=0.f;
    UPROPERTY(BlueprintReadOnly) float LastDamageFeedback=-100.f;
    UPROPERTY(Replicated) int32 UseSite=-1;
    UPROPERTY(Replicated) float UseStart=-1;
    bool bWantsDevice=false;
    UFUNCTION(Server,Reliable) void ServerDevice(bool Held);
    UFUNCTION(NetMulticast,Unreliable) void MulticastTool();
    bool CanUseDevice() const;
    float ToolBlend=0;
    void PracticeDamage();
    int32 DrillImpact=0;
    bool HasSettledBody() const;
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
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewThrow;
    UPROPERTY() TObjectPtr<USoundBase> PinSound;
    float UtilityAnim=0.f,NextLocalThrow=0.f;
    UPROPERTY() TObjectPtr<USoundBase> MagOutSound;
    UPROPERTY() TObjectPtr<USoundBase> BoltSound;
    bool bArtV2=false,bDetailedOperator=false,bWasReloading=false,bLocalScope=false;
    float ReloadElapsed=0.f,StridePhase=0.f;
    void PoseOperator(float Dt);
    void PoseFall(float Dt);
    float FallTime=0,FloorDepth=88,CollapseYaw=0,ShotAge=1,TravelWeight=0;
    TArray<FTransform> FallStart;
    void PlayCue(USoundBase* Sound,float Gain);
    float AudioGain() const;
    bool LocalInputAllowed() const;
    UPROPERTY() TObjectPtr<USoundAttenuation> SpatialAudio;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> ShotSounds;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> StepSounds;
    UPROPERTY() TObjectPtr<USoundBase> ReloadSound;
    UPROPERTY() TObjectPtr<USoundBase> HitSound;
    UPROPERTY() TObjectPtr<USoundBase> HeadSound;
    UPROPERTY() TObjectPtr<USoundBase> KillSound;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> ImpactMarks;
    int32 NextMark=0;
    ContractFeedback::Recovery AimRecovery;
    ContractFeedback::Magazine LocalMagazine;
    UPROPERTY(Replicated) uint16 ProcessedShot=0;
    void RecoverPitch(float Now,float Dt);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewSight;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> WorldSight;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewAction;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> WorldAction;
    uint8 LastHeld=0;
    void LastWeapon();
    FVector ViewRest=FVector(23.f,15.f,-14.f);
    float DrawAge=1.f,LandingDip=0.f,StrafeLean=0.f;
    float NextLocalShot=0.f,NextServerShot=0.f,ShotFade=0.f,StepDistance=0.f,FallSpeed=0.f,ViewBob=0.f;
    float LastLocalShot=-100.f,LastServerShot=-100.f,JumpBufferedUntil=-1.f,NextJumpPress=0.f;
    int32 LocalBurst=0,ServerBurst=0,StepIndex=0;
    bool bTrigger=false,bJumpHeld=false,bLastGround=false;
    FTimerHandle ReloadTimer;
    ContractMatch::Inventory Inventory;
    float NextThrow=0.f;
    void Equip(uint8 Id);
    TArray<FVector> BodyLocations;
    TArray<FVector> BodyScales;
    TArray<FRotator> BodyRotations;

    void MoveForward(float V); void MoveRight(float V); void Turn(float V); void Look(float V);
    void JumpPress(); void JumpRelease(); void WalkPress(); void WalkRelease();
    void CrouchPress(); void CrouchRelease();
    void FirePress(); void FireRelease(); void ReloadPress();void ScopePress();
    UFUNCTION(Server,Reliable) void ServerScope(bool Aim);
    void SelectPistol(); void SelectSMG(); void SelectRifle(); void SelectHeavy();void SelectMarksman();void SelectKnife();void Select(uint8 NewWeapon);
    void ArmourPress();void FlashPress();void HEPress();void SmokePress();void UtilityPress(uint8 Id);
    UFUNCTION(Server,Reliable) void ServerArmour();
    UFUNCTION(Server,Reliable) void ServerUtility(uint8 Id,FVector_NetQuantizeNormal Aim);
    void PracticeReset();
    void PracticeRunway();
    void PracticePlatforms();
    void ChooseLane(int32 Lane);
    void LocalFire();
    void FinishReload();
    void PlayShot(bool bFirstPerson);
    void RefreshModels();
    void RefreshBody(bool bCrouched);
    UStaticMeshComponent* Part(const FName Name,const FVector& Location,const FVector& Dimensions,bool bHead=false);
    UFUNCTION() void OnRep_Weapon();
    UFUNCTION() void OnRep_Health();
    UFUNCTION() void OnRep_Team();
    UFUNCTION(Server,Reliable) void ServerFire(FVector_NetQuantizeNormal Aim,uint16 RequestId,uint8 ExpectedWeapon);
    UFUNCTION(Server,Reliable) void ServerReload();
    UFUNCTION(Server,Reliable) void ServerSelect(uint8 NewWeapon);
    UFUNCTION(Server,Reliable) void ServerPracticeReset();
    UFUNCTION(NetMulticast,Unreliable) void MulticastShot(FVector_NetQuantize10 Point,FVector_NetQuantizeNormal Normal,bool bMark);
    UFUNCTION(Client,Unreliable) void ClientHit(bool bKill,bool bHead);
    UFUNCTION(NetMulticast,Unreliable) void MulticastReload();
};
