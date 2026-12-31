#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "ContractFeedback.h"
#include "ContractWeaponMath.h"
#include "OperatorSurface.h"
#include "OperatorGun.generated.h"
struct FOperatorMark;

class AOperatorCharacter;
class UOperatorWeaponData;

USTRUCT()
struct FOperatorAmmo {
    GENERATED_BODY()
    UPROPERTY() int32 Loaded=0;
    UPROPERTY() int32 Spare=0;
};
/** What everyone except the shooter needs to show one round. */
USTRUCT()
struct FOperatorShot {
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 End;
    UPROPERTY() FVector_NetQuantizeNormal Normal;
    UPROPERTY() uint8 Surface=0;
    UPROPERTY() bool bHit=false;
};

/**
 * Firing, recoil, ammunition and swapping.
 *
 * The owner sees each shot immediately. The server repeats the same trace, using the same
 * spread seed, and is the only side that spends ammunition or deals damage.
 */
UCLASS(ClassGroup=(Operator),meta=(BlueprintSpawnableComponent))
class CONTRACTLAB_API UOperatorGun : public UActorComponent {
    GENERATED_BODY()
public:
    UOperatorGun();
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    void Press();
    void Release(){bTrigger=false;}
    void Reload();
    void Swap(int32 To);
    void SwapLast(){Swap(LastSlot);}
    /** Server only. */
    void Refill();
    /** Uses up most of the magazine, so a reload can be looked at. */
    void SpendForCheck(int32 Keep=1){if(Ammo.IsValidIndex(Slot))Ammo[Slot].Loaded=FMath::Min(Ammo[Slot].Loaded,Keep);}
    void Halt();
    /** Put away for a moment to throw something. */
    void Stow();
    bool IsStowed() const{return EquipAge()<.35f;}

    const UOperatorWeaponData* Weapon() const;
    int32 Loaded() const;
    int32 Spare() const;
    /** Known to be out of rounds. Other players' ammunition isn't sent to everyone. */
    bool IsEmpty() const{return Ammo.IsValidIndex(Slot)&&Loaded()<=0;}
    bool IsReloading() const{return bReloading;}
    float SpreadNow() const;
    // For the traces: the same number and name on every machine, and the cone as this machine counts it.
    static int32 TraceId(const AActor* Who);
    static bool PoseRewind();     // -OperatorPoseRewind: judge hits by the old pose. An experiment, off by default.
    static bool KeepsPoses();
    static float PoseNewer();      // -OperatorPose16: the same, one server frame nearer to now.
    /** The host's -OperatorAimSync, off by default: a shot is judged with the aim its own move ended with. */
    bool SyncsAim() const{return bAimSync;}
    static bool KeepsMarks();
    void MoveArrived();
    FString TraceName() const;
    float TraceSpread() const;
    float ReloadAge() const;
    float EquipAge() const;
    float ShotAge() const;
    int32 ShotsFired() const{return Fired;}
    uint8 CarriedAt(int32 I) const{return Carried[I&1];}

    /** Fires toward a point without needing a player. Used by range dummies. Server only. */
    void FireAt(const FVector& Target,bool bHarmless);
    /** One round for a computer player, through the same server rules as a person's. */
    bool BotShoot(const FVector& Aim,FVector2D& Kick);
    /** Back to the main weapon with full ammunition. Server only. */
    void Rearm();
    /** Items from OperatorArmory, None for an empty first slot. Server only. */
    void Give(uint8 First,uint8 Second);
    /** 0 the main gun, 1 the pistol, 2 the knife. */
    uint8 Held(int32 I) const{return I==2?202:Carried[I&1];}
    /** Loaded and spare rounds in a slot. Server only. */
    FIntPoint AmmoIn(int32 I) const{return Ammo.IsValidIndex(I)?FIntPoint(Ammo[I].Loaded,Ammo[I].Spare):FIntPoint::ZeroValue;}
    /** Takes a gun with the rounds it has. Server only. */
    void Put(int32 I,uint8 Item,const FIntPoint& Rounds);
    bool IsBlade() const;
    int32 InHand() const{return Slot;}
    bool Carries(const UOperatorWeaponData* W) const{return Weapons.Contains(W);}   // Not if it was just dropped.
    bool HasMain() const{return Weapons.IsValidIndex(0)&&Weapons[0];}
    /** Looking through the scope. */
    void Scope(bool bOn);
    bool IsScoped() const{return bScoped;}
    /** For a computer player: brings the scope up if it isn't, and says when it has settled. */
    bool RaiseScope(){if(!bScoped)Scope(true);return SettledScope();}

    // The combat overlay: your own last rounds, as you saw them and as the server judged them. It only asks while it is on.
    enum class EFate:uint8{Waiting,Miss,Body,Head,Friend,Refused};   // Friend: a teammate stopped it, and took no damage.
    struct FNote{uint16 Id=0;float At=0,Spread=0,ServerSpread=0;int32 Saw=-1,Met=-1;EFate Mine=EFate::Miss,Server=EFate::Waiting;};
    void Note(bool bOn);
    bool IsNoting() const{return bNoting;}
    const TArray<FNote>& Notes() const{return Noted;}
    static bool Agrees(const FNote& N){return N.Server==N.Mine&&N.Met==N.Saw;}
    /** Somebody it can hurt. Whether both ends met the same thing is a separate question. */
    static bool Hurts(EFate F){return F==EFate::Body||F==EFate::Head;}
    int32 Judged=0,Agreed=0,Hits=0;
    float HeatNow() const;
private:
    bool bNoting=false,bTells=false;   // The owner wants to know, and the server tells them.
    TArray<FNote> Noted;
    EFate FateOf(const FHitResult& Hit,bool bHit) const;
    UFUNCTION(Server,Reliable) void ServerNote(bool bOn);
    UFUNCTION(Client,Unreliable) void ClientFate(uint16 Id,uint8 Fate,int32 Met,float Spread);
    UPROPERTY() TArray<TObjectPtr<UOperatorWeaponData>> Weapons;
    UPROPERTY(ReplicatedUsing=OnRep_Carried) uint8 Carried[2]={200,201};   // The range's own pair.
    bool bScoped=false;
    float ScopeAt=-10;
    bool SettledScope() const;
    UFUNCTION(Server,Reliable) void ServerScope(bool bOn,uint8 FromSlot);
    UPROPERTY(ReplicatedUsing=OnRep_Slot) uint8 Slot=0;
    UPROPERTY(Replicated) TArray<FOperatorAmmo> Ammo;
    UPROPERTY(ReplicatedUsing=OnRep_Reloading) bool bReloading=false;
    UPROPERTY(Replicated) uint16 Acknowledged=0;

    UPROPERTY(Replicated) bool bAimSync=false;
    float LastStamp=-1;   // Of the last shot, on either end.
    struct FHeldShot{FVector Aim;uint16 Id;uint8 Slot;float Stamp,At;};TOptional<FHeldShot> Waiting;   // Got here before its move.
    void JudgeHeld();
    void Judge(const FVector& Aim,uint16 Id,uint8 FromSlot,const FOperatorMark* Mark,float Stamp,float Late,const TCHAR* How);
    /** Time since the last shot by the stamps of both, which the two ends agree on. By the clock if either is missing. */
    float StampPause(float Stamp,float ByClock) const;
    ContractFeedback::Magazine Predicted;
    ContractFeedback::Recovery Settle;
    bool bTrigger=false;
    int32 LastSlot=1,ShownSlot=0,Fired=0,NextCue=3;
    static constexpr int32 Slots=3;   // The main gun, the pistol and the knife. Each waits for its own next shot, also while it is put away.
    float NextShot[Slots]={0,0,0};
    ContractWeapon::Cadence Served[Slots];
    float QueuedUntil=-1,LastShot=-10,Heat=0;
    float ServerLast=-10,ServerHeat=0;
    float SwapAt=-10,ReloadAt=-10,SeenShotAt=-10;
    FVector2D PendingKick=FVector2D::ZeroVector;
    FTimerHandle Loading;

    AOperatorCharacter* Me() const;
    float Now() const;
    bool IsOwn() const;
    void TryFire();
    void ApplyRecoil(float Dt);
    /** Half the cone a round leaves in, degrees. */
    float AngleNow(float ShotHeat,bool bAimed) const;
    float AngleAt(float Shake,bool bAir,bool bCrouched,float ShotHeat,bool bAimed) const;
    FVector Aimed(const FVector& Aim,uint16 Id,float Angle) const;
    bool Trace(const FVector& From,const FVector& Way,FHitResult& Hit) const;
    /** The same trace, against everyone as this player saw them when they fired. Server only. */
    /** What the shot met Ago seconds back. By body, or by every part of it in the pose it had then. */
    bool TraceBack(const FVector& From,const FVector& Way,FHitResult& Hit,float Ago,bool bPose) const;
    /** How long ago a player's screen is, seconds. */
    float Rewind() const;
    void CompareRewinds(uint16 Id,const FVector& From,const FVector& Way,const FVector& Path,float ShotHeat,float Angle,float Ago,float Late,const TCHAR* How,bool bAimed,const FHitResult& Used,bool bUsed) const;
    void ShowShot(const FVector& End,const FVector& Normal,EOperatorSurface Surface,bool bHit,bool bOwn);
    void BeginSwap();
    void CommitReload();
    void Unpack();
    UFUNCTION() void OnRep_Carried();
    UFUNCTION() void OnRep_Slot();
    UFUNCTION() void OnRep_Reloading();
    UFUNCTION(Server,Reliable) void ServerFire(FVector_NetQuantizeNormal Aim,uint16 Id,uint8 FromSlot);
    UFUNCTION(Server,Reliable) void ServerFireAt(FVector_NetQuantizeNormal Aim,uint16 Id,uint8 FromSlot,float Stamp);
    UFUNCTION(Server,Reliable) void ServerReload();
    UFUNCTION(Server,Reliable) void ServerSwap(uint8 To);
    UFUNCTION(NetMulticast,Unreliable) void MulticastShot(const FOperatorShot& Shot);
    UFUNCTION(Client,Unreliable) void ClientConfirm(uint16 Id,bool bHead,bool bKill);
};
