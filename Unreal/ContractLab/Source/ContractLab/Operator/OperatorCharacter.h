#pragma once
#include "CoreMinimal.h"
#include "ContractMovement.h"
#include "OperatorAnim.h"
#include "OperatorJump.h"
#include "GameFramework/Character.h"
#include "OperatorView.h"
#include "OperatorContracts.h"
#include "OperatorCharacter.generated.h"

class UAnimSequence;
class UCameraComponent;
class UOperatorAudio;
class UOperatorGun;
/** Where the server had someone, and how steady, at the end of one of their moves. */
struct FOperatorMark {float Stamp=0,At=0,Shake=0,Speed=0;FVector Eye=FVector::ZeroVector;bool bAir=false,bCrouched=false;};
class UOperatorWeaponData;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class CONTRACTLAB_API UOperatorMovement : public UContractMovement {
    GENERATED_BODY()
public:
    UOperatorMovement();
    virtual float LoadoutSpeed() const override;
    virtual float GetMaxSpeed() const override;
    virtual void Stepped(float Step) override;
    virtual float StepState() const override;
    virtual void SetStepState(float Value) override;
    /** The stamp of the last move. Sends that move first if it was being held back. Owning client only. */
    float SendStamp();
protected:
    virtual void MoveAutonomous(float Stamp,float Dt,uint8 Flags,const FVector& Accel) override;
};

/**
 * The player body: movement input, camera, health and presentation.
 * Gun rules live in UOperatorGun, sound in UOperatorAudio, poses in UOperatorAnim.
 */
UCLASS()
class CONTRACTLAB_API AOperatorCharacter : public ACharacter {
    GENERATED_BODY()
public:
    AOperatorCharacter(const FObjectInitializer& Init);
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* From,AActor* Causer) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnStartCrouch(float HalfHeight,float Scaled) override;
    virtual void OnEndCrouch(float HalfHeight,float Scaled) override;
    virtual void CalcCamera(float Dt,FMinimalViewInfo& Out) override;
    virtual FVector GetPawnViewLocation() const override{return Eye();}

    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> Arms;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> ArmsGun;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> BodyGun;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UOperatorGun> Gun;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UOperatorAudio> Audio;

    /** Eye height above the feet, cm. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Body") float StandingEye=164.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Body") float CrouchedEye=118.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Body",meta=(Units="s")) float CrouchTime=.16f;
    /** A jump pressed this long before landing still happens. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Body",meta=(Units="s")) float JumpBuffer=OperatorJump::BufferSeconds;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Body",meta=(Units="deg")) float GunFov=62.f;

    UPROPERTY(ReplicatedUsing=OnRep_Health,BlueprintReadOnly) float Health=100.f;

    UPROPERTY(Replicated,BlueprintReadOnly) uint8 Armor=0;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bHelmet=false;
    /** Speeds up every objective, for either side. Left behind on death. */
    UPROPERTY(Replicated,BlueprintReadOnly) bool bKit=false;

    /** Carried grenades, by AOperatorGrenade::EKind. */
    UPROPERTY(Replicated) uint8 Nades[4]={0,0,0,0};
    /** The one in your hand, or -1. A key takes it out, fire throws it, right mouse lobs it, another weapon puts it away. */
    UPROPERTY(ReplicatedUsing=OnRep_Nade) int8 NadeAim=-1;
    int32 NadePin=0;                        // Yours: 1 fire is held down, 2 right mouse is.
    static constexpr float NadeDraw=.45f;   // Before it can be thrown.
    void ReadyNade(int32 Kind);
    void NextNade();
    void PutNadeAway();
    void PullPin(bool bShort);
    void LetGo(bool bShort);
    void ThrowNade();
    UFUNCTION(Server,Reliable) void ServerReady(int8 Kind);
    UFUNCTION(Server,Reliable) void ServerThrow(uint8 Kind,FVector_NetQuantizeNormal Aim,bool bShort=false);
    /** How unsteady the aim still is, as a share of running speed. It lags behind the feet when you stop. */
    float Unsteady() const;
    /** Blinded by a flash, 0 to 1. Server only. */
    void Dazzle(float Power);
    float DazzleAt=-100,DazzlePower=0;
    float DazzleNow() const;

    /** Where the body was at a moment up to a third of a second ago. Server only, for shots that took time to arrive. */
    FTransform BodyAt(float When) const;
    /** Where one of the mesh's physics bodies was, pose and all. False if nobody remembers. */
    bool BoneAt(float When,int32 Body,FTransform& Out) const;
    float Settle(float From,float Dt) const;   // How far the aim comes to rest in that time.
    float ShakeByMoves=0;   // The same, counted inside the steps of each move, so that both ends agree. Used with -OperatorAimSync.
    float ShakeByClock() const{return Shake;}
    TArray<FOperatorMark> Marks;   // The last moves of a player elsewhere. Server only.
    struct FCost{uint64 Cycles=0;int32 Times=0;double Us() const{return Times?FPlatformTime::ToMilliseconds64(Cycles)*1000/Times:0;}};   // For the traces.
    static inline FCost MarkCost;static inline FCost StepCost;static inline FCost PoseCost;static inline int32 HeldMovesSent=0;
    /** One line per frame for people, with -OperatorTraceMovement. */
    void TraceMove(float Dt);
    FVector TracedVelocity=FVector::ZeroVector;
    /** Saves the pose as the frame ends, which is what others are sent. Past is written before anyone moves, so it is a frame old. */
    void KeepPose(UWorld* World,ELevelTick Kind,float Dt);
    struct FPose{float At;TArray<FTransform,TInlineAllocator<24>> Bones;};TArray<FPose> Poses;   // One for each of the mesh's physics bodies, in the world.
    void LogPoseAt(float When,const FTransform& Then,FName Bone,const FVector& Impact) const;

    UPROPERTY(ReplicatedUsing=OnRep_Transferred) bool bTransferred=false;
    UFUNCTION() void OnRep_Transferred();
    bool IsAlive() const{return Health>0&&!bTransferred;}
    /** -1 outside a match. Teammates can't hurt each other. */
    UPROPERTY(ReplicatedUsing=OnRep_Team) int8 Team=-1;
    /** Held in place before a round. Looking around still works. */
    UPROPERTY(Replicated,BlueprintReadOnly) bool bFrozen=false;
    /** Which of the team's five operators this is. */
    UPROPERTY(ReplicatedUsing=OnRep_Team,BlueprintReadOnly) uint8 Seat=0;
    /** Carrying the trophy. Slow and unable to jump, unless the gun has been dropped. */
    UPROPERTY(Replicated) bool bHauling=false;
    UPROPERTY(Replicated) bool bUnarmed=false;
    UPROPERTY(Replicated) bool bLight=false;   // A perk: the trophy hardly slows this one.
    UPROPERTY(Replicated) bool bQuick=false;   // A gift: runs a tenth faster.
    bool IsBurdened() const{return bHauling&&!bUnarmed;}
    /** While carrying: first drops the gun, then the trophy. */
    UFUNCTION(Server,Reliable) void ServerDrop();
    /** What the use key would do here, and how far along it is in percent. The match decides. */
    UPROPERTY(Replicated) EOperatorUse Prompt=EOperatorUse::None;
    UPROPERTY(Replicated) uint8 PromptPart=0;
    void SetPrompt(EOperatorUse What,uint8 Part){Prompt=What;PromptPart=Part;}
    void SetUsing(bool bOn);
    bool IsUsing() const{return bUsing;}
    void SetTeam(int32 To,int32 InSeat){Team=int8(To);Seat=uint8(InSeat);OnRep_Team();}
    bool IsFriend(const AOperatorCharacter* Other) const{return Other&&Team>=0&&Other->Team==Team;}
    /** True when the local screen shows this operator's own view, by playing or spectating. */
    bool IsViewed() const;
    /** Another gun is about to be drawn: whoever sees these hands sees the old one go first. */
    void PutAway();
    bool CanAct() const{return IsAlive()&&!bFrozen;}
    bool InputAllowed() const;
    /** Where bullets start, and where the camera sits. */
    FVector Eye() const{return GetActorLocation()+FVector(0,0,EyeOffset);}
    UStaticMesh* ShownModel() const;
    FVector MuzzlePoint(bool bOwn) const;
    static float ZoneScale(FName Bone,const UOperatorWeaponData& Weapon);

    void KickView(const FVector& Amount){View.Kick(Amount,ViewDice);}
    void FlashMuzzle(bool bOwn);
    void OnWeaponChanged();
    void OnHitConfirmed(bool bHead,bool bKill);
    void Revive(const FTransform& At);

    // Read by the HUD.
    float HitAt=-10,HurtAt=-10,FinishAt=-10;
    bool bFinishHead=false;
    /** Which way each recent hit travelled. Hits from about the same place share an entry, so two shooters show as two. */
    struct FHurt{FVector Way;float At;};
    TArray<FHurt> Hurts;
    /** Where the shot that killed you came from. The view from above turns that way. */
    float KillerYaw=0,AimYawAtDeath=0;bool bKillerKnown=false;
    bool bHitHead=false,bHitKill=false;
    float LandPenalty=0;
    float LastTopSpeed=0;
    int32 StepsTaken=0;

    // Test hooks. They use the same paths as the keys.
    void DoJump(){JumpPressed();}
    void DoWalk(bool bOn){CastChecked<UOperatorMovement>(GetCharacterMovement())->bWalkRequested=bOn;}
private:
    UPROPERTY() TObjectPtr<UPointLightComponent> FlashLight;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FlashCards;   // Two first-person, two for the body.
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Flinches;
    UPROPERTY() TObjectPtr<UAnimSequence> Flinch;
    FOperatorView View;
    FRandomStream ViewDice{71};
    FVector2f PoseSpeed=FVector2f::ZeroVector;
    float EyeOffset=0,CrouchBlend=0,AirBlend=0,Gait=0,FlashLeft=0,FallSpeed=0,FeetZ=0,StepSmooth=0;
    OperatorJump::Input JumpInput;
    float Shake=0,NadeAt=-10;
    bool bNadeGo=false,bThrowQueued=false,bQueuedShort=false;
    FVector QueuedAim=FVector::ZeroVector;
    void ReleaseQueuedThrow();
    UFUNCTION(Client,Reliable) void ClientUtilityReset();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> InHand[2];   // A grenade, in place of the gun.
    UFUNCTION() void OnRep_Nade();
    uint64 FlashFrame=0;
    bool bFeetKnown=false,bFell=false,bUsing=false;
    float FellAt=-10;
    UFUNCTION(Server,Reliable) void ServerLift(int32 Sequence,int32 Pad);
    UFUNCTION(Server,Reliable) void ServerUse(bool bOn);
    UFUNCTION(Client,Reliable) void ClientDazzle(float Power);
    struct FPast{float At;FTransform Body;FVector Head;bool Crouched;};TArray<FPast> Past;
    FTransform MeshRest,GripRest;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Models[2];   // The gun in your own hands, and on the body.
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mags[2];
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Bolts[2];
    FVector MuzzleShift[2]={FVector::ZeroVector,FVector::ZeroVector};
    float ScopeBlend=0,PinPull=0;
    /** The gun in your own hands, and on the body. */
    void Dress(int32 I);
    FOperatorPose Drawn,Leaving;      // The last first-person pose, and the one of a gun that is being put away.
    float LeaveAt=-10,LeaveTime=0,RaiseFrom=0;
    bool bPutAway=false;

    void Pose(float Dt);
    void MoveCamera(float Dt);
    void Footsteps(float Before,float Dt);
    void Fall(const FVector& Push);
    bool FloorBelow(FHitResult& Hit) const;
    void Forward(float V);void Right(float V);void Turn(float V);void Look(float V);
    void JumpPressed();void WalkOn();void WalkOff();void CrouchOn();void CrouchOff();
    void ScopeOn();void ScopeOff();void FireOn();void FireOff();void ReloadKey();void Primary();void Sidearm();void Last();
    UPROPERTY() TObjectPtr<class UPhysicsAsset> HitShape;    // What bullets test.
    UPROPERTY() TObjectPtr<class UPhysicsAsset> FallShape;   // What a falling body rolls with.
    UFUNCTION() void OnRep_Health(float Before);
    UFUNCTION() void OnRep_Team();
    UFUNCTION(NetMulticast,Unreliable) void MulticastHurt(FVector_NetQuantizeNormal From,FName Bone,bool bKilled);
};
