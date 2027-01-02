#include "OperatorCharacter.h"
#include "OperatorRules.h"
#include "OperatorArmory.h"
#include "OperatorGrenade.h"
#include "OperatorAnim.h"
#include "OperatorAudio.h"
#include "OperatorBot.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorRoster.h"
#include "OperatorFx.h"
#include "OperatorGun.h"
#include "OperatorWeaponData.h"
#include "ContractGame.h"
#include "ContractMoveMath.h"
#include "ContractFeedback.h"
#include "ContractHandling.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

namespace {
constexpr float HalfStanding=90.f,HalfCrouched=66.f;
const FName Grip(TEXT("HandGrip_R")),Barrel(TEXT("Muzzle"));
}

#if !UE_BUILD_SHIPPING
namespace {
// Only the local viewmodel receives overrides. Prepare the complete set
// before applying it so a missing magazine material cannot give a mixed A/B.
void PreviewM4Finish(UStaticMeshComponent* Body,UStaticMeshComponent* Magazine,UStaticMeshComponent* Bolt,bool bApply){
    struct FSlot { UStaticMeshComponent* Part; int32 Index; UMaterialInterface* Finish; };
    TArray<FSlot,TInlineAllocator<8>> Slots;
    for(auto* Part:{Body,Magazine,Bolt})Part->EmptyOverrideMaterials();
    if(!bApply)return;
    for(auto* Part:{Body,Magazine,Bolt}){
        if(!Part->GetStaticMesh()||Part->GetNumMaterials()==0){
            UE_LOG(LogTemp,Error,TEXT("OPERATOR_M4_FINISH missing mesh or material on %s"),*Part->GetName());
            return;
        }
        for(int32 Index=0;Index<Part->GetNumMaterials();++Index){
            const auto* Original=Part->GetMaterial(Index);
            const FString Name=GetNameSafe(Original);
            const FString Path=FString::Printf(TEXT("/Game/Operator/M4Finish/%s.%s"),*Name,*Name);
            auto* Finish=LoadObject<UMaterialInterface>(nullptr,*Path);
            if(!Finish){
                UE_LOG(LogTemp,Error,TEXT("OPERATOR_M4_FINISH missing %s. Run SetupOperator.ps1 -Rebuild m4finish"),*Path);
                return;
            }
            Slots.Add(FSlot{Part,Index,Finish});
        }
    }
    for(const auto& Slot:Slots)Slot.Part->SetMaterial(Slot.Index,Slot.Finish);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_M4_FINISH applied slots=%d"),Slots.Num());
}
}
#endif

// --- Movement --------------------------------------------------------------------------
UOperatorMovement::UOperatorMovement(){
    SetCrouchedHalfHeight(HalfCrouched);
    MaxWalkSpeedCrouched=185.f;
    MaxStepHeight=38.f;
    JumpZVelocity=OperatorJump::Impulse;
    GravityScale=OperatorJump::Gravity/980.f;
    AirProjectionCap=OperatorJump::AirProjection;
#if !UE_BUILD_SHIPPING
    if(float Every=0;FParse::Value(FCommandLine::Get(),TEXT("OperatorStampPeriod="),Every))MinTimeBetweenTimeStampResets=Every;   // To see the stamps start over without waiting four minutes. Both ends need it.
#endif
    bRunPhysicsWithNoController=true;   // Range dummies have no controller.
}
float UOperatorMovement::LoadoutSpeed() const{
    const auto* C=Cast<AOperatorCharacter>(CharacterOwner);
    const auto* W=C&&C->Gun?C->Gun->Weapon():nullptr;
    const float Gift=C&&C->bQuick?1.1f:1.f;
    if(C&&C->bUnarmed)return 570.f*Gift;
    return Gift*(W?W->RunSpeed:550.f)*(C&&C->IsBurdened()?(C->bLight?.85f:C->bKit?.75f:.6f):1.f);
}
float UOperatorMovement::GetMaxSpeed() const{
    // A heavy landing costs a little speed, but a clean hop never touches the ground long enough to pay.
    const auto* C=Cast<AOperatorCharacter>(CharacterOwner);
    return Super::GetMaxSpeed()*(C&&IsMovingOnGround()&&LandingWindow<=0?1-C->LandPenalty:1);
}

// --- Setup -----------------------------------------------------------------------------
AOperatorCharacter::AOperatorCharacter(const FObjectInitializer& Init)
    :Super(Init.SetDefaultSubobjectClass<UOperatorMovement>(CharacterMovementComponentName)){
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=true;SetReplicatingMovement(true);
    SetNetUpdateFrequency(64);SetMinNetUpdateFrequency(30);
    JumpMaxCount=1;JumpMaxHoldTime=0;
    GetCapsuleComponent()->InitCapsuleSize(34,HalfStanding);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    EyeOffset=StandingEye-HalfStanding;

    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(GetCapsuleComponent());
    Camera->bUsePawnControlRotation=true;
    Camera->bEnableFirstPersonFieldOfView=Camera->bEnableFirstPersonScale=true;
    Camera->FirstPersonScale=.6f;   // Shrinks the arms toward the eye so they don't enter walls.

    // Bullets hit this mesh's physics bodies, so it must animate even when nobody renders it.
    USkeletalMeshComponent* Body=GetMesh();
    Body->SetRelativeLocationAndRotation(FVector(0,0,-HalfStanding),FRotator(0,-90,0));
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Body->SetCollisionObjectType(ECC_Pawn);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Body->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
    Body->bOwnerNoSee=true;

    auto Skeletal=[this](const TCHAR* Name,USceneComponent* Parent,FName Socket,bool bMine){
        auto* C=CreateDefaultSubobject<USkeletalMeshComponent>(Name);
        C->SetupAttachment(Parent,Socket);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->bOnlyOwnerSee=bMine;C->bOwnerNoSee=!bMine;C->SetCastShadow(!bMine);
        C->SetFirstPersonPrimitiveType(bMine?EFirstPersonPrimitiveType::FirstPerson:EFirstPersonPrimitiveType::WorldSpaceRepresentation);
        return C;
    };
    Arms=Skeletal(TEXT("Arms"),Camera,NAME_None,true);
    ArmsGun=Skeletal(TEXT("ArmsGun"),Arms,Grip,true);
    BodyGun=Skeletal(TEXT("BodyGun"),Body,Grip,false);
    for(int32 K=0;K<6;++K){
        static const TCHAR* Names[]={TEXT("ArmsModel"),TEXT("BodyModel"),TEXT("ArmsMag"),TEXT("BodyMag"),TEXT("ArmsBolt"),TEXT("BodyBolt")};
        const int32 I=K%2;auto* C=CreateDefaultSubobject<UStaticMeshComponent>(Names[K]);(K>3?Bolts:K>1?Mags:Models)[I]=C;
        C->SetupAttachment(I?BodyGun:ArmsGun);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->bOnlyOwnerSee=!I;C->bOwnerNoSee=I!=0;C->SetCastShadow(I!=0);
        C->SetFirstPersonPrimitiveType(I?EFirstPersonPrimitiveType::WorldSpaceRepresentation:EFirstPersonPrimitiveType::FirstPerson);
    }
    for(int32 I=0;I<2;++I){
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(I?TEXT("BodyNade"):TEXT("ArmsNade"));InHand[I]=C;
        C->SetupAttachment(I?BodyGun:ArmsGun);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetVisibility(false);
        C->bOnlyOwnerSee=!I;C->bOwnerNoSee=I!=0;C->SetCastShadow(I!=0);
        C->SetFirstPersonPrimitiveType(I?EFirstPersonPrimitiveType::WorldSpaceRepresentation:EFirstPersonPrimitiveType::FirstPerson);
    }
    for(int32 I=0;I<4;++I){
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Flash%d"),I));
        C->SetupAttachment(I<2?ArmsGun:BodyGun,Barrel);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);C->SetVisibility(false);C->bOnlyOwnerSee=I<2;C->bOwnerNoSee=I>=2;
        C->SetFirstPersonPrimitiveType(I<2?EFirstPersonPrimitiveType::FirstPerson:EFirstPersonPrimitiveType::None);
        FlashCards.Add(C);
    }
    FlashLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
    FlashLight->SetupAttachment(GetCapsuleComponent());
    FlashLight->SetIntensity(0);FlashLight->SetAttenuationRadius(420);FlashLight->SetCastShadows(false);
    FlashLight->SetLightColor(FLinearColor(1,.66f,.32f));

    Gun=CreateDefaultSubobject<UOperatorGun>(TEXT("Gun"));
    Audio=CreateDefaultSubobject<UOperatorAudio>(TEXT("Audio"));
}
void AOperatorCharacter::BeginPlay(){
    // Assets first: the gun component asks for sockets during its own BeginPlay.
    MeshRest=GetMesh()->GetRelativeTransform();
    if(auto* Manny=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"))){
        for(auto* M:{GetMesh(),Arms.Get()}){M->SetSkeletalMesh(Manny);M->SetAnimInstanceClass(UOperatorAnim::StaticClass());}
        if(const auto* Socket=Manny->FindSocket(Grip))GripRest=FTransform(Socket->RelativeRotation,Socket->RelativeLocation);
        // The first-person copy is only arms. Everything near the eye goes.
        Arms->HideBoneByName(TEXT("neck_01"),PBO_None);
        Arms->HideBoneByName(TEXT("thigh_l"),PBO_None);Arms->HideBoneByName(TEXT("thigh_r"),PBO_None);
        FallShape=HitShape=GetMesh()->GetPhysicsAsset();
        if(const auto* Roster=LoadObject<UOperatorRoster>(nullptr,TEXT("/Game/Operator/Teams/DA_Roster.DA_Roster"));Roster&&Roster->Hits)HitShape=Roster->Hits;
        if(HitShape!=FallShape)GetMesh()->SetPhysicsAsset(HitShape,true);   // Also on a dedicated server, which is the one that decides.
        OnRep_Team();
    }else UE_LOG(LogTemp,Error,TEXT("OPERATOR mannequin missing. Run Tools/SetupOperator.ps1"));
    auto* Card=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_MuzzleFlash.M_MuzzleFlash"));
    // Draw the cards once, too small to see, so the first shot doesn't wait for their shader.
    for(auto& C:FlashCards){C->SetStaticMesh(Card);C->SetMaterial(0,Glow);C->SetRelativeScale3D(FVector(.002f));C->SetVisibility(true);}
    FlashLight->SetIntensity(.01f);FlashLeft=.3f;
    for(const TCHAR* N:{TEXT("Front_Lgt_01"),TEXT("Front_Lgt_02"),TEXT("Front_Med_01"),TEXT("Back_Med_01")})
        Flinches.Add(LoadObject<UAnimSequence>(nullptr,*FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_%s.MM_HitReact_%s"),N,N)));
    Super::BeginPlay();
    if(UOperatorGun::KeepsPoses())FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&AOperatorCharacter::KeepPose);
    if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>())Fx->Ready();
    if(HasAuthority()&&!GetWorld()->GetAuthGameMode<AOperatorMatch>())for(int32 K=0;K<4;++K)Nades[K]=OperatorArmory::Nade(K).Most;
    OnWeaponChanged();
}
void AOperatorCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorCharacter,bTransferred);
    DOREPLIFETIME(AOperatorCharacter,bLight);DOREPLIFETIME(AOperatorCharacter,bQuick);DOREPLIFETIME_CONDITION(AOperatorCharacter,NadeAim,COND_SkipOwner);DOREPLIFETIME(AOperatorCharacter,Armor);DOREPLIFETIME(AOperatorCharacter,bHelmet);DOREPLIFETIME(AOperatorCharacter,bKit);DOREPLIFETIME(AOperatorCharacter,Health);DOREPLIFETIME(AOperatorCharacter,Team);DOREPLIFETIME(AOperatorCharacter,Seat);DOREPLIFETIME(AOperatorCharacter,bFrozen);DOREPLIFETIME(AOperatorCharacter,bHauling);DOREPLIFETIME(AOperatorCharacter,bUnarmed);
    DOREPLIFETIME_CONDITION(AOperatorCharacter,Nades,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AOperatorCharacter,Prompt,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AOperatorCharacter,PromptPart,COND_OwnerOnly);
}
bool AOperatorCharacter::IsViewed() const{
    if(GetNetMode()==NM_DedicatedServer)return false;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    return PC&&PC->IsLocalController()&&PC->GetViewTarget()==this;
}
void AOperatorCharacter::OnRep_Team(){
    if(Team<0||GetNetMode()==NM_DedicatedServer)return;
    const auto* Roster=LoadObject<UOperatorRoster>(nullptr,TEXT("/Game/Operator/Teams/DA_Roster.DA_Roster"));
    const auto* Looks=Roster?&(Team==0?Roster->Blue:Roster->Orange):nullptr;
    if(!Looks||Looks->IsEmpty())return;
    const FOperatorLook& Look=(*Looks)[Seat%Looks->Num()];
    for(auto* M:{GetMesh(),Arms.Get()}){
        // The hit volumes stay the same whoever is worn, so no operator is harder to hit.
        USkeletalMesh* Worn=M==GetMesh()?Look.Mesh:Look.Arms;
        if(Worn&&M->GetSkeletalMeshAsset()!=Worn){M->EmptyOverrideMaterials();M->SetSkeletalMesh(Worn);if(HitShape&&M==GetMesh())M->SetPhysicsAsset(HitShape,true);}
        for(int32 I=0;I<M->GetNumMaterials();++I)if(auto* Paint=M->CreateDynamicMaterialInstance(I)){
            Paint->SetVectorParameterValue(TEXT("Paint Tint"),Look.Paint);Paint->SetVectorParameterValue(TEXT("LogoTint"),Look.Accent);
        }
    }
    // Sleeves and trousers in the team's colour under a dark vest are what tell people from walls, as in Counter-Strike: no outline and no glow. Skin, boots and gear keep their own.
    // Each map has its own shades, chosen with -Tour Look against that map's walls. Blue stays blue and orange orange, as on the HUD.
    struct FKit{const TCHAR* Map;FLinearColor Cloth[2],Vest[2];};
    static const FKit Kits[]={
        {TEXT("Cala"),{{.13f,.30f,.74f},{.60f,.17f,.03f}},{{.035f,.05f,.09f},{.10f,.055f,.03f}}},     // Pale stone, teal shutters.
        {TEXT("Arena"),{{.12f,.31f,.74f},{.58f,.18f,.03f}},{{.035f,.05f,.09f},{.09f,.055f,.035f}}},   // Concrete, half of it in shade.
        {TEXT(""),{{.10f,.26f,.66f},{.56f,.18f,.035f}},{{.03f,.045f,.08f},{.09f,.055f,.035f}}}};      // Customs and the rest: brick and steel.
    const FString Level=GetWorld()->GetMapName();const FKit* Kit=Kits;while(*Kit->Map&&!Level.Contains(Kit->Map))++Kit;
    const FLinearColor Cloth=Kit->Cloth[Team==0?0:1],Vest=Kit->Vest[Team==0?0:1];
    const TArray<FName> Slots=GetMesh()->GetMaterialSlotNames();
    for(int32 I=0;I<Slots.Num();++I)if(auto* Paint=Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(I))){
        const float Mix=Slots[I]==TEXT("Uniform")?.85f:Slots[I]==TEXT("Helmet")?.3f:0;
        Paint->SetVectorParameterValue(TEXT("Team"),Cloth);Paint->SetVectorParameterValue(TEXT("Gear"),Vest);Paint->SetScalarParameterValue(TEXT("TeamMix"),Mix);
    }
}
void AOperatorCharacter::OnWeaponChanged(){
    const bool Nade=NadeAim>=0;if(!bPutAway||Nade){LeaveAt=-10;RaiseFrom=0;}bPutAway=false;
    if(!Gun->Weapon())return;
    for(int32 I=0;I<2;++I){if(Nade)AOperatorGrenade::Shape(InHand[I],uint8(NadeAim));InHand[I]->SetVisibility(Nade,true);InHand[I]->SetHiddenInGame(I?BodyGun->bHiddenInGame:Arms->bHiddenInGame,true);InHand[I]->SetRelativeLocation(FVector(0,2.f,1.f));}
    Dress(1);if(LeaveAt<0)Dress(0);
}
void AOperatorCharacter::PutAway(){
    const float Now=GetWorld()->GetTimeSeconds();const auto* W=Gun->Weapon();
    if(!W||!Drawn.Weapon||!Gun->Carries(Drawn.Weapon)||NadeAim>=0||bUnarmed||!IsAlive()||!((IsLocallyControlled()&&IsPlayerControlled())||IsViewed()))return;
    if(LeaveAt<0){   // Changing one's mind on the way down changes only what comes up.
        Leaving=Drawn;LeaveAt=Now;LeaveTime=ContractHandling::PutAwayTime(W->EquipTime);
    }
    RaiseFrom=LeaveAt+LeaveTime-Now;bPutAway=true;
}
void AOperatorCharacter::Dress(int32 I){
    const auto* W=Gun->Weapon();if(!W)return;const bool Nade=NadeAim>=0;
    if(!I){if(W->Melee>0||Nade)Arms->HideBoneByName(TEXT("upperarm_l"),PBO_None);else Arms->UnHideBoneByName(TEXT("upperarm_l"));}   // One hand is enough.
    {
        auto* M=I?BodyGun.Get():ArmsGun.Get();M->SetSkeletalMesh(W->Mesh);if(W->Skin)M->SetMaterial(0,W->Skin);else M->EmptyOverrideMaterials();
        // With a model of its own, the skeletal gun stays as an unseen holder.
        M->SetVisibility(!W->Model);Models[I]->SetStaticMesh(W->Model);Models[I]->SetVisibility(W->Model!=nullptr);Models[I]->SetRelativeLocation(W->Seat);
        Mags[I]->SetStaticMesh(W->MagazineModel);Mags[I]->SetVisibility(W->MagazineModel&&W->BoltKind!=EOperatorBolt::Cylinder);Mags[I]->SetRelativeLocation(W->Seat);
        Bolts[I]->SetStaticMesh(W->BoltModel);Bolts[I]->SetVisibility(W->BoltModel!=nullptr);Bolts[I]->SetRelativeTransform(FTransform(W->Seat));
#if !UE_BUILD_SHIPPING
        static const bool bFinish=FParse::Param(FCommandLine::Get(),TEXT("OperatorM4Finish"));
        if(bFinish&&I==0&&GetNetMode()==NM_Standalone&&GetWorld()->GetAuthGameMode<AOperatorRange>()){
            PreviewM4Finish(Models[0].Get(),Mags[0].Get(),Bolts[0].Get(),
                !Nade&&IsPlayerControlled()&&IsLocallyControlled()&&W==OperatorArmory::Gun(OperatorArmory::M4));
        }
#endif
        if(Nade){M->SetVisibility(false);Models[I]->SetVisibility(false);Mags[I]->SetVisibility(false);Bolts[I]->SetVisibility(false);}
        MuzzleShift[I]=W->Model&&M->DoesSocketExist(Barrel)?M->GetSocketTransform(Barrel,RTS_Component).InverseTransformPosition(W->MuzzleAt+W->Seat):FVector::ZeroVector;
    }
}

// --- Grenades --------------------------------------------------------------------------
void AOperatorCharacter::OnRep_Nade(){bThrowQueued=false;NadeAt=GetWorld()->GetTimeSeconds();OnWeaponChanged();if(NadeAim<0)Gun->Stow();}
void AOperatorCharacter::ReadyNade(int32 Kind){
    Kind&=3;if(NadeAim==Kind){PutNadeAway();return;}
    if(!CanAct()||!InputAllowed()||bUnarmed||!Nades[Kind])return;
    SetUsing(false);NadeAim=int8(Kind);NadePin=0;bNadeGo=false;Gun->Stow();OnRep_Nade();if(!HasAuthority())ServerReady(NadeAim);
}
void AOperatorCharacter::NextNade(){for(int32 I=1;I<=4;++I){const int32 K=(FMath::Max<int32>(NadeAim,-1)+I)%4;if(Nades[K]&&K!=NadeAim){ReadyNade(K);return;}}}
void AOperatorCharacter::PutNadeAway(){if(NadeAim<0)return;NadeAim=-1;NadePin=0;bNadeGo=false;OnRep_Nade();if(!HasAuthority())ServerReady(-1);}
void AOperatorCharacter::ServerReady_Implementation(int8 Kind){
    if(Kind< -1||Kind>=4||(Kind>=0&&(!CanAct()||bUnarmed||!Nades[Kind]))){
        PutNadeAway();ClientUtilityReset();return;
    }
    SetUsing(false);NadeAim=Kind<0?int8(-1):Kind;Gun->Stow();OnRep_Nade();
}
void AOperatorCharacter::PullPin(bool bShort){if(NadeAim>=0&&!NadePin&&CanAct()&&InputAllowed())NadePin=bShort?2:1;}
void AOperatorCharacter::LetGo(bool bShort){if(NadeAim>=0&&NadePin==(bShort?2:1))bNadeGo=true;}   // Thrown from Tick, once it is all the way out.
void AOperatorCharacter::ThrowNade(){
    const int32 Kind=NadeAim;const bool Short=NadePin==2;if(Kind<0)return;
    if(!CanAct()||!InputAllowed()||!Nades[Kind]){PutNadeAway();return;}
    NadePin=0;bNadeGo=false;
    if(!HasAuthority()){NadeAim=-1;OnRep_Nade();}
    KickView(FVector(-1.6f,.6f,-1.2f));ServerThrow(uint8(Kind),GetControlRotation().Vector(),Short);
}
void AOperatorCharacter::ClientUtilityReset_Implementation(){
    NadeAim=-1;NadePin=0;bNadeGo=false;OnRep_Nade();
}
void AOperatorCharacter::ServerThrow_Implementation(uint8 Kind,FVector_NetQuantizeNormal Aim,bool bShort){
    if(bThrowQueued)return;
    if(!OperatorRules::CanThrow(NadeAim,Kind,CanAct()&&!bUnarmed,Kind<4?Nades[Kind]:0)||
        Aim.ContainsNaN()||!Aim.IsNormalized()||
        (IsPlayerControlled()&&FVector::DotProduct(GetControlRotation().Vector(),Aim)<0)){
        UE_LOG(LogTemp,Verbose,TEXT("OPERATOR_THROW rejected held=%d kind=%d"),int32(NadeAim),int32(Kind));
        PutNadeAway();if(IsPlayerControlled())ClientUtilityReset();return;
    }
    // Reliable draw and release can arrive in the same packet. Wait out the draw on the server.
    QueuedAim=Aim;bQueuedShort=bShort;bThrowQueued=true;ReleaseQueuedThrow();
}
void AOperatorCharacter::ReleaseQueuedThrow(){
    if(!bThrowQueued||GetWorld()->GetTimeSeconds()-NadeAt<NadeDraw)return;
    bThrowQueued=false;
    const uint8 Kind=uint8(NadeAim);const FVector Aim=QueuedAim;const bool bShort=bQueuedShort;
    auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>();
    PutNadeAway();
    if(Match&&Match->Extracting())Match->ResolveSeals();
    if(Kind>=4||!CanAct()||bUnarmed||!Nades[Kind]||(Match&&!Match->CanFight()))return;
    if(Match&&!IsPlayerControlled())++Match->Thrown[Kind];
    SetUsing(false);if(Match&&Match->IsLive())Match->Warn(this,Kind,Aim,bShort);
    if(Match){--Nades[Kind];if(auto* PS=GetPlayerState<AOperatorPlayer>())PS->Nade[Kind]=Nades[Kind];}   // The range never runs out.
    Gun->Stow();AOperatorGrenade::Throw(this,Kind,Aim,bShort);
}
void AOperatorCharacter::Dazzle(float Power){
    if(auto* Bot=Cast<AOperatorBot>(Controller)){if(Power>.15f)Bot->Blind(Power*3);}
    DazzleAt=GetWorld()->GetTimeSeconds();DazzlePower=Power;
    if(IsPlayerControlled()&&!IsLocallyControlled())ClientDazzle(Power);
}
void AOperatorCharacter::ClientDazzle_Implementation(float Power){DazzleAt=GetWorld()->GetTimeSeconds();DazzlePower=Power;}
float AOperatorCharacter::DazzleNow() const{
    const float Age=GetWorld()->GetTimeSeconds()-DazzleAt,Full=1.8f*DazzlePower,Fade=1.7f*DazzlePower;
    return IsAlive()&&DazzlePower>0?FMath::Min(1.f,DazzlePower*1.5f)*FMath::Clamp(1-(Age-Full)/FMath::Max(Fade,.05f),0.f,1.f):0;
}

// --- Input -----------------------------------------------------------------------------
void AOperatorCharacter::SetupPlayerInputComponent(UInputComponent* I){
    Super::SetupPlayerInputComponent(I);
    using Me=AOperatorCharacter;
    I->BindAxis(TEXT("MoveForward"),this,&Me::Forward);I->BindAxis(TEXT("MoveRight"),this,&Me::Right);
    I->BindAxis(TEXT("Turn"),this,&Me::Turn);I->BindAxis(TEXT("LookUp"),this,&Me::Look);
    I->BindAction(TEXT("Jump"),IE_Pressed,this,&Me::JumpPressed);
    I->BindAction(TEXT("Walk"),IE_Pressed,this,&Me::WalkOn);I->BindAction(TEXT("Walk"),IE_Released,this,&Me::WalkOff);
    I->BindAction(TEXT("Crouch"),IE_Pressed,this,&Me::CrouchOn);I->BindAction(TEXT("Crouch"),IE_Released,this,&Me::CrouchOff);
    I->BindAction(TEXT("Fire"),IE_Pressed,this,&Me::FireOn);I->BindAction(TEXT("Fire"),IE_Released,this,&Me::FireOff);
    I->BindAction(TEXT("Scope"),IE_Pressed,this,&Me::ScopeOn);I->BindAction(TEXT("Scope"),IE_Released,this,&Me::ScopeOff);
    I->BindAction(TEXT("Reload"),IE_Pressed,this,&Me::ReloadKey);
    I->BindAction(TEXT("Rifle"),IE_Pressed,this,&Me::Primary);I->BindAction(TEXT("Pistol"),IE_Pressed,this,&Me::Sidearm);
    I->BindAction(TEXT("PreviousWeapon"),IE_Pressed,this,&Me::Last);
    {FInputKeyBinding Blade(FInputChord(EKeys::Three),IE_Pressed);Blade.bConsumeInput=false;Blade.KeyDelegate.GetDelegateForManualSet().BindLambda([this](){if(InputAllowed()){PutNadeAway();Gun->Swap(2);}});I->KeyBindings.Add(Blade);}
    {FInputKeyBinding Four(FInputChord(EKeys::Four),IE_Pressed);Four.bConsumeInput=false;Four.KeyDelegate.GetDelegateForManualSet().BindLambda([this](){NextNade();});I->KeyBindings.Add(Four);}
    static const FKey Keys[]={EKeys::Z,EKeys::C,EKeys::X,EKeys::V};   // Take one out. The same key puts it back.
    for(int32 K=0;K<4;++K){
        FInputKeyBinding Down(FInputChord(Keys[K]),IE_Pressed);Down.bConsumeInput=false;
        Down.KeyDelegate.GetDelegateForManualSet().BindLambda([this,K](){ReadyNade(K);});
        I->KeyBindings.Add(Down);
    }
}
bool AOperatorCharacter::InputAllowed() const{const auto* PC=Cast<AOperatorController>(Controller);return !PC||(!PC->bSettingsOpen&&!PC->bShopOpen);}
void AOperatorCharacter::Forward(float V){if(Controller&&CanAct()&&InputAllowed())AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(),V);}
void AOperatorCharacter::Right(float V){if(Controller&&CanAct()&&InputAllowed())AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),V);}
void AOperatorCharacter::Turn(float V){const auto* PC=Cast<AContractController>(Controller);if(InputAllowed())AddControllerYawInput(V*(Gun->IsScoped()?1/Gun->Weapon()->Zoom:1.f)*(PC?PC->Sensitivity:.18f));}
void AOperatorCharacter::Look(float V){const auto* PC=Cast<AContractController>(Controller);if(InputAllowed())AddControllerPitchInput(V*(Gun->IsScoped()?1/Gun->Weapon()->Zoom:1.f)*(PC?PC->Sensitivity*(PC->bInvertY?-1:1):.18f));}
void AOperatorCharacter::JumpPressed(){
    // One press or wheel notch is one jump. Holding the key never repeats it.
    const float Now=GetWorld()->GetTimeSeconds();
    const auto* Move=GetCharacterMovement();
    const bool Allowed=CanAct()&&InputAllowed()&&!IsBurdened()&&(Move->IsMovingOnGround()||Move->IsFalling());
    if(JumpInput.Update(Now,Allowed,Move->IsMovingOnGround(),true,JumpBuffer))Jump();
}
void AOperatorCharacter::WalkOn(){DoWalk(true);}
void AOperatorCharacter::WalkOff(){DoWalk(false);}
void AOperatorCharacter::CrouchOn(){if(CanAct()&&InputAllowed())Crouch();}
void AOperatorCharacter::CrouchOff(){UnCrouch();}
void AOperatorCharacter::FireOn(){if(NadeAim>=0){PullPin(false);return;}if(CanAct()&&InputAllowed())Gun->Press();}
void AOperatorCharacter::ScopeOn(){if(NadeAim>=0){PullPin(true);return;}if(InputAllowed())Gun->Scope(true);}
void AOperatorCharacter::ScopeOff(){LetGo(true);Gun->Scope(false);}
void AOperatorCharacter::FireOff(){LetGo(false);Gun->Release();}
void AOperatorCharacter::ReloadKey(){if(InputAllowed()&&NadeAim<0)Gun->Reload();}
void AOperatorCharacter::Primary(){PutNadeAway();if(InputAllowed()&&!bFrozen)Gun->Swap(0);}
void AOperatorCharacter::Sidearm(){PutNadeAway();if(InputAllowed()&&!bFrozen)Gun->Swap(1);}
void AOperatorCharacter::Last(){if(NadeAim>=0){PutNadeAway();return;}if(InputAllowed())Gun->SwapLast();}

void AOperatorCharacter::ServerLift_Implementation(int32 Sequence,int32 Pad){
    if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->LiftAction(this,Sequence,Pad);
}
void AOperatorCharacter::SetUsing(bool bOn){
    if(bOn)if(const auto* S=GetWorld()->GetGameState<AOperatorState>();S&&S->Phase==EOperatorPhase::Extract){
        if(IsLocallyControlled()&&IsPlayerControlled()&&CanAct()){
            const FVector Here=AOperatorMatch::Feet(this);
            const int32 Pad=S->Lifts.IndexOfByPredicate([&](const FOperatorLiftState& L){
                const FVector D=Here-L.Center;return OperatorTower::Inside(D.X,D.Y,D.Z);
            });
            ServerLift(S->TowerRound,Pad);
        }
        return;
    }
    if(bUsing==bOn)return;bUsing=bOn;
    if(!HasAuthority())ServerUse(bOn);
    else if(auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>())Match->UseChanged(this);
}
void AOperatorCharacter::ServerDrop_Implementation(){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->DropKey(this);}
void AOperatorCharacter::ServerUse_Implementation(bool bOn){
    if(bOn)if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();M&&M->Extracting())return;
    SetUsing(bOn);
}

// --- Movement events -------------------------------------------------------------------
void AOperatorCharacter::OnStartCrouch(float H,float Scaled){
    Super::OnStartCrouch(H,Scaled);
    // The capsule centre drops at once on the ground. Hold the eye still and let it glide.
    if(GetCharacterMovement()->bCrouchMaintainsBaseLocation)EyeOffset+=Scaled;
}
void AOperatorCharacter::OnEndCrouch(float H,float Scaled){
    Super::OnEndCrouch(H,Scaled);
    if(GetCharacterMovement()->bCrouchMaintainsBaseLocation)EyeOffset-=Scaled;
}
bool AOperatorCharacter::FloorBelow(FHitResult& Hit) const{
    const auto& Floor=GetCharacterMovement()->CurrentFloor;
    if(Floor.IsWalkableFloor()){Hit=Floor.HitResult;return true;}
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorFloor),false,this);
    const FVector At=GetActorLocation();
    return GetWorld()->LineTraceSingleByChannel(Hit,At,At-FVector(0,0,HalfStanding+40),ECC_Visibility,Query);
}
void AOperatorCharacter::Landed(const FHitResult& Hit){
    Super::Landed(Hit);
    auto* Move=CastChecked<UOperatorMovement>(GetCharacterMovement());
    Move->LandingWindow=ContractMotor::LandingGrace;
    if(FallSpeed>900)LandPenalty=FMath::GetMappedRangeValueClamped(FVector2f(900,1500),FVector2f(.12f,.45f),FallSpeed);
    if(FallSpeed>280){
        const bool Own=IsLocallyControlled()&&IsPlayerControlled();
        if(GetNetMode()!=NM_DedicatedServer)Audio->Land(OperatorSurfaceOf(Hit),GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),FMath::Clamp(FallSpeed/1200,0.f,1.f),Own);
        if(Own)View.Land(FallSpeed);
        if(HasAuthority())AOperatorBot::Noise(this,1500);
    }
    FallSpeed=0;
}

// --- Frame -----------------------------------------------------------------------------
FTransform AOperatorCharacter::BodyAt(float When) const{
    for(int32 I=Past.Num()-1;I>=0;--I)if(Past[I].At<=When){
        if(I+1==Past.Num())return Past[I].Body;
        FTransform Out;Out.Blend(Past[I].Body,Past[I+1].Body,(When-Past[I].At)/FMath::Max(Past[I+1].At-Past[I].At,.0001f));return Out;
    }
    return Past.Num()?Past[0].Body:GetMesh()->GetComponentTransform();
}
bool AOperatorCharacter::BoneAt(float When,int32 Body,FTransform& Out) const{
    int32 I=Poses.Num()-1;while(I>0&&Poses[I].At>When)--I;
    if(I<0||!Poses[I].Bones.IsValidIndex(Body))return false;
    Out=Poses[I].Bones[Body];
    if(Poses.IsValidIndex(I+1)&&Poses[I+1].Bones.IsValidIndex(Body))Out.Blend(Poses[I].Bones[Body],Poses[I+1].Bones[Body],FMath::Clamp((When-Poses[I].At)/FMath::Max(Poses[I+1].At-Poses[I].At,.0001f),0.f,1.f));
    return true;
}
void AOperatorCharacter::KeepPose(UWorld* World,ELevelTick,float){
    if(World!=GetWorld()||!HasAuthority())return;
    if(!IsAlive()){Poses.Reset();return;}
    const uint64 Began=FPlatformTime::Cycles64();
    const float T=World->GetTimeSeconds();while(Poses.Num()&&Poses[0].At<T-.35f)Poses.RemoveAt(0,1,EAllowShrinking::No);
    FPose One;One.At=T;const auto& Bones=GetMesh()->GetComponentSpaceTransforms();const FTransform Body=GetMesh()->GetComponentTransform();
    for(const FBodyInstance* X:GetMesh()->Bodies)One.Bones.Add(X&&Bones.IsValidIndex(X->InstanceBoneIndex)?Bones[X->InstanceBoneIndex]*Body:Body);
    if(Poses.Num()&&Poses.Last().Bones.Num()&&One.Bones.Num()&&FVector::Dist(Poses.Last().Bones[0].GetLocation(),One.Bones[0].GetLocation())>250)Poses.Reset();   // Moved by the game, not on foot.
    Poses.Add(MoveTemp(One));PoseCost.Cycles+=FPlatformTime::Cycles64()-Began;++PoseCost.Times;
}
float AOperatorCharacter::Settle(float From,float Dt) const{
    const auto* W=Gun->Weapon();const float Run=W?W->RunSpeed:550.f,Now=float(GetVelocity().Size2D())/Run;
    const float Rate=FMath::GetMappedRangeValueClamped(FVector2f(530,590),FVector2f(2.6f,4.6f),W&&W->Zoom>0?530.f:Run);
    return OperatorRules::RecoverAim(From,Now,Dt,Rate,GetCharacterMovement()->IsMovingOnGround(),ContractFeedback::SteadyFraction);
}
void UOperatorMovement::Stepped(float Step){
    if(auto* C=Cast<AOperatorCharacter>(CharacterOwner);C&&C->Gun){
        const uint64 Began=FPlatformTime::Cycles64();C->ShakeByMoves=C->Settle(C->ShakeByMoves,Step);
        C->StepCost.Cycles+=FPlatformTime::Cycles64()-Began;++C->StepCost.Times;
    }
}
float UOperatorMovement::StepState() const{const auto* C=Cast<AOperatorCharacter>(CharacterOwner);return C?C->ShakeByMoves:0;}
void UOperatorMovement::SetStepState(float Value){if(auto* C=Cast<AOperatorCharacter>(CharacterOwner))C->ShakeByMoves=Value;}
float UOperatorMovement::SendStamp(){
    const auto* D=GetPredictionData_Client_Character();if(D&&D->PendingMove.IsValid())++AOperatorCharacter::HeldMovesSent;
    FlushServerMoves();return D?D->CurrentTimeStamp:-1;
}
void UOperatorMovement::MoveAutonomous(float Stamp,float Dt,uint8 Flags,const FVector& Accel){
    Super::MoveAutonomous(Stamp,Dt,Flags,Accel);
    auto* C=Cast<AOperatorCharacter>(CharacterOwner);if(!C||!C->HasAuthority()||!C->Gun||!UOperatorGun::KeepsMarks())return;
    const uint64 Began=FPlatformTime::Cycles64();
    auto& Marks=C->Marks;
    while(Marks.Num()&&(Marks.Num()>=64||FMath::Abs(OperatorRules::StampGap(Stamp,Marks[0].Stamp,MinTimeBetweenTimeStampResets))>.3f))Marks.RemoveAt(0,1,EAllowShrinking::No);
    Marks.Add({Stamp,float(GetWorld()->GetTimeSeconds()),C->ShakeByMoves,float(Velocity.Size2D()),C->Eye(),IsFalling(),bool(C->bIsCrouched)});
    C->MarkCost.Cycles+=FPlatformTime::Cycles64()-Began;++C->MarkCost.Times;
    C->Gun->MoveArrived();
}
float AOperatorCharacter::Unsteady() const{return Gun->SyncsAim()&&GetLocalRole()!=ROLE_SimulatedProxy?ShakeByMoves:Shake;}
void AOperatorCharacter::LogPoseAt(float When,const FTransform& Then,FName Bone,const FVector& Impact) const{
    if(Past.IsEmpty())return;
    int32 I=Past.Num()-1;
    while(I>0&&Past[I].At>When)--I;
    const auto& A=Past[I];const auto& B=Past[FMath::Min(I+1,Past.Num()-1)];
    const float Alpha=FMath::Clamp((When-A.At)/FMath::Max(.0001f,B.At-A.At),0.f,1.f);
    const FVector HeadThen=FMath::Lerp(A.Head,B.Head,Alpha);
    const FTransform Here=GetMesh()->GetComponentTransform();
    const FVector Proxy=Then.TransformPosition(Here.InverseTransformPosition(GetMesh()->GetBoneLocation(TEXT("head"))));
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_POSE target=%s bone=%s impact=%s crouch=%d/%d headErrorCm=%.2f"),
        *GetName(),*Bone.ToString(),*Impact.ToString(),int32(A.Crouched),int32(bIsCrouched),FVector::Dist(Proxy,HeadThen));
}
void AOperatorCharacter::TraceMove(float Dt){
    static const bool Wanted=FParse::Param(FCommandLine::Get(),TEXT("OperatorTraceMovement"));
    if(!Wanted||!IsPlayerControlled()||Dt<=0||(GetNetMode()==NM_Client&&!IsLocallyControlled()))return;
    auto* Move=CastChecked<UOperatorMovement>(GetCharacterMovement());
    const TCHAR* Side=TEXT("local");FString Stamp;   // The time the client gave the move. Both ends know it, so it lines the two logs up.
    if(GetNetMode()==NM_Client){Side=TEXT("client");if(const auto* D=Move->GetPredictionData_Client_Character())Stamp=FString::Printf(TEXT(" move=%.4f"),D->CurrentTimeStamp);}
    else if(!IsLocallyControlled()){Side=TEXT("server");if(const auto* D=Move->GetPredictionData_Server_Character())Stamp=FString::Printf(TEXT(" move=%.4f"),D->CurrentClientTimeStamp);}
    const FVector V=GetVelocity(),A=(V-TracedVelocity)/Dt,Wish=Move->GetCurrentAcceleration()/FMath::Max(1.f,Move->GetMaxAcceleration()),P=GetActorLocation();TracedVelocity=V;
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_MOVE v=1 side=%s player=%d time=%.4f dt=%.5f%s pos=%.1f,%.1f,%.1f yaw=%.1f input=%.2f,%.2f vel=%.1f,%.1f speed=%.1f accel=%.0f,%.0f grounded=%d crouch=%d walk=%d weapon=%s run=%.0f shake=%.4f penalty=%.4f spread=%.4f"),
        Side,UOperatorGun::TraceId(this),GetWorld()->GetTimeSeconds(),Dt,*Stamp,P.X,P.Y,P.Z,GetControlRotation().Yaw,Wish.X,Wish.Y,V.X,V.Y,V.Size2D(),A.X,A.Y,
        int32(Move->IsMovingOnGround()),int32(bIsCrouched),int32(Move->bWalkRequested),*Gun->TraceName(),Move->LoadoutSpeed(),Unsteady(),ContractFeedback::MotionPenalty(Unsteady()),Gun->TraceSpread());
}
void AOperatorCharacter::Tick(float Dt){
    Super::Tick(Dt);
    if(HasAuthority()&&GetNetMode()!=NM_Standalone){
        const FTransform Body=GetMesh()->GetComponentTransform();const float T=GetWorld()->GetTimeSeconds();
        if(!IsAlive()||(Past.Num()&&FVector::Dist(Past.Last().Body.GetLocation(),Body.GetLocation())>250))Past.Reset();   // Moved by the game, not on foot.
        while(Past.Num()&&Past[0].At<T-.35f)Past.RemoveAt(0,1,EAllowShrinking::No);
        if(IsAlive())Past.Add({T,Body,GetMesh()->GetBoneLocation(TEXT("head")),bool(bIsCrouched)});
    }
    FlashLeft-=Dt;
    if(FlashLeft<=0&&GFrameCounter>FlashFrame+1&&FlashLight->Intensity>0){FlashLight->SetIntensity(0);for(auto& C:FlashCards)C->SetVisibility(false);}
    auto* Move=GetCharacterMovement();
    if(bPressedJump&&Move->IsFalling())StopJumping();
    // Landed runs while still falling. Wait for walking so Jump() goes into the
    // next predicted move, with the same compressed flag as a fresh press.
    if(JumpInput.Until>=0){
        const float Now=GetWorld()->GetTimeSeconds();
        const bool Allowed=Now<=JumpInput.Until&&CanAct()&&InputAllowed()&&!IsBurdened()&&IsLocallyControlled();
        if(JumpInput.Update(Now,Allowed,Move->IsMovingOnGround(),false,JumpBuffer))Jump();
    }
    LandPenalty=FMath::Max(0.f,LandPenalty-Dt*1.1f);
    if(!IsAlive()){MoveCamera(Dt);return;}
    if(Move->IsFalling())FallSpeed=FMath::Max(FallSpeed,-float(GetVelocity().Z)/OperatorJump::Rate);
    {   // Stopping is not enough: the aim takes a moment to follow, longer with a heavy gun.
        Shake=Settle(Shake,Dt);
    }
    TraceMove(Dt);
    if(HasAuthority()&&bThrowQueued)ReleaseQueuedThrow();
    if(NadeAim>=0&&IsLocallyControlled()&&IsPlayerControlled()){
        if(!CanAct()||bUnarmed||!InputAllowed()){NadePin=0;bNadeGo=false;if(!CanAct()||bUnarmed)PutNadeAway();}
        else if(bNadeGo&&GetWorld()->GetTimeSeconds()-NadeAt>=NadeDraw)ThrowNade();
    }
    LastTopSpeed=FMath::Max(LastTopSpeed*FMath::Exp(-Dt*.25f),float(GetVelocity().Size2D()));

    // Gait drives the legs, the view bob and the footsteps together.
    const float Speed=GetVelocity().Size2D(),Before=Gait;
    const bool Ground=Move->IsMovingOnGround();
    const float Stride=FMath::GetMappedRangeValueClamped(FVector2f(180,520),FVector2f(205,310),Speed);
    if(Ground&&Speed>20)Gait=FMath::Frac(Gait+Speed*Dt/Stride);
    if(Ground)Footsteps(Before,Dt);
    MoveCamera(Dt);
    Pose(Dt);
}
void AOperatorCharacter::Footsteps(float Before,float Dt){
    const float Speed=GetVelocity().Size2D();
    if(Speed<60)return;
    // The left foot is highest at 0 and the right at .5, so contacts fall between them.
    auto Passed=[&](float Mark){return Before<=Gait?(Before<Mark&&Gait>=Mark):(Mark>Before||Mark<=Gait);};
    if(!Passed(.3f)&&!Passed(.8f))return;
    FHitResult Floor;if(!FloorBelow(Floor))return;
    const float Run=CastChecked<UOperatorMovement>(GetCharacterMovement())->LoadoutSpeed();
    ++StepsTaken;
    const bool Quiet=bIsCrouched||Speed<Run*.55f;
    if(HasAuthority()&&!Quiet)AOperatorBot::Noise(this,1900);
    if(GetNetMode()==NM_DedicatedServer)return;
    Audio->Step(OperatorSurfaceOf(Floor),GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
        FMath::Clamp(Speed/Run,0.f,1.f),Quiet,IsLocallyControlled()&&IsPlayerControlled());
}
void AOperatorCharacter::MoveCamera(float Dt){
    const float Half=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Target=(bIsCrouched?CrouchedEye:StandingEye)-Half;
    EyeOffset=FMath::FInterpConstantTo(EyeOffset,Target,Dt,(StandingEye-CrouchedEye)/FMath::Max(.02f,CrouchTime));
    // Stairs lift the capsule in jumps. Spread each one over a few frames, for the camera only.
    const float Feet=GetActorLocation().Z-Half;
    if(bFeetKnown&&GetCharacterMovement()->IsMovingOnGround()){
        const float Rise=Feet-FeetZ;
        if(FMath::Abs(Rise)>4&&FMath::Abs(Rise)<45)StepSmooth=FMath::Clamp(StepSmooth-Rise,-45.f,45.f);
    }
    FeetZ=Feet;bFeetKnown=true;
    StepSmooth*=FMath::Exp(-Dt*17);
    if(IsAlive())Camera->SetRelativeLocation(FVector(0,0,EyeOffset+StepSmooth));
    else Camera->SetRelativeLocation(FMath::VInterpTo(Camera->GetRelativeLocation(),FVector(0,0,-Half+26),Dt,5));
}
void AOperatorCharacter::CalcCamera(float Dt,FMinimalViewInfo& Out){
    Super::CalcCamera(Dt,Out);
    if(!IsAlive()&&bFell){
        const FVector From=GetMesh()->GetBoneLocation(TEXT("spine_03"))+FVector(0,0,25),Back=FRotator(-22,bKillerKnown?KillerYaw+GetControlRotation().Yaw-AimYawAtDeath:(IsLocallyControlled()?GetControlRotation():GetActorRotation()).Yaw,0).Vector();   // Towards whoever fired, and the mouse still turns it.
        FHitResult Hit;FCollisionQueryParams Q(TEXT("Down"),false,this);const FVector To=From-Back*230;
        const bool Wall=GetWorld()->SweepSingleByObjectType(Hit,From,To,FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(14),Q);
        const float Ease=FMath::InterpEaseInOut(0.f,1.f,FMath::Clamp(float(GetWorld()->GetTimeSeconds()-FellAt)/.7f,0.f,1.f),2.f);
        Out.Location=FMath::Lerp(Out.Location,Wall?Hit.Location:To,Ease);Out.Rotation=FQuat::Slerp(Out.Rotation.Quaternion(),Back.Rotation().Quaternion(),Ease).Rotator();
    }
    Out.PerspectiveNearClipPlane=3.f;   // The default 10 cm cuts into the stock and forearm.
}
void AOperatorCharacter::Pose(float Dt){
    if(bTransferred)return;
    const auto* W=Gun->Weapon();if(!W)return;const bool Nade=NadeAim>=0;if(Nade)if(const auto* Hold=OperatorArmory::Gun(OperatorArmory::Glock))W=Hold;   // Held like a pistol, in one hand.
    // Passing this on to what is attached rebuilds every part in the scene, also when nothing changes. Only when it does, then.
    const bool NoArms=bUnarmed||ScopeBlend>.6f;
    if(Arms->bHiddenInGame!=NoArms)Arms->SetHiddenInGame(NoArms,true);
    if(BodyGun->bHiddenInGame!=bUnarmed)BodyGun->SetHiddenInGame(bUnarmed,true);
    const FVector Local=GetActorRotation().UnrotateVector(GetVelocity());
    const FVector2D Eased=FMath::Vector2DInterpTo(FVector2D(PoseSpeed),FVector2D(Local.X,Local.Y),Dt,13);
    PoseSpeed=FVector2f(Eased);
    const bool Air=GetCharacterMovement()->IsFalling();
    AirBlend=FMath::FInterpConstantTo(AirBlend,Air?1.f:0.f,Dt,Air?7:9);
    CrouchBlend=FMath::FInterpConstantTo(CrouchBlend,bIsCrouched?1.f:0.f,Dt,1/FMath::Max(.02f,CrouchTime));
    FOperatorPose P;
    P.Weapon=W;P.Velocity=PoseSpeed;P.Gait=Gait;P.Clock=GetWorld()->GetTimeSeconds();
    P.Air=AirBlend;P.Crouch=CrouchBlend;
    P.Pitch=FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
    P.ShotAge=Gun->ShotAge();P.ReloadAge=Gun->ReloadAge();P.EquipAge=Gun->EquipAge();if(Nade){P.ReloadAge=-1;P.ShotAge=100;P.EquipAge=GetWorld()->GetTimeSeconds()-NadeAt;}
    P.Grip=GripRest;P.Flinch=Flinch;P.FlinchAge=GetWorld()->GetTimeSeconds()-HurtAt;P.bEmpty=!Nade&&Gun->IsEmpty();
    if(auto* A=Cast<UOperatorAnim>(GetMesh()->GetAnimInstance()))A->Pose=P;
    const float Now=GetWorld()->GetTimeSeconds();
    if(LeaveAt>=0&&Now>=LeaveAt+LeaveTime){LeaveAt=-10;Dress(0);}
    FOperatorPose F=P;F.RaiseFrom=RaiseFrom;   // First person. A gun on its way down stays as it was, apart from that.
    if(LeaveAt>=0){F=Leaving;F.Clock=P.Clock;F.Velocity=P.Velocity;F.Gait=P.Gait;F.Air=P.Air;F.Crouch=P.Crouch;F.Pitch=P.Pitch;F.ShotAge+=Now-LeaveAt;F.Lower=(Now-LeaveAt)/LeaveTime;}
    for(int32 I=0;I<2&&!Nade;++I){
        const FOperatorPose& Q=I?P:F;const auto* G=Q.Weapon;const float Part=Q.ReloadAge>=0&&Q.ReloadAge<G->ReloadTime?Q.ReloadAge/G->ReloadTime:-1;
        if(G->BoltModel)Bolts[I]->SetRelativeTransform(G->BoltMove(Q.ShotAge,Part,Q.bEmpty,Gun->ShotsFired())*FTransform(G->Seat));
        if(G->MagazineModel){
            bool Shown=G->BoltKind!=EOperatorBolt::Cylinder;const FVector At=G->Seat+(Part>=0?G->MagMove(Part,Shown):FVector::ZeroVector);
            Mags[I]->SetRelativeLocation(At);Mags[I]->SetVisibility(Shown);
        }
    }
    const bool Own=IsLocallyControlled()&&IsPlayerControlled();
    const bool Seen=Own||IsViewed();
    Arms->SetComponentTickEnabled(Seen);
    if(!Seen)return;
    F.bFirstPerson=true;W=F.Weapon;if(LeaveAt<0)Drawn=F;
    if(auto* A=Cast<UOperatorAnim>(Arms->GetAnimInstance()))A->Pose=F;
    if(const auto* PC=Cast<AContractController>(GetWorld()->GetFirstPlayerController())){
        ScopeBlend=FMath::FInterpConstantTo(ScopeBlend,Own&&Gun->IsScoped()?1.f:0.f,Dt,9);
        const float Near=FMath::RadiansToDegrees(2*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(PC->Fov*.5f))/FMath::Max(1.f,W->Zoom)));
        Camera->SetFieldOfView(FMath::Lerp(PC->Fov,Near,ScopeBlend));
    }
    PinPull=FMath::FInterpTo(PinPull,NadePin?1.f:0.f,Dt,14);
    Camera->FirstPersonFieldOfView=GunFov;
    // UOperatorAnim keeps the grip on the component origin with the barrel along +Y.
    const FTransform Motion=View.Update(Own?GetControlRotation():GetBaseAimRotation(),PoseSpeed,W->RunSpeed,Gait,!Air,CrouchBlend,GetWorld()->GetTimeSeconds(),Dt);
    Arms->SetRelativeTransform(FTransform(FRotator(0,-90,0))*FTransform(W->ViewTurn)*Motion*FTransform(W->ViewOffset+FVector(-7,2.5f,3.5f)*PinPull));
}

// --- Presentation ----------------------------------------------------------------------
FVector AOperatorCharacter::MuzzlePoint(bool bOwn) const{
    if(!bOwn&&BodyGun->DoesSocketExist(Barrel))return BodyGun->GetSocketTransform(Barrel).TransformPosition(MuzzleShift[1]);
    // The gun is drawn with its own field of view. Return the world point that appears at its muzzle.
    const FTransform Eye(IsLocallyControlled()?GetControlRotation():GetBaseAimRotation(),Camera->GetComponentLocation());
    FVector Local(70,10,-8);
    if(ArmsGun->DoesSocketExist(Barrel))Local=Eye.InverseTransformPosition(ArmsGun->GetSocketTransform(Barrel).TransformPosition(MuzzleShift[0]));
    const float Widen=FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5f))/FMath::Tan(FMath::DegreesToRadians(GunFov*.5f));
    return Eye.TransformPosition(FVector(Local.X,Local.Y*Widen,Local.Z*Widen));
}
UStaticMesh* AOperatorCharacter::ShownModel() const{return Models[0]->GetStaticMesh();}
void AOperatorCharacter::FlashMuzzle(bool bOwn){
    const float Far=bOwn||Gun->Weapon()->bQuiet||!GetWorld()->GetFirstPlayerController()||!GetWorld()->GetFirstPlayerController()->PlayerCameraManager?1:FMath::Clamp(FVector::Dist(GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation(),GetActorLocation())/450,1.8f,6.f);
    FlashLeft=Far>1?.07f:.032f;   // Somebody else's is first drawn a frame late, and has to be noticed.
    FlashFrame=GFrameCounter;   // Always drawn at least once, even on a slow frame.
    FlashLight->SetWorldLocation(MuzzlePoint(bOwn));FlashLight->SetIntensity(bOwn?1300:2600);   // Close to your own sleeves.
    const float Size=FMath::FRandRange(.13f,.2f)*(Gun->Weapon()->Grip==EOperatorGrip::Rifle?1:.8f)*Far,Roll=FMath::FRandRange(0.f,360.f);
    for(int32 I=0;I<4;++I){
        const bool Mine=I<2;if(Mine!=bOwn)continue;
        auto* C=FlashCards[I].Get();
        // Barrels point along the socket's X axis. One card faces the eye, one lies along the shot.
        const FQuat Q=I%2?FQuat(FVector::XAxisVector,FMath::DegreesToRadians(Roll)):FRotationMatrix::MakeFromZX(FVector::XAxisVector,FVector::YAxisVector.RotateAngleAxis(Roll,FVector::XAxisVector)).ToQuat();
        C->SetRelativeTransform(FTransform(Q,MuzzleShift[I<2?0:1]+FVector(I%2?9:3,0,0),FVector(Size*(I%2?1.7f:1),Size,1)));
        C->SetVisibility(true);
    }
}
void AOperatorCharacter::OnHitConfirmed(bool bHead,bool bKill){
    HitAt=GetWorld()->GetTimeSeconds();bHitHead=bHead;bHitKill=bKill;
    // A follow-up hit on a second target must not cancel the previous finish.
    if(bKill){FinishAt=HitAt;bFinishHead=bHead;}
    Audio->Confirm(bHead,bKill);
}

// --- Health ----------------------------------------------------------------------------
float AOperatorCharacter::ZoneScale(FName Bone,const UOperatorWeaponData& W){
    const FString N=Bone.ToString();
    if(N.StartsWith(TEXT("head"))||N.StartsWith(TEXT("neck")))return W.HeadScale;
    for(const TCHAR* Limb:{TEXT("upperarm"),TEXT("lowerarm"),TEXT("hand"),TEXT("thigh"),TEXT("calf"),TEXT("foot"),TEXT("ball")})if(N.StartsWith(Limb))return W.LimbScale;
    return 1;
}
float AOperatorCharacter::TakeDamage(float Amount,const FDamageEvent& Event,AController* From,AActor* Causer){
    if(!HasAuthority()||!IsAlive()||Amount<=0||!CanBeDamaged())return 0;
    if(auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>()){
        Match->SettleWork();   // What they had finished before this hit counts, and may have ended the round.
        if(Match->Extracting())Match->ResolveSeals();
        if(!Match->CanFight()||!IsAlive())return 0;
    }
    auto* Shooter=Cast<AOperatorCharacter>(Causer);
    if(Shooter&&Shooter!=this&&IsFriend(Shooter))return 0;
    FVector Way=GetActorForwardVector()*-1;FName Bone=TEXT("spine_03");
    if(Event.IsOfType(FPointDamageEvent::ClassID)){const auto& P=static_cast<const FPointDamageEvent&>(Event);Way=P.ShotDirection;Bone=P.HitInfo.BoneName;}
    if(Event.IsOfType(FRadialDamageEvent::ClassID)){
        Way=(GetActorLocation()-static_cast<const FRadialDamageEvent&>(Event).Origin).GetSafeNormal();
        if(Armor>0){Armor=uint8(FMath::Max(0.f,Armor-Amount*.25f));Amount*=.62f;if(!Armor)bHelmet=false;}
    }
#if !UE_BUILD_SHIPPING
    // Only the marked practice dummy can opt into a per-shot override.
    auto* TrialRange=!Controller&&GetNetMode()==NM_Standalone?GetWorld()->GetAuthGameMode<AOperatorRange>():nullptr;
    const bool TrialTarget=TrialRange&&TrialRange->M4Trial.Active()&&TrialRange->Dummy(0)==this;
    const bool TrialM4=TrialTarget&&TrialRange->M4Hit(Shooter,Event,Bone);
#endif
    // Armour covers the body and arms, a helmet the head, nothing the legs. It wears down as it works.
    if(Armor>0&&Shooter&&Event.IsOfType(FPointDamageEvent::ClassID)&&Shooter->Gun->Weapon()){
        const FString N=Bone.ToString();const bool Head=N.StartsWith(TEXT("head"))||N.StartsWith(TEXT("neck"));
        const bool Leg=N.StartsWith(TEXT("thigh"))||N.StartsWith(TEXT("calf"))||N.StartsWith(TEXT("foot"))||N.StartsWith(TEXT("ball"));
        float Pierce=Shooter->Gun->Weapon()->Pierce;
#if !UE_BUILD_SHIPPING
        if(TrialM4&&TrialRange->M4Trial.Changed())Pierce=ContractM4Trial::Candidate;
#endif
        if(Head?bHelmet:!Leg){const float Through=Amount*Pierce;Armor=uint8(FMath::Max(0.f,Armor-(Head?0.f:(Amount-Through)*.6f)));Amount=Through;if(!Armor)bHelmet=false;}
    }
    const float Before=Health;Health=FMath::Max(0.f,Health-Amount);
#if !UE_BUILD_SHIPPING
    if(TrialTarget&&!IsAlive())TrialRange->M4Trial.Down();
#endif
    MulticastHurt(FVector_NetQuantizeNormal(Way),Bone,!IsAlive());
    ForceNetUpdate();
    if(auto* Bot=Cast<AOperatorBot>(Controller))Bot->Hurt(Shooter);
    if(auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>())Match->OnHurt(this,From,Before-Health);
    if(!IsAlive())if(auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>()){
        const FString Where=Bone.ToString();
        Match->OnDown(this,From,Where.StartsWith(TEXT("head"))||Where.StartsWith(TEXT("neck")));
    }
    return Before-Health;
}
void AOperatorCharacter::MulticastHurt_Implementation(FVector_NetQuantizeNormal Way,FName Bone,bool bKilled){
    HurtAt=GetWorld()->GetTimeSeconds();
    if(auto* Old=Hurts.FindByPredicate([&](const FHurt& H){return FVector::DotProduct(H.Way.GetSafeNormal2D(),FVector(Way).GetSafeNormal2D())>.94f;}))*Old={FVector(Way),HurtAt};
    else{if(Hurts.Num()>3)Hurts.RemoveAt(0);Hurts.Add({FVector(Way),HurtAt});}
    if(bKilled&&IsLocallyControlled()&&IsPlayerControlled()){KillerYaw=(-FVector(Way)).Rotation().Yaw;AimYawAtDeath=GetControlRotation().Yaw;bKillerKnown=true;}
    const bool Behind=FVector::DotProduct(FVector(Way),GetActorForwardVector())>0;
    Flinch=Flinches.IsValidIndex(3)?Flinches[Behind?3:FMath::RandRange(0,2)].Get():nullptr;
    if(IsLocallyControlled()&&IsPlayerControlled())Audio->Hurt();
    if(bKilled){Fall(FVector(Way));if(GetMesh()->IsSimulatingPhysics())GetMesh()->AddImpulse(FVector(Way)*5200,Bone);}
}
void AOperatorCharacter::OnRep_Transferred(){
    GetMesh()->SetHiddenInGame(bTransferred,true);
    Arms->SetHiddenInGame(bTransferred,true);
    if(bTransferred){
        Gun->Halt();GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }else if(!HasAuthority()&&Health>0)Revive(GetActorTransform());
}
void AOperatorCharacter::OnRep_Health(float Before){
    if(bTransferred)return;
    // Covers a missed hurt message and a late join.
    if(!IsAlive())Fall(GetActorForwardVector()*-1);
    else if(Before<=0)Revive(GetActorTransform());
}
void AOperatorCharacter::Fall(const FVector& Push){
    if(bFell)return;bFell=true;FellAt=GetWorld()->GetTimeSeconds();
    Gun->Halt();
    GetCharacterMovement()->StopMovementImmediately();GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Arms->SetVisibility(false,true);
    auto* Body=GetMesh();if(FallShape)Body->SetPhysicsAsset(FallShape,true);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Body->SetSimulatePhysics(true);
}
void AOperatorCharacter::Revive(const FTransform& At){
    auto* Body=GetMesh();
    Body->SetSimulatePhysics(false);if(HitShape)Body->SetPhysicsAsset(HitShape,true);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Body->AttachToComponent(GetCapsuleComponent(),FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    Body->SetRelativeTransform(MeshRest);
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    UnCrouch();
    if(HasAuthority()){SetActorTransform(At,false,nullptr,ETeleportType::ResetPhysics);Health=100;bHauling=bUnarmed=bLight=bQuick=false;Gun->Refill();ForceNetUpdate();}
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Arms->SetVisibility(true,true);OnWeaponChanged();for(auto& C:FlashCards)C->SetVisibility(false);
    StopJumping();JumpInput={};
    bFell=bFeetKnown=false;FallSpeed=LandPenalty=StepSmooth=0;HitAt=FinishAt=HurtAt=-10;Hurts.Reset();bKillerKnown=false;DazzlePower=0;NadeAim=-1;NadePin=0;bNadeGo=bThrowQueued=false;Past.Reset();Shake=ShakeByMoves=0;Marks.Reset();
}
