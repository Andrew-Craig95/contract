#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRules.h"
#include "OperatorSentry.h"
#include "OperatorArmory.h"
#include "OperatorAudio.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorFx.h"
#include "OperatorLife.h"
#include "OperatorWeaponData.h"
#include "ContractWeaponMath.h"
#include "Engine/DamageEvents.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace {
bool TraceShots(){
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("OperatorTraceShots"));
    return Enabled;
}
// The same number on every machine: people have their player ID (256 and up), bots and range dummies count up from 1 by team and seat.
// -1 is nobody, or scenery. -2 is something that can be hit but has no number, like the sentry gun.
int32 NumberOf(const AActor* Who){
    if(const auto* C=Cast<AOperatorCharacter>(Who)){
        if(const auto* PS=C->GetPlayerState();PS&&PS->GetPlayerId()>0)return PS->GetPlayerId();
        return C->Team==0||C->Team==1?C->Team*5+C->Seat+1:-2;
    }
    return Cast<AOperatorSentry>(Who)?-2:-1;
}
/** What the shooter was doing when the round left. Taken before anything the shot itself changes. */
struct FShotState {float Speed=0,Spread=0,Heat=0;};
// One line per event. OPERATOR.md describes it, Tools/Analytics reads it.
void ShotLog(const TCHAR* Event,const AOperatorCharacter* Shooter,uint16 Id,const FString& Rest){
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SHOT v=2 event=%s player=%d id=%d time=%.4f%s"),Event,NumberOf(Shooter),int32(Id),Shooter->GetWorld()->GetTimeSeconds(),*Rest);
}
FString WeaponName(const UOperatorWeaponData* W){FString Name=GetNameSafe(W);Name.RemoveFromStart(TEXT("DA_"));return Name;}
FString ShotText(const UOperatorWeaponData* W,const FShotState& S){
    return FString::Printf(TEXT(" weapon=%s speed=%.1f spread=%.4f recoil=%.2f"),*WeaponName(W),S.Speed,S.Spread,S.Heat);
}
FString HitText(const FHitResult& Hit,bool bHit){
    if(!bHit)return TEXT(" target=-1");
    FString Out=FString::Printf(TEXT(" target=%d point=%.1f,%.1f,%.1f"),NumberOf(Hit.GetActor()),Hit.ImpactPoint.X,Hit.ImpactPoint.Y,Hit.ImpactPoint.Z);
    if(!Hit.BoneName.IsNone())Out+=TEXT(" bone=")+Hit.BoneName.ToString();
    return Out;
}
constexpr float Reach=20000.f;
constexpr float MaxRewind=.2f;     // Slower connections than this have to aim ahead, so that nobody is shot long after reaching cover.
constexpr float ArrivalSlack=.12f;  // Network jitter the server forgives, seconds.
constexpr float PressBuffer=.09f;   // A click just before the gun is ready still counts.
}
UOperatorGun::UOperatorGun(){
    PrimaryComponentTick.bCanEverTick=true;
    SetIsReplicatedByDefault(true);
}
void UOperatorGun::BeginPlay(){
    Super::BeginPlay();
    // Only the scripted check wants the plain pair, because it knows their numbers.
    if(GetOwner()->HasAuthority()&&Carried[0]==OperatorArmory::RangeRifle&&!FString(FCommandLine::Get()).Contains(TEXT("-OperatorCheck="))){Carried[0]=OperatorArmory::M4;Carried[1]=OperatorArmory::Glock;}
    Unpack();
    if(GetOwner()->HasAuthority()){Refill();bAimSync=KeepsMarks();}
    BeginSwap();
}
void UOperatorGun::Unpack(){
    const auto Old=Weapons;Weapons.Reset();
    for(const uint8 I:Carried)Weapons.Add(I==OperatorArmory::None?nullptr:OperatorArmory::Gun(I));if(auto* Blade=OperatorArmory::Gun(OperatorArmory::Knife))Weapons.Add(Blade);
    // A different gun in the same place starts afresh.
    for(int32 I=0;I<Slots;++I)if(!Old.IsValidIndex(I)||!Weapons.IsValidIndex(I)||Old[I]!=Weapons[I]){NextShot[I]=0;Served[I]={};}
}
bool UOperatorGun::IsBlade() const{const auto* W=Weapon();return W&&W->Melee>0;}
void UOperatorGun::Put(int32 I,uint8 Item,const FIntPoint& Rounds){
    GetWorld()->GetTimerManager().ClearTimer(Loading);bReloading=false;bTrigger=false;Carried[I&1]=Item;Unpack();Ammo.SetNum(Weapons.Num());Ammo[I&1]={Rounds.X,Rounds.Y};
    if(Slot!=I){Slot=uint8(I);OnRep_Slot();}else BeginSwap();
}
void UOperatorGun::OnRep_Carried(){Unpack();if(HasBegunPlay())BeginSwap();}
void UOperatorGun::Give(uint8 First,uint8 Second){
    const uint8 Was=Slot;const bool Same=Carried[0]==First&&Carried[1]==Second;Carried[0]=First;Carried[1]=Second;Unpack();
    Slot=HasMain()?0:1;ShownSlot=Slot;LastSlot=1-Slot;Refill();if(!Same||Slot!=Was)BeginSwap();
}
void UOperatorGun::Scope(bool bOn){
    auto* C=Me();const auto* W=Weapon();
    const bool Allowed=bOn&&C&&W&&W->Zoom>0&&!bReloading&&C->CanAct()&&!C->bUnarmed&&C->NadeAim<0&&EquipAge()>=W->EquipTime*.5f;
    if(Allowed&&!bScoped)ScopeAt=Now();
    bScoped=Allowed;
    if(!GetOwner()->HasAuthority())ServerScope(Allowed,Slot);
}
void UOperatorGun::ServerScope_Implementation(bool bOn,uint8 FromSlot){JudgeHeld();
    if(FromSlot==Slot)Scope(bOn);
}
// The camera zooms at nine units per second. Accuracy follows the transition.
bool UOperatorGun::SettledScope() const{return bScoped&&Now()-ScopeAt>=1.f/9.f;}
void UOperatorGun::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UOperatorGun,Carried);DOREPLIFETIME(UOperatorGun,Slot);DOREPLIFETIME(UOperatorGun,bReloading);DOREPLIFETIME(UOperatorGun,bAimSync);
    DOREPLIFETIME_CONDITION(UOperatorGun,Ammo,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UOperatorGun,Acknowledged,COND_OwnerOnly);
}
AOperatorCharacter* UOperatorGun::Me() const{return Cast<AOperatorCharacter>(GetOwner());}
float UOperatorGun::Now() const{return GetWorld()->GetTimeSeconds();}
bool UOperatorGun::IsOwn() const{const auto* C=Me();return C&&C->IsLocallyControlled()&&C->IsPlayerControlled();}
const UOperatorWeaponData* UOperatorGun::Weapon() const{return Weapons.IsValidIndex(Slot)?Weapons[Slot].Get():nullptr;}
int32 UOperatorGun::Loaded() const{
    if(IsBlade())return 1;
    if(!Ammo.IsValidIndex(Slot))return 0;
    return GetOwner()->HasAuthority()?Ammo[Slot].Loaded:Predicted.Available(Ammo[Slot].Loaded,Acknowledged);
}
int32 UOperatorGun::Spare() const{return Ammo.IsValidIndex(Slot)?Ammo[Slot].Spare:0;}
float UOperatorGun::ReloadAge() const{return bReloading?Now()-ReloadAt:-1;}
float UOperatorGun::EquipAge() const{return Now()-SwapAt;}
float UOperatorGun::ShotAge() const{return Now()-SeenShotAt;}
float UOperatorGun::SpreadNow() const{
    const auto* W=Weapon();const auto* C=Me();if(!W||!C)return 0;
    return W->Spread(C->Unsteady(),C->GetCharacterMovement()->IsFalling(),C->bIsCrouched,W->Cool(Heat,Now()-LastShot))+(SettledScope()?0:W->SpreadHip);
}
bool UOperatorGun::PoseRewind(){static const bool On=FParse::Param(FCommandLine::Get(),TEXT("OperatorPoseRewind"))||PoseNewer()>0;return On;}
float UOperatorGun::PoseNewer(){static const float By=FParse::Param(FCommandLine::Get(),TEXT("OperatorPose16"))?.016f:0;return By;}
bool UOperatorGun::KeepsMarks(){static const bool On=FParse::Param(FCommandLine::Get(),TEXT("OperatorAimSync"));return On;}
bool UOperatorGun::KeepsPoses(){return PoseRewind()||TraceShots();}
int32 UOperatorGun::TraceId(const AActor* Who){return NumberOf(Who);}
FString UOperatorGun::TraceName() const{return WeaponName(Weapon());}
float UOperatorGun::TraceSpread() const{   // The server keeps its own count of the heat for people elsewhere.
    const auto* W=Weapon();if(!W||!Me())return 0;
    return GetOwner()->HasAuthority()&&!IsOwn()?AngleNow(W->Cool(ServerHeat,Now()-ServerLast),SettledScope()&&W->Zoom>0):SpreadNow();
}
void UOperatorGun::Refill(){   // The heat stays. The owner isn't told of a refill, and would count on from another number.
    GetWorld()->GetTimerManager().ClearTimer(Loading);bReloading=false;
    Ammo.SetNum(Weapons.Num());
    for(int32 I=0;I<Weapons.Num();++I)if(Weapons[I])Ammo[I]={Weapons[I]->Magazine,Weapons[I]->Reserve};
}
void UOperatorGun::Rearm(){
    if(const uint8 Best=HasMain()?0:1;Slot!=Best){Slot=Best;OnRep_Slot();}
    Refill();
}
void UOperatorGun::Halt(){
    bTrigger=bScoped=false;QueuedUntil=-1;PendingKick=FVector2D::ZeroVector;
    if(GetOwner()->HasAuthority()){GetWorld()->GetTimerManager().ClearTimer(Loading);bReloading=false;}
}

void UOperatorGun::Stow(){Halt();SwapAt=Now();Settle={};}

// --- Owner -----------------------------------------------------------------------------
void UOperatorGun::Press(){
    if(Me()->bUnarmed)return;
    if(Me()->NadeAim>=0)return;
    bTrigger=true;QueuedUntil=Now()+PressBuffer;
    if(Loaded()<=0&&!bReloading&&Me()->CanAct()){
        Me()->Audio->DryFire();bTrigger=false;QueuedUntil=-1;Reload();return;
    }
    TryFire();
}
void UOperatorGun::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn){
    Super::TickComponent(Dt,Type,Fn);
    if(Waiting)MoveArrived();   // Or it has waited long enough.
    const auto* W=Weapon();if(!W)return;
    if(IsOwn()){
        if(QueuedUntil>=Now()||(bTrigger&&W->bAutomatic))TryFire();
        ApplyRecoil(Dt);
    }
    // Reload sounds follow the replicated state, so everyone nearby hears the same thing.
    if(bReloading&&NextCue<3&&ReloadAge()>=W->ReloadTime*W->ReloadCues[NextCue]){
        Me()->Audio->ReloadCue(NextCue++,IsOwn());
        if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>();Fx&&NextCue==1&&W->BoltKind==EOperatorBolt::Cylinder&&GetNetMode()!=NM_DedicatedServer){
            const FRotationMatrix Look(Me()->GetBaseAimRotation());const FVector From=Me()->MuzzlePoint(IsOwn()||Me()->IsViewed())-Look.GetUnitAxis(EAxis::X)*16-Look.GetUnitAxis(EAxis::Y)*4;
            const int32 Spent=Ammo.IsValidIndex(Slot)?W->Magazine-Loaded():W->Magazine;   // Others don't know how many were fired.
            for(int32 I=0;I<Spent;++I)Fx->Case(From+FMath::VRand()*1.5f,Me()->GetVelocity()-Look.GetUnitAxis(EAxis::X)*FMath::FRandRange(20.f,60.f)-Look.GetUnitAxis(EAxis::Y)*FMath::FRandRange(0.f,50.f));
        }
    }
}
void UOperatorGun::TryFire(){
    auto* C=Me();const auto* W=Weapon();
    if(!C||!W||!C->CanAct()||C->bUnarmed||!C->InputAllowed()||C->NadeAim>=0||bReloading||EquipAge()<W->EquipTime||Loaded()<=0)return;
    float& Due=NextShot[Slot];const float T=Now();if(T<Due)return;
    const bool Chain=LastShot>=SwapAt&&T-LastShot<W->Interval()*1.5f;
    float Stamp=-1;   // Also sends a move that was held back, so that it gets there before the shot.
    if(SyncsAim()&&C->GetLocalRole()==ROLE_AutonomousProxy)Stamp=CastChecked<UOperatorMovement>(C->GetCharacterMovement())->SendStamp();
    Heat=W->Cool(Heat,StampPause(Stamp,T-LastShot));LastStamp=Stamp;
    Due=ContractWeapon::NextShot(T,Due,W->Interval(),W->bAutomatic&&Chain);
    LastShot=T;QueuedUntil=-1;
    const FVector Aim=C->GetControlRotation().Vector();
    const uint16 Id=Predicted.Request();
    const FVector From=C->Eye(),Way=Aimed(Aim,Id,AngleNow(Heat,SettledScope()));
    FHitResult Hit;const bool bHit=Trace(From,Way,Hit);
    if(TraceShots())ShotLog(TEXT("predicted"),C,Id,ShotText(W,{float(C->GetVelocity().Size2D()),AngleNow(Heat,SettledScope()),Heat})+HitText(Hit,bHit));
    ShowShot(bHit?Hit.ImpactPoint:From+Way*Reach,Hit.ImpactNormal,OperatorSurfaceOf(Hit),bHit,true);
    if(bNoting){
        if(Noted.Num()>=8)Noted.RemoveAt(0,1,EAllowShrinking::No);
        FNote N;N.Id=Id;N.At=T;N.Spread=AngleNow(Heat,SettledScope());N.Mine=FateOf(Hit,bHit);N.Saw=N.Mine==EFate::Miss?-1:NumberOf(Hit.GetActor());Noted.Add(N);
    }
    PendingKick+=W->Kick(FMath::FloorToInt(Heat));
    C->KickView(W->ViewKick);
    Heat+=1;
    if(Stamp>=0)ServerFireAt(FVector_NetQuantizeNormal(Aim),Id,Slot,Stamp);else ServerFire(FVector_NetQuantizeNormal(Aim),Id,Slot);
}
void UOperatorGun::ApplyRecoil(float Dt){
    auto* C=Me();const auto* W=Weapon();
    if(!C->Controller||!C->CanAct()||C->bUnarmed||!C->InputAllowed()){Settle={};PendingKick=FVector2D::ZeroVector;return;}
    FRotator R=C->Controller->GetControlRotation();
    const float Before=FRotator::NormalizeAxis(R.Pitch);float Pitch=Before;
    if(!PendingKick.IsNearlyZero(.0005)){
        const FVector2D Part=PendingKick*(1-FMath::Exp(-W->KickSpeed*Dt));PendingKick-=Part;
        Pitch=FMath::Clamp(Before+float(Part.Y),-88.f,88.f);R.Yaw+=Part.X;
        Settle.Kick(Before,Pitch);
    }
    // Only give back what the player hasn't already pulled down.
    Pitch=Settle.Step(Pitch,Now()-LastShot,Dt,W->RecoverySpeed);
    R.Pitch=Pitch;C->Controller->SetControlRotation(R);
}
void UOperatorGun::Reload(){
    const auto* W=Weapon();
    if(!W||!Me()->CanAct()||Me()->bUnarmed||Me()->NadeAim>=0||bReloading||Loaded()>=W->Magazine||Spare()<=0||EquipAge()<W->EquipTime*.6f)return;
    bTrigger=bScoped=false;ServerReload();
}
void UOperatorGun::Swap(int32 To){
    if(!Weapons.IsValidIndex(To)||!Weapons[To]||To==Slot||!Me()->CanAct()||Me()->bUnarmed||Me()->NadeAim>=0)return;
    bTrigger=false;QueuedUntil=-1;ServerSwap(To);
}
void UOperatorGun::BeginSwap(){
    bScoped=false;SwapAt=Now();SeenShotAt=-10;Heat=ServerHeat=0;LastStamp=-1;NextCue=3;Predicted.Equip();PendingKick=FVector2D::ZeroVector;
    if(auto* C=Me())C->OnWeaponChanged();
}
void UOperatorGun::OnRep_Slot(){if(ShownSlot!=Slot){LastSlot=ShownSlot;ShownSlot=Slot;}if(auto* C=Me())C->PutAway();BeginSwap();if(auto* C=Me();C&&C->HasActorBegunPlay())C->Audio->Swap(IsOwn());}
void UOperatorGun::OnRep_Reloading(){if(bReloading){ReloadAt=Now();NextCue=0;}else NextCue=3;}

// --- For the overlay -------------------------------------------------------------------
float UOperatorGun::HeatNow() const{const auto* W=Weapon();return W?W->Cool(Heat,Now()-LastShot):0;}
UOperatorGun::EFate UOperatorGun::FateOf(const FHitResult& Hit,bool bHit) const{
    if(const auto* Who=bHit?Cast<AOperatorCharacter>(Hit.GetActor()):nullptr)return !Who->IsAlive()?EFate::Miss:Me()->IsFriend(Who)?EFate::Friend:AOperatorCharacter::ZoneScale(Hit.BoneName,*Weapon())>1?EFate::Head:EFate::Body;
    return bHit&&Cast<AOperatorSentry>(Hit.GetActor())?EFate::Body:EFate::Miss;
}
void UOperatorGun::Note(bool bOn){if(bNoting==bOn)return;bNoting=bOn;Noted.Reset();Judged=Agreed=Hits=0;ServerNote(bOn);}
void UOperatorGun::ServerNote_Implementation(bool bOn){
#if !UE_BUILD_SHIPPING
    bTells=bOn;
#endif
}
void UOperatorGun::ClientFate_Implementation(uint16 Id,uint8 Fate,int32 Met,float Spread){
    for(auto& N:Noted)if(N.Id==Id&&N.Server==EFate::Waiting){N.Server=EFate(FMath::Min(Fate,uint8(EFate::Refused)));N.Met=Met;N.ServerSpread=Spread;++Judged;Agreed+=Agrees(N);Hits+=Hurts(N.Server);return;}
}

// --- Shared ----------------------------------------------------------------------------
float UOperatorGun::AngleNow(float ShotHeat,bool bAimed) const{const auto* C=Me();return AngleAt(C->Unsteady(),C->GetCharacterMovement()->IsFalling(),C->bIsCrouched,ShotHeat,bAimed);}
float UOperatorGun::AngleAt(float Shake,bool bAir,bool bCrouched,float ShotHeat,bool bAimed) const{
    const auto* W=Weapon();return W->Spread(Shake,bAir,bCrouched,ShotHeat)+(bAimed?0:W->SpreadHip);
}
FVector UOperatorGun::Aimed(const FVector& Aim,uint16 Id,float Angle) const{
    const FRandomStream Dice(int32(Id)*7919+Slot*104729+17);
    return Dice.VRandCone(Aim,FMath::DegreesToRadians(Angle));
}
bool UOperatorGun::Trace(const FVector& From,const FVector& Way,FHitResult& Hit) const{
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorShot),true,GetOwner());
    // A blade is wider than a bullet and goes no further than an arm.
    if(IsBlade())return GetWorld()->LineTraceSingleByChannel(Hit,From,From+Way*Weapon()->Melee,ECC_Visibility,Query)||GetWorld()->SweepSingleByChannel(Hit,From,From+Way*Weapon()->Melee,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(16),Query);
    return GetWorld()->LineTraceSingleByChannel(Hit,From,From+Way*Reach,ECC_Visibility,Query);
}
float UOperatorGun::Rewind() const{
    const auto* C=Me();const auto* PC=C?Cast<APlayerController>(C->Controller):nullptr;const auto* Net=PC&&!PC->IsLocalController()?PC->GetNetConnection():nullptr;
    static const bool Off=FParse::Param(FCommandLine::Get(),TEXT("OperatorNoRewind"));
    return Net&&!Off?FMath::Clamp(float(Net->AvgLag),0.f,MaxRewind):0;
}
bool UOperatorGun::TraceBack(const FVector& From,const FVector& Way,FHitResult& Hit,float Ago,bool bPose) const{
    if(Ago<.008f)return Trace(From,Way,Hit);
    // Nobody is moved. The bullet is carried over into each body's own frame instead: where it passed the body then, it passes now.
    FCollisionQueryParams World(SCENE_QUERY_STAT(OperatorShot),true,GetOwner());const FCollisionQueryParams One(SCENE_QUERY_STAT(OperatorShot),true);
    const FVector To=From+Way*(IsBlade()?Weapon()->Melee:Reach);const float When=Now()-Ago;
    TArray<const AOperatorCharacter*,TInlineAllocator<12>> Others;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=Me()&&It->IsAlive()){Others.Add(*It);World.AddIgnoredActor(*It);}
    bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,World);float Best=bHit?Hit.Distance:TNumericLimits<float>::Max();
    for(const auto* O:Others){
        if(bPose){   // One part at a time, so that a head that has ducked since is still where it was.
            for(int32 I=0;I<O->GetMesh()->Bodies.Num();++I)if(const auto* Part=O->GetMesh()->Bodies[I]){
                FTransform Was;if(!O->BoneAt(When,I,Was))continue;
                Was.RemoveScaling();const FTransform Is=Part->GetUnrealWorldTransform();FHitResult Body;
                if(!Part->LineTrace(Body,Is.TransformPositionNoScale(Was.InverseTransformPositionNoScale(From)),Is.TransformPositionNoScale(Was.InverseTransformPositionNoScale(To)),false,false)||Body.Distance>=Best)continue;
                Best=Body.Distance;Hit=Body;bHit=true;
                Hit.BoneName=O->GetMesh()->GetBoneName(Part->InstanceBoneIndex);Hit.Component=O->GetMesh();Hit.HitObjectHandle=FActorInstanceHandle(const_cast<AOperatorCharacter*>(O));
                Hit.TraceStart=From;Hit.TraceEnd=To;Hit.ImpactPoint=Hit.Location=From+Way*Best;
                Hit.Normal=Hit.ImpactNormal=Was.TransformVectorNoScale(Is.InverseTransformVectorNoScale(Body.ImpactNormal));
            }
            continue;
        }
        const FTransform Then=O->BodyAt(When),Here=O->GetMesh()->GetComponentTransform();FHitResult Body;
        if(O->GetMesh()->LineTraceComponent(Body,Here.TransformPosition(Then.InverseTransformPosition(From)),Here.TransformPosition(Then.InverseTransformPosition(To)),One)){
            // The component trace returned coordinates in today's pose. Restore the original shot ray.
            Body.ImpactPoint=Then.TransformPosition(Here.InverseTransformPosition(Body.ImpactPoint));
            Body.Location=Body.ImpactPoint;
            Body.Normal=Body.ImpactNormal=Then.TransformVectorNoScale(Here.InverseTransformVectorNoScale(Body.ImpactNormal));
            Body.TraceStart=From;Body.TraceEnd=To;
            Body.Distance=float(FVector::Dist(From,Body.ImpactPoint));
            if(Body.Distance<Best){Best=Body.Distance;Hit=Body;bHit=true;}
        }
    }
    return bHit&&(!IsBlade()||Cast<AOperatorCharacter>(Hit.GetActor()))?true:IsBlade()?Trace(From,Way,Hit):bHit;
}
void UOperatorGun::ShowShot(const FVector& End,const FVector& Normal,EOperatorSurface Surface,bool bHit,bool bOwn){
    SeenShotAt=Now();++Fired;
    if(GetNetMode()==NM_DedicatedServer)return;
    auto* C=Me();const auto* W=Weapon();if(!C||!W)return;
    const bool FirstPerson=bOwn||C->IsViewed();
    const FVector Muzzle=C->MuzzlePoint(FirstPerson);
    if(W->Melee>0){
        C->Audio->Shot(*W,Muzzle,bOwn);if(FirstPerson&&!bOwn)C->KickView(W->ViewKick);
        if(bHit){if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>())Fx->Impact(End,Normal,Surface);C->Audio->Impact(Surface,End);}
        return;
    }
    C->Audio->Shot(*W,Muzzle,bOwn);C->FlashMuzzle(FirstPerson);if(auto* Life=!W->bQuiet?GetWorld()->GetSubsystem<UOperatorLife>():nullptr)Life->Startle(Muzzle);
    if(FirstPerson&&!bOwn)C->KickView(W->ViewKick);
    if(!bOwn)C->Audio->PassBy(Muzzle,End);
    if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>()){
        Fx->Tracer(Muzzle,End);
        if(bHit)Fx->Impact(End,Normal,Surface);
        const FRotationMatrix Look(C->GetBaseAimRotation());
        const FVector Right=Look.GetUnitAxis(EAxis::Y),Up=Look.GetUnitAxis(EAxis::Z);
        const FVector Port=Muzzle-Look.GetUnitAxis(EAxis::X)*(W->Grip==EOperatorGrip::Rifle?34:12)+Right*2,Throw=C->GetVelocity()+Right*FMath::FRandRange(150.f,210.f)+Up*FMath::FRandRange(110.f,170.f);
        if(W->BoltKind==EOperatorBolt::Turn){   // It comes out as the bolt is drawn back.
            FTimerHandle H;GetWorld()->GetTimerManager().SetTimer(H,FTimerDelegate::CreateWeakLambda(C,[C,FirstPerson,W]{
                auto* Late=C->GetWorld()->GetSubsystem<UOperatorFx>();if(!Late||!C->IsAlive()||C->Gun->Weapon()!=W)return;
                const FRotationMatrix Now(C->GetBaseAimRotation());Late->Case(C->MuzzlePoint(FirstPerson)-Now.GetUnitAxis(EAxis::X)*34+Now.GetUnitAxis(EAxis::Y)*2,C->GetVelocity()+Now.GetUnitAxis(EAxis::Y)*150+Now.GetUnitAxis(EAxis::Z)*120);
            }),.5f,false);
        }else if(W->BoltKind!=EOperatorBolt::Cylinder)Fx->Case(Port,Throw);   // A revolver keeps its cases until the reload.
    }
    if(bHit)C->Audio->Impact(Surface,End);
}

// --- Server ----------------------------------------------------------------------------
void UOperatorGun::ServerFire_Implementation(FVector_NetQuantizeNormal Aim,uint16 Id,uint8 FromSlot){JudgeHeld();Judge(FVector(Aim),Id,FromSlot,nullptr,-1,0,TEXT("off"));}
float UOperatorGun::StampPause(float Stamp,float ByClock) const{
    const float Period=Me()->GetCharacterMovement()->MinTimeBetweenTimeStampResets;
    return Stamp>=0&&LastStamp>=0&&OperatorRules::StampsCompare(ByClock,Period)?FMath::Max(0.f,OperatorRules::StampGap(Stamp,LastStamp,Period)):ByClock;
}
void UOperatorGun::ServerFireAt_Implementation(FVector_NetQuantizeNormal Aim,uint16 Id,uint8 FromSlot,float Stamp){
    JudgeHeld();   // Shots stay in order.
    if(!bAimSync||!FMath::IsFinite(Stamp)||Stamp<0||Me()->Marks.IsEmpty()){Judge(FVector(Aim),Id,FromSlot,nullptr,-1,0,TEXT("none"));return;}
    Waiting=FHeldShot{FVector(Aim),Id,FromSlot,Stamp,Now()};MoveArrived();
}
void UOperatorGun::MoveArrived(){
    if(!Waiting)return;
    if(Me()->Marks.Num()&&OperatorRules::StampMissing(Waiting->Stamp,Me()->Marks.Last().Stamp,Now()-Waiting->At,Me()->GetCharacterMovement()->MinTimeBetweenTimeStampResets))return;
    JudgeHeld();
}
void UOperatorGun::JudgeHeld(){
    if(!Waiting)return;
    const FHeldShot Shot=*Waiting;Waiting.Reset();const auto& Marks=Me()->Marks;
    if(Marks.IsEmpty()){Judge(Shot.Aim,Shot.Id,Shot.Slot,nullptr,-1,Now()-Shot.At,TEXT("none"));return;}
    // Everything used is the server's own record. The player only says which of their recent moves it was.
    const float Period=Me()->GetCharacterMovement()->MinTimeBetweenTimeStampResets;
    const float Newest=Marks.Last().Stamp;
    const float Previous=OperatorRules::StampsCompare(Now()-ServerLast,Period)?LastStamp:-1.f;
    const float Stamp=OperatorRules::StampWithin(Shot.Stamp,Newest,Previous,Period);
    const auto* Mark=OperatorRules::NearestShotMove(Marks.GetData(),Marks.Num(),Stamp,Previous,Period);
    if(!Mark){Judge(Shot.Aim,Shot.Id,Shot.Slot,nullptr,-1,Now()-Shot.At,TEXT("none"));return;}
    const TCHAR* How=Stamp!=Shot.Stamp&&OperatorRules::StampGap(Shot.Stamp,Newest,Period)<=0?TEXT("limited"):FMath::Abs(OperatorRules::StampGap(Shot.Stamp,Mark->Stamp,Period))<.0005f?TEXT("exact"):TEXT("near");
    // Held back here, or lost and sent again: either way the others have moved on since, and the shot has to look back further.
    // A shot leaves together with the move after the one it names, so it was due when that one came.
    float Late=Now()-Shot.At;
    for(const auto& One:Marks)if(OperatorRules::StampGap(One.Stamp,Stamp,Period)>.0005f){Late=FMath::Max(Late,Now()-One.At);break;}
    if(TraceShots() && Me()->IsPlayerControlled()){
        // Keep the three move ages on the same clock. The server hold is a separate duration.
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_STAMP v=1 player=%d id=%d requestedAgeMs=%.3f boundedAgeMs=%.3f selectedAgeMs=%.3f holdMs=%.3f"),
            NumberOf(Me()),int32(Shot.Id),OperatorRules::StampGap(Newest,Shot.Stamp,Period)*1000,
            OperatorRules::StampGap(Newest,Stamp,Period)*1000,OperatorRules::StampGap(Newest,Mark->Stamp,Period)*1000,
            (Now()-Shot.At)*1000);
    }
    const FOperatorMark Copy=*Mark;Judge(Shot.Aim,Shot.Id,Shot.Slot,&Copy,Stamp,Late,How);
}
void UOperatorGun::Judge(const FVector& Aim,uint16 Id,uint8 FromSlot,const FOperatorMark* Mark,float Stamp,float Late,const TCHAR* How){
    auto Reject=[&](const TCHAR* Why){   // Bots ask again every frame, which would bury the rest.
        if(bTells)ClientFate(Id,uint8(EFate::Refused),-1,0);
        if(const auto* Who=Me();TraceShots()&&Who&&Who->IsPlayerControlled())ShotLog(TEXT("rejected"),Who,Id,FString::Printf(TEXT(" reason=%s"),Why));};
    if(!OperatorRules::NextShotId(Acknowledged,Id)){Reject(TEXT("sequence"));return;}
    if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();M&&M->Extracting())M->ResolveSeals();
    Acknowledged=Id;   // Refused requests are acknowledged too, so the ammo display recovers.
    auto* C=Me();const auto* W=Weapon();
    if(!C||!W||FromSlot!=Slot||!C->CanAct()||C->bUnarmed||C->NadeAim>=0||bReloading||(!IsBlade()&&(!Ammo.IsValidIndex(Slot)||Ammo[Slot].Loaded<=0))){Reject(TEXT("state_or_ammo"));return;}
    const float T=Now();
    if(T-SwapAt<W->EquipTime){Reject(TEXT("drawing"));return;}
    auto& Pace=Served[Slot];
    if(!Pace.Ready(T,W->Interval(),ArrivalSlack)){Reject(TEXT("cadence"));return;}
    const FVector Way=Aim.GetSafeNormal();
    // Networked view updates can trail a flick. Reject invalid and backwards requests.
    if(!C->Controller||Way.ContainsNaN()||!Way.IsNormalized()||
        (C->IsPlayerControlled()&&FVector::DotProduct(C->GetControlRotation().Vector(),Way)<0)){
        Reject(TEXT("direction"));return;
    }
    C->SetUsing(false);
    Pace.Spend(W->Interval());
    ServerHeat=W->Cool(ServerHeat,StampPause(Stamp,T-ServerLast));ServerLast=T;if(!IsOwn())LastStamp=Stamp;
    if(!IsBlade())--Ammo[Slot].Loaded;
    const bool bAimed=SettledScope()&&W->Zoom>0;const float Angle=Mark?AngleAt(Mark->Shake,Mark->bAir,Mark->bCrouched,ServerHeat,bAimed):AngleNow(ServerHeat,bAimed),ShotHeat=ServerHeat;
    const FShotState State={Mark?Mark->Speed:float(C->GetVelocity().Size2D()),Angle,ShotHeat};
    const FVector From=Mark?Mark->Eye:C->Eye(),Path=Aimed(Way,Id,Angle);ServerHeat+=1;const float Ago=Rewind()>0?FMath::Min(Rewind()+Late,MaxRewind):0;
    FHitResult Hit;const bool bHit=TraceBack(From,Path,Hit,PoseRewind()&&Ago>=.008f?FMath::Max(.008f,Ago-PoseNewer()):Ago,PoseRewind());
    if(TraceShots())CompareRewinds(Id,From,Way,Path,ShotHeat,Angle,Ago,Late,How,bAimed,Hit,bHit);
    if(TraceShots()){FHitResult Current;const bool bCurrent=Trace(From,Path,Current);ShotLog(TEXT("present"),C,Id,HitText(Current,bCurrent));}
    if(bTells){const EFate Fate=FateOf(Hit,bHit);ClientFate(Id,uint8(Fate),Fate==EFate::Miss?-1:NumberOf(Hit.GetActor()),Angle);}   // Before the damage: a body that falls was hit.
    float Dealt=0;bool bKill=false;
    FOperatorShot Shot;Shot.End=bHit?Hit.ImpactPoint:From+Path*Reach;Shot.Normal=Hit.ImpactNormal;
    Shot.Surface=uint8(OperatorSurfaceOf(Hit));Shot.bHit=bHit;
    MulticastShot(Shot);
    AOperatorBot::Noise(C,W->Melee>0?700:W->bQuiet?2100:6500);
    if(auto* Victim=bHit?Cast<AOperatorCharacter>(Hit.GetActor()):nullptr;Victim&&Victim->IsAlive()){
        const float Zone=AOperatorCharacter::ZoneScale(Hit.BoneName,*W);
        const bool Behind=W->Melee>0&&FVector::DotProduct(Victim->GetActorForwardVector(),Path.GetSafeNormal2D())>.5f;
        const float Amount=Behind?W->BackStab:W->DamageAt(Hit.Distance,Zone);
        const FPointDamageEvent Event(Amount,Hit,Path,UDamageType::StaticClass());
        Dealt=Victim->TakeDamage(Amount,Event,C->Controller,C);bKill=Dealt>0&&!Victim->IsAlive();
        if(Dealt>0)ClientConfirm(Id,Zone>1.f,bKill);
    }else if(auto* Post=bHit?Cast<AOperatorSentry>(Hit.GetActor()):nullptr){
        Dealt=Post->TakeDamage(W->DamageAt(Hit.Distance,1),FDamageEvent(),C->Controller,C);bKill=Dealt>0&&!Post->Works();
        if(Dealt>0)ClientConfirm(Id,false,bKill);
    }
    if(TraceShots())ShotLog(TEXT("server"),C,Id,ShotText(W,State)+HitText(Hit,bHit)+FString::Printf(TEXT(" rewindMs=%.1f damage=%.1f kill=%d"),Ago*1000,Dealt,int32(bKill)));
}
void UOperatorGun::CompareRewinds(uint16 Id,const FVector& From,const FVector& Way,const FVector& Path,float ShotHeat,float Angle,float Ago,float Late,const TCHAR* How,bool bAimed,const FHitResult& Used,bool bUsed) const{
    const auto* C=Me();if(!C->IsPlayerControlled())return;
    if(bUsed&&Ago>=.008f)if(const auto* Victim=Cast<AOperatorCharacter>(Used.GetActor()))Victim->LogPoseAt(Now()-Ago,Victim->BodyAt(Now()-Ago),Used.BoneName,Used.ImpactPoint);
    auto Met=[&](float Back,bool bPose){FHitResult H;const bool b=TraceBack(From,Path,H,Back,bPose);const int32 Who=b?NumberOf(H.GetActor()):-1;return FString::Printf(TEXT("%d/%s"),Who,Who>0?*H.BoneName.ToString():TEXT("-"));};
    // The same shot under each rule. The later columns ask the old pose a little later and earlier.
    FString Out=TEXT(" body=")+Met(Ago,false)+TEXT(" pose=")+Met(Ago,true);
    for(const int32 Ms:{-32,-16,16,32})Out+=FString::Printf(TEXT(" pose%+d=%s"),Ms,*Met(FMath::Max(.008f,Ago+Ms*.001f),true));
    // spread is the cone that was used, byClock what the present rule gives. byMoves is the cone if the aim settled with the moves and not with the server's frames.
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_COMPARE v=1 player=%d id=%d time=%.4f rewindMs=%.1f used=%s spread=%.4f byClock=%.4f byMoves=%.4f sync=%s lateMs=%.1f heat=%.3f markUs=%.3f stepUs=%.3f poseUs=%.3f%s"),NumberOf(C),int32(Id),Now(),Ago*1000,!PoseRewind()?TEXT("body"):PoseNewer()>0?TEXT("pose-16"):TEXT("pose"),
        Angle,AngleAt(C->ShakeByClock(),C->GetCharacterMovement()->IsFalling(),C->bIsCrouched,ShotHeat,bAimed),AngleAt(C->ShakeByMoves,C->GetCharacterMovement()->IsFalling(),C->bIsCrouched,ShotHeat,bAimed),
        How,Late*1000,ShotHeat,C->MarkCost.Us(),C->StepCost.Us(),C->PoseCost.Us(),*Out);
}
bool UOperatorGun::BotShoot(const FVector& Aim,FVector2D& Kick){
    const auto* W=Weapon();if(!W||!GetOwner()->HasAuthority())return false;
    const int32 Before=Fired;const float Was=W->Cool(ServerHeat,Now()-ServerLast);
    ServerFire_Implementation(FVector_NetQuantizeNormal(Aim),uint16(Acknowledged+1),Slot);
    Kick=W->Kick(FMath::FloorToInt(Was));
    return Fired!=Before;
}
void UOperatorGun::FireAt(const FVector& Target,bool bHarmless){
    auto* C=Me();const auto* W=Weapon();
    if(!C||!W||!C->HasAuthority()||!C->IsAlive()||bReloading)return;
    const FVector From=C->Eye(),Way=(Target-From).GetSafeNormal();
    FHitResult Hit;const bool bHit=Trace(From,Way,Hit);
    FOperatorShot Shot;Shot.End=bHit?Hit.ImpactPoint:From+Way*Reach;Shot.Normal=Hit.ImpactNormal;
    Shot.Surface=uint8(OperatorSurfaceOf(Hit));Shot.bHit=bHit;
    MulticastShot(Shot);
    if(bHarmless||!bHit)return;
    const float Amount=W->DamageAt(Hit.Distance,AOperatorCharacter::ZoneScale(Hit.BoneName,*W));
    Hit.GetActor()->TakeDamage(Amount,FPointDamageEvent(Amount,Hit,Way,UDamageType::StaticClass()),C->Controller,C);
}
void UOperatorGun::MulticastShot_Implementation(const FOperatorShot& S){
    if(IsOwn())return;   // Already shown when the trigger was pulled.
    ShowShot(S.End,S.Normal,EOperatorSurface(S.Surface),S.bHit,false);
}
void UOperatorGun::ClientConfirm_Implementation(uint16 Id,bool bHead,bool bKill){
    auto* C=Me();if(!C||!IsOwn())return;
    if(TraceShots())ShotLog(TEXT("confirmed"),C,Id,FString::Printf(TEXT(" kill=%d"),int32(bKill)));
    C->OnHitConfirmed(bHead,bKill);
}
void UOperatorGun::ServerReload_Implementation(){
    JudgeHeld();
    const auto* W=Weapon();
    if(!W||!Me()->CanAct()||Me()->bUnarmed||Me()->NadeAim>=0||EquipAge()<W->EquipTime*.6f||bReloading||!Ammo.IsValidIndex(Slot)||Ammo[Slot].Loaded>=W->Magazine||Ammo[Slot].Spare<=0)return;
    bScoped=false;Me()->SetUsing(false);bReloading=true;OnRep_Reloading();
    GetWorld()->GetTimerManager().SetTimer(Loading,this,&UOperatorGun::CommitReload,W->ReloadTime*W->ReloadCommit,false);
}
void UOperatorGun::CommitReload(){
    const auto* W=Weapon();if(!W||!Me()->IsAlive()){bReloading=false;return;}
    auto& A=Ammo[Slot];const int32 Add=FMath::Min(W->Magazine-A.Loaded,A.Spare);A.Loaded+=Add;A.Spare-=Add;
    GetWorld()->GetTimerManager().SetTimer(Loading,FTimerDelegate::CreateWeakLambda(this,[this]{bReloading=false;OnRep_Reloading();}),W->ReloadTime*(1-W->ReloadCommit),false);
}
void UOperatorGun::ServerSwap_Implementation(uint8 To){
    JudgeHeld();
    if(!Weapons.IsValidIndex(To)||!Weapons[To]||To==Slot||!Me()->CanAct()||Me()->bUnarmed||Me()->NadeAim>=0)return;
    GetWorld()->GetTimerManager().ClearTimer(Loading);bReloading=false;NextCue=3;
    Me()->SetUsing(false);Slot=To;OnRep_Slot();
}
