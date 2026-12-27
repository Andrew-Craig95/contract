#include "ContractCharacter.h"
#include "ContractHandling.h"
#include "ContractClips.h"
#include "CollisionShape.h"
#include "ContractMovement.h"
#include "ContractMoveMath.h"
#include "ContractGame.h"
#include "ContractGrenade.h"
#include "ContractCombatRules.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "TimerManager.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/DamageType.h"
#include "ContractTarget.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace {
    const TCHAR* Names[]={TEXT("Pistol"),TEXT("SMG"),TEXT("Rifle"),TEXT("HeavyRifle"),TEXT("Marksman"),TEXT("Knife")};
    ContractWeapon::Spec Spec(uint8 Id) {return ContractWeapon::Get(static_cast<ContractWeapon::Type>(FMath::Min<uint8>(Id,ContractMatch::Knife)));}
    template<typename T> T* Art(const FString& Path){return LoadObject<T>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);}
}

AContractCharacter::AContractCharacter(const FObjectInitializer& O)
    :Super(O.SetDefaultSubobjectClass<UContractMovement>(ACharacter::CharacterMovementComponentName)) {
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=true;
    SetReplicatingMovement(true);
    SetNetUpdateFrequency(64.f);
    SetMinNetUpdateFrequency(30.f);
    GetCapsuleComponent()->InitCapsuleSize(34.f,88.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BaseEyeHeight=64.f;
    CrouchedEyeHeight=31.f;
    bUseControllerRotationYaw=true;
    bUseControllerRotationPitch=false;
    JumpMaxCount=1;
    JumpMaxHoldTime=0.f;
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    View->SetupAttachment(GetCapsuleComponent());
    View->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    View->bUsePawnControlRotation=true;
    View->FieldOfView=103.f;
    ViewWeapon=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViewWeapon"));
    ViewWeapon->SetupAttachment(View);
    ViewWeapon->SetRelativeLocation(ViewRest);
    ViewWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ViewWeapon->SetOnlyOwnerSee(true);
    ViewWeapon->SetCastShadow(false);
    WorldWeapon=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WorldWeapon"));
    WorldWeapon->SetupAttachment(GetCapsuleComponent());
    WorldWeapon->SetRelativeLocation(FVector(25,17,28));
    WorldWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WorldWeapon->SetOwnerNoSee(true);
    auto Attachment=[this](const TCHAR* Name,UStaticMeshComponent* Parent,bool First){
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(FName(Name));
        C->SetupAttachment(Parent);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetOnlyOwnerSee(First);C->SetOwnerNoSee(!First);C->SetCastShadow(!First);
        C->SetVisibility(false);return C;
    };
    ViewAction=Attachment(TEXT("ViewAction"),ViewWeapon,true);
    WorldAction=Attachment(TEXT("WorldAction"),WorldWeapon,false);
    ViewSight=Attachment(TEXT("ViewSight"),ViewWeapon,true);
    WorldSight=Attachment(TEXT("WorldSight"),WorldWeapon,false);
    ViewMag=Attachment(TEXT("ViewMagazine"),ViewWeapon,true);
    ViewArmR=Attachment(TEXT("ViewRightHand"),ViewWeapon,true);
    ViewArmL=Attachment(TEXT("ViewLeftHand"),ViewWeapon,true);
    WorldMag=Attachment(TEXT("WorldMagazine"),WorldWeapon,false);
    Muzzle=Attachment(TEXT("FlashGeometry"),ViewWeapon,true);
    ViewThrow=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViewGrenade"));ViewThrow->SetupAttachment(View);ViewThrow->SetOnlyOwnerSee(true);ViewThrow->SetCastShadow(false);ViewThrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);ViewThrow->SetVisibility(false);
    ImpactMarks=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ImpactMarks"));
    ImpactMarks->SetupAttachment(GetCapsuleComponent());
    ImpactMarks->SetAbsolute(true,true,true);
    ImpactMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ImpactMarks->SetGenerateOverlapEvents(false);
    ImpactMarks->SetCanEverAffectNavigation(false);
    ImpactMarks->SetCastShadow(false);
    Flash=CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
    Flash->SetupAttachment(ViewWeapon);
    Flash->SetRelativeLocation(FVector(45,0,0));
    Flash->SetIntensity(0.f);
    Flash->SetAttenuationRadius(140.f);
    Flash->SetCastShadows(false);
    Flash->SetLightColor(FLinearColor(1.f,.62f,.24f));
    Part(TEXT("Torso"),FVector(0,0,13),FVector(31,44,59));
    Part(TEXT("Head"),FVector(0,0,61),FVector(29,29,29),true);
    Part(TEXT("LeftArm"),FVector(3,-29,12),FVector(17,16,52));
    Part(TEXT("RightArm"),FVector(3,29,12),FVector(17,16,52));
    Part(TEXT("LeftLeg"),FVector(0,-12,-51),FVector(19,19,65));
    Part(TEXT("RightLeg"),FVector(0,12,-51),FVector(19,19,65));
    Part(TEXT("Pelvis"),FVector::ZeroVector,FVector(1));
    Part(TEXT("LeftForearm"),FVector::ZeroVector,FVector(1));
    Part(TEXT("RightForearm"),FVector::ZeroVector,FVector(1));
    Part(TEXT("LeftShin"),FVector::ZeroVector,FVector(1));
    Part(TEXT("RightShin"),FVector::ZeroVector,FVector(1));
}
UStaticMeshComponent* AContractCharacter::Part(const FName Name,const FVector& Loc,const FVector& Dim,bool bHead) {
    UStaticMeshComponent* PartMesh=CreateDefaultSubobject<UStaticMeshComponent>(Name);
    PartMesh->SetupAttachment(GetCapsuleComponent());
    PartMesh->SetRelativeLocation(Loc);
    PartMesh->SetRelativeScale3D(Dim/100.f);
    PartMesh->SetOwnerNoSee(true);
    PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PartMesh->SetCollisionObjectType(ECC_Pawn);
    PartMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    PartMesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    PartMesh->SetGenerateOverlapEvents(false);
    if(bHead) PartMesh->ComponentTags.Add(TEXT("Head"));
    BodyParts.Add(PartMesh);
    BodyLocations.Add(Loc);BodyScales.Add(Dim/100.f);
    return PartMesh;
}
void AContractCharacter::BeginPlay() {
    Super::BeginPlay();
    bTrialMap=GetNetMode()==NM_Standalone&&GetWorld()->GetMapName().Contains(TEXT("MovementLab"));

    UStaticMesh* Cube=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Sphere=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    // Runtime-only marker so the drill also works on previously generated practice levels.
    if(bTrialMap&&Cube){
        auto* Stripe=NewObject<UStaticMeshComponent>(this);
        Stripe->SetMobility(EComponentMobility::Movable);
        Stripe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Stripe->SetGenerateOverlapEvents(false);
        Stripe->SetCanEverAffectNavigation(false);
        Stripe->SetCastShadow(false);
        Stripe->SetStaticMesh(Cube);
        if(auto* Gold=Art<UMaterialInterface>(TEXT("/Game/ContractArtV2/Materials/M_Accent.M_Accent")))Stripe->SetMaterial(0,Gold);
        Stripe->SetAbsolute(true,true,true);
        Stripe->SetWorldLocation(FVector(ContractTrial::Range::LineX,1240,1));
        Stripe->SetWorldScale3D(FVector(.07,15.1,.02));
        Stripe->RegisterComponent();
    }
    const TCHAR* Segments[]={TEXT("Torso"),TEXT("Head"),TEXT("UpperArm"),TEXT("UpperArm"),TEXT("Thigh"),TEXT("Thigh"),TEXT("Pelvis"),TEXT("ForeArm"),TEXT("ForeArm"),TEXT("Shin"),TEXT("Shin")};
    TArray<UStaticMesh*> Detailed;
    bDetailedOperator=true;
    for(const TCHAR* Segment:Segments){
        auto* M=Art<UStaticMesh>(FString::Printf(TEXT("/Game/ContractArtV2/Operators/SM_OperatorField%s.SM_OperatorField%s"),Segment,Segment));
        Detailed.Add(M);bDetailedOperator&=M!=nullptr;
    }
    for(int I=0;I<BodyParts.Num();++I){
        auto* P=BodyParts[I].Get();
        if(bDetailedOperator){P->SetStaticMesh(Detailed[I]);P->SetRelativeScale3D(FVector(1));}
        else if(I<6)P->SetStaticMesh(I==1&&Sphere?Sphere:Cube);
        else{P->SetCollisionEnabled(ECollisionEnabled::NoCollision);P->SetVisibility(false);}
    }
    if(bDetailedOperator)PoseOperator(0.f);
    if(GetNetMode()!=NM_DedicatedServer){
        ImpactMarks->SetStaticMesh(Sphere);
        if(auto* Mat=Art<UMaterialInterface>(TEXT("/Game/ContractArtV2/Materials/M_Dark.M_Dark")))ImpactMarks->SetMaterial(0,Mat);
    }
    Muzzle->SetStaticMesh(Sphere);Muzzle->SetRelativeScale3D(FVector(.12f,.045f,.045f));
    if(auto* M=Art<UMaterialInterface>(TEXT("/Game/ContractArtV2/Materials/M_Muzzle.M_Muzzle")))Muzzle->SetMaterial(0,M);
    SpatialAudio=NewObject<USoundAttenuation>(this);
    SpatialAudio->Attenuation.bAttenuate=true;
    SpatialAudio->Attenuation.bSpatialize=true;
    SpatialAudio->Attenuation.AttenuationShapeExtents=FVector(300,0,0);
    SpatialAudio->Attenuation.FalloffDistance=5500.f;
    SpatialAudio->Attenuation.bEnableOcclusion=true;
    SpatialAudio->Attenuation.OcclusionTraceChannel=ECC_Visibility;
    SpatialAudio->Attenuation.OcclusionLowPassFilterFrequency=2300.f;
    SpatialAudio->Attenuation.OcclusionVolumeAttenuation=.52f;
    SpatialAudio->Attenuation.OcclusionInterpolationTime=.15f;
    auto Cue=[](const FString& N){
        auto* S=Art<USoundBase>(TEXT("/Game/ContractArtV2/Audio/")+N+TEXT(".")+N);
        return S?S:Art<USoundBase>(TEXT("/Game/ContractArt/Audio/")+N+TEXT(".")+N);
    };
    for(int I=0;I<ContractMatch::WeaponCount;++I)ShotSounds.Add(Cue(FString::Printf(TEXT("S_%s"),Names[I])));
    for(int Surface=0;Surface<4;++Surface)for(int I=0;I<4;++I)
        StepSounds.Add(Cue(FString::Printf(TEXT("S_Foot%d_%d"),Surface,I)));
    HeadSound=Cue(TEXT("S_HeadConfirm"));KillSound=Cue(TEXT("S_KillConfirm"));
    ReloadSound=Cue(TEXT("S_Reload"));HitSound=Cue(TEXT("S_Hit"));
    MagOutSound=Cue(TEXT("S_MagOut"));BoltSound=Cue(TEXT("S_Bolt"));PinSound=Cue(TEXT("S_Pin"));
    ViewThrow->SetStaticMesh(Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_GrenadeBody.SM_GrenadeBody")));
    RefreshModels();
    OnRep_Team();OnRep_Helmet();

}
void AContractCharacter::RefreshModels() {
    const int I=FMath::Clamp<int32>(WeaponIndex,0,ContractMatch::Knife);
    auto LoadPart=[I](const TCHAR* Suffix){
        const FString N=FString::Printf(TEXT("SM_%s%s"),Names[I],Suffix);
        return Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/")+N+TEXT(".")+N);
    };
    auto* Body=LoadPart(TEXT("Body"));auto* Mag=LoadPart(TEXT("Mag"));
    auto* R=LoadPart(TEXT("ArmR"));auto* L=LoadPart(TEXT("ArmL"));
    if(I==2){
        if(auto* Hand=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldSupport.SM_FieldSupport")))L=Hand;
    }
    UStaticMesh* Optic=I==2?Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldSight.SM_FieldSight")):nullptr;
    ViewSight->SetStaticMesh(Optic);WorldSight->SetStaticMesh(Optic);
    ViewSight->SetVisibility(Optic&&IsAlive());WorldSight->SetVisibility(Optic&&IsAlive());
    if(I>=3){
        R=Art<UStaticMesh>(I==ContractMatch::Knife?TEXT("/Game/ContractArtV2/Weapons/SM_PistolArmR.SM_PistolArmR"):TEXT("/Game/ContractArtV2/Weapons/SM_RifleArmR.SM_RifleArmR"));
        if(I!=ContractMatch::Knife)L=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_RifleArmL.SM_RifleArmL"));
    }
    if(I==ContractMatch::Knife){
        Body=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldBlade.SM_FieldBlade"));
        R=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldBladeHand.SM_FieldBladeHand"));
    }
    if(I!=ContractMatch::Knife)R=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldGlove.SM_FieldGlove"));
    UStaticMesh* ActionMesh=nullptr;
    if(I==0)ActionMesh=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldSlide.SM_FieldSlide"));
    else if(I==1)ActionMesh=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldCompact.SM_FieldCompact"));
    else if(I==2||I==3)ActionMesh=Art<UStaticMesh>(TEXT("/Game/ContractArtV2/Weapons/SM_FieldLatch.SM_FieldLatch"));
    for(auto* Action:{ViewAction.Get(),WorldAction.Get()}){
        Action->SetStaticMesh(ActionMesh);
        Action->SetRelativeLocation(FVector::ZeroVector);
        Action->SetVisibility(IsAlive()&&ActionMesh);
    }
    bArtV2=Body&&R&&(I==ContractMatch::Knife||L)&&(I>=4||Mag);
    UStaticMesh* GunMesh=bArtV2?Body:Art<UStaticMesh>(FString::Printf(TEXT("/Game/ContractArt/Weapons/SM_%s.SM_%s"),Names[I],Names[I]));
    const bool bMesh=GunMesh!=nullptr;
    if(!GunMesh)GunMesh=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* FP=bArtV2?Body:Art<UStaticMesh>(FString::Printf(TEXT("/Game/ContractArt/Weapons/SM_%sFP.SM_%sFP"),Names[I],Names[I]));
    ViewWeapon->SetStaticMesh(FP?FP:GunMesh);WorldWeapon->SetStaticMesh(GunMesh);ViewWeapon->SetVisibility(IsAlive());
    ViewWeapon->SetRelativeScale3D(bMesh?FVector(1):FVector(I==0?.26f:I==1?.46f:.68f,.055f,.082f));
    WorldWeapon->SetRelativeScale3D(ViewWeapon->GetRelativeScale3D());
    ViewMag->SetStaticMesh(Mag);WorldMag->SetStaticMesh(Mag);ViewArmR->SetStaticMesh(R);ViewArmL->SetStaticMesh(L);
    for(auto* C:{ViewMag.Get(),WorldMag.Get(),ViewArmR.Get(),ViewArmL.Get()}){
        C->SetRelativeLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);C->SetVisibility(bArtV2&&IsAlive()&&C->GetStaticMesh()!=nullptr);
    }
    if(I==0){
        ViewArmR->SetRelativeLocation(FVector(1.45,0,3.2));
        ViewArmL->SetRelativeLocation(FVector(-2.0,2.25,-1.4));
    }
    const FVector Rests[]={FVector(27,11,-14),FVector(27,14,-19),FVector(26,14,-19),
        FVector(26,15,-18),FVector(27,15,-21),FVector(24,17,-17)};
    ViewRest=Rests[I];
    ViewWeapon->SetRelativeLocation(ViewRest);
    Flash->SetRelativeLocation(FVector(I==0?20.2f:I==1?41.f:I==3?60.5f:I==4?87.f:61.6f,0,5));
    Muzzle->SetRelativeLocation(Flash->GetRelativeLocation()+FVector(4,0,0));
    OnRep_Team();
}
void AContractCharacter::OnRep_Helmet(){
    if(!bDetailedOperator||BodyParts.Num()<2)return;
    auto* Helmet=BodyParts[1].Get();
    const FString N=bHelmet?TEXT("M_ShellBandActive"):TEXT("M_ShellBand");
    auto* Band=Art<UMaterialInterface>(TEXT("/Game/ContractArtV2/Materials/")+N+TEXT(".")+N);
    if(!Band)return;
    for(int I=0;I<Helmet->GetNumMaterials();++I){
        auto* Previous=Helmet->GetMaterial(I);
        if(Previous&&Previous->GetName().Contains(TEXT("ShellBand")))Helmet->SetMaterial(I,Band);
    }
}
void AContractCharacter::OnRep_Team(){
    const FString N=Team==0?TEXT("M_TeamBlue"):TEXT("M_TeamOrange");
    auto* M=Art<UMaterialInterface>(TEXT("/Game/ContractArtV2/Materials/")+N+TEXT(".")+N);
    if(!M)M=Art<UMaterialInterface>(TEXT("/Game/ContractArt/Materials/")+N+TEXT(".")+N);
    if(!M)return;
    const FString ClothName=Team==0?TEXT("M_CalaFabricBlue"):TEXT("M_CalaFabricOrange");
    auto* Cloth=Art<UMaterialInterface>(TEXT("/Game/ContractKit/Equipment/")+ClothName+TEXT(".")+ClothName);
    auto Tint=[M,Cloth](UStaticMeshComponent* P,bool All){
        if(!P)return;
        for(int I=0;I<P->GetNumMaterials();++I){
            auto* Old=P->GetMaterial(I);
            if(Cloth&&!All&&Old&&(Old->GetName().Contains(TEXT("OperatorFabric"))||Old->GetName().Contains(TEXT("CalaFabric")))){
                P->SetMaterial(I,Cloth);
                continue;
            }
            if(All||(Old&&(Old->GetName().Contains(TEXT("OperatorTeam"))||Old->GetName().Contains(TEXT("TeamBlue"))||Old->GetName().Contains(TEXT("TeamOrange")))))P->SetMaterial(I,M);
        }
    };
    for(int I=0;I<BodyParts.Num();++I)if(bDetailedOperator||I<6)Tint(BodyParts[I],!bDetailedOperator);
    if(bArtV2){Tint(ViewArmR,false);Tint(ViewArmL,false);}
}
namespace {
template<int Frames,int Width>
FVector SampleJoint(const short (&Clip)[Frames][Width],float Phase,int Joint){
    const float At=FMath::Clamp(Phase,0.f,1.f)*(Frames-1);
    const int A=FMath::FloorToInt(At),B=FMath::Min(A+1,Frames-1);
    auto Read=[&](int I){
        const auto* Row=Clip[I]+3*Joint;
        return FVector(Row[0],Row[1],Row[2])*.1;
    };
    return FMath::Lerp(Read(A),Read(B),At-A);
}
FRotator SegmentRotation(const FVector& Down){
    const FVector Up=-Down.GetSafeNormal();
    return FMath::Abs(Up.Y)>.98?FRotationMatrix::MakeFromZ(Up).Rotator():
        FRotationMatrix::MakeFromZY(Up,FVector::RightVector).Rotator();
}
}
bool AContractCharacter::HasSettledBody() const{
    if(IsAlive()||!bDetailedOperator||FallTime<1.f||GetCapsuleComponent()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)return false;
    for(const auto& Segment:BodyParts)
        if(!Segment->IsVisible()||Segment->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)return false;
    return BodyParts[1]->GetRelativeLocation().Z<-FloorDepth+36;
}
void AContractCharacter::PoseFall(float Dt){
    if(FallStart.Num()!=12||FallTime>=1.f)return;
    FallTime=FMath::Min(1.f,FallTime+Dt*1.15f);
    const float Weight=ContractHandling::Ease(FallTime,0,.32f);
    const FRotator Turn(0,CollapseYaw,0);
    auto J=[&](int I){return Turn.RotateVector(SampleJoint(ContractClips::Fall,FallTime,I));};
    auto Place=[&](int I,FVector L,FRotator R){
        auto* PartMesh=I==11?WorldWeapon.Get():BodyParts[I].Get();
        const FTransform& From=FallStart[I];
        PartMesh->SetRelativeLocationAndRotation(FMath::Lerp(From.GetLocation(),L,Weight),
            FQuat::Slerp(From.GetRotation(),R.Quaternion(),Weight));
    };
    const FVector Base=J(0);
    const FVector Hip(Base.X*.85,Base.Y,Base.Z*.8+5-FloorDepth);
    const FVector Up=(J(1)-Base).GetSafeNormal();
    const auto TorsoRot=FRotationMatrix::MakeFromZY(Up,Turn.RotateVector(FVector::RightVector)).Rotator();
    Place(6,Hip,TorsoRot);
    Place(0,Hip+Up*26,TorsoRot);
    Place(1,Hip+Up*80,TorsoRot);
    for(int Side=0;Side<2;++Side){
        const int Leg=2+3*Side,Arm=8+3*Side;
        const FVector LegRoot=Hip+TorsoRot.RotateVector(FVector(0,Side?10:-10,-5));
        const FVector Thigh=(J(Leg+1)-J(Leg)).GetSafeNormal();
        const FVector Calf=(J(Leg+2)-J(Leg+1)).GetSafeNormal();
        Place(4+Side,LegRoot,SegmentRotation(Thigh));
        Place(9+Side,LegRoot+Thigh*28,SegmentRotation(Calf));
        const FVector Shoulder=Hip+TorsoRot.RotateVector(FVector(0,Side?24:-24,51));
        const FVector Upper=(J(Arm+1)-J(Arm)).GetSafeNormal();
        const FVector Lower=(J(Arm+2)-J(Arm+1)).GetSafeNormal();
        Place(2+Side,Shoulder,SegmentRotation(Upper));
        Place(7+Side,Shoulder+Upper*29,SegmentRotation(Lower));
    }
    const float Slip=ContractHandling::Ease(FallTime,.12f,.6f);
    const FVector Drop=Turn.RotateVector(FVector(-41,42,5))-FVector(0,0,FloorDepth);
    Place(11,FMath::Lerp(FallStart[11].GetLocation(),Drop,Slip),FRotator(0,CollapseYaw+17,90));
}
void AContractCharacter::PoseOperator(float Dt){
    if(!bDetailedOperator||!IsAlive())return;
    const FVector Local=GetActorRotation().UnrotateVector(GetVelocity());
    const float Speed=Local.Size2D();
    const bool Air=GetCharacterMovement()->IsFalling();
    const float Move=FMath::Clamp(Speed/205.f,0.f,1.f);
    TravelWeight=ContractHandling::Follow(TravelWeight,Air?0.f:Move,Dt,18.f);
    const float Run=ContractHandling::Ease(Speed,210,420);
    StridePhase=FMath::Fmod(StridePhase+Dt*Speed/FMath::Lerp(161.f,258.f,Run),1.f);
    const float C=bIsCrouched?1.f:0.f;
    const float Lateral=FMath::Abs(Local.Y)/FMath::Max(1.f,float(FMath::Abs(Local.X)+FMath::Abs(Local.Y)));
    auto J=[&](int I){
        const auto FB=Local.X>=0?SampleJoint(ContractClips::Forward,StridePhase,I):SampleJoint(ContractClips::Backward,StridePhase,I);
        const auto LR=Local.Y>=0?SampleJoint(ContractClips::Right,StridePhase,I):SampleJoint(ContractClips::Left,StridePhase,I);
        const auto Walk=SampleJoint(ContractClips::Walk,StridePhase,I);
        const FVector Along=Local.X>=0?FMath::Lerp(Walk,FB,Run):FB;
        return FMath::Lerp(Along,LR,Lateral);
    };
    auto Set=[this](int I,FVector L,FRotator R){BodyParts[I]->SetRelativeLocationAndRotation(L,R);};
    const float Aim=FMath::Clamp(FRotator::NormalizeAxis(GetBaseAimRotation().Pitch),-45.f,45.f);
    const float Bounce=FMath::Clamp(float(J(0).Z-84),-4.f,4.f)*TravelWeight*.56f;
    const float Sway=FMath::Sin(StridePhase*2*PI)*TravelWeight;
    const float Tilt=FMath::Clamp(float(Local.Y)*.009f,-6.f,6.f);
    const float Kick=1.f-ContractHandling::Ease(ShotAge,0,.14f);
    const auto Reload=ContractHandling::Rifle(bReloading?ReloadElapsed/Spec(WeaponIndex).reload:0.f);
    const bool Blade=WeaponIndex==ContractMatch::Knife;
    const auto Cut=ContractHandling::Slash(ShotAge);
    const FVector Grip(19-3*Kick-3*Reload.turn,6+Sway,24-C*12+Bounce-6*Reload.turn-12*ToolBlend);
    const FRotator GunRot(Aim-43*ToolBlend+4*Kick-12*Reload.turn+(Blade?22-36*Cut.sweep:0),Blade?-62*Cut.sweep:0,17*Reload.turn);
    Set(0,FVector(0,0,8-C*12+Bounce),FRotator(-C*10-Run*5,0,Tilt*.6f));
    Set(1,FVector(Run*3,Tilt*.5,62-C*23+Bounce),FRotator(Aim*.45f,0,Tilt*.6f));
    Set(6,FVector(0,0,-18+C*3+Bounce),FRotator(0,4*Sway,0));
    for(int Side=0;Side<2;++Side){
        const float Y=Side?1.f:-1.f;
        const FVector Shoulder(0,Y*24,33-C*13+Bounce);
        const float Hold=WeaponIndex==0?3.5f:WeaponIndex==1?24.f:32.f;
        const FVector Front=Blade?FVector(-6,-21,-8):FVector(Hold*(1-.7*Reload.reach),-4,-16*Reload.magazine);
        const FVector Desired=Grip+GunRot.RotateVector(Side?FVector(-2,3,Blade?0:-4):Front);
        const FVector Dir=(Desired-Shoulder).GetSafeNormal();
        const float Distance=FMath::Clamp(FVector::Distance(Desired,Shoulder),2.f,57.5f);
        const FVector Pole(0,Y*.45f,-1);
        const FVector Bend=(Pole-Dir*FVector::DotProduct(Pole,Dir)).GetSafeNormal();
        const FVector Elbow=Shoulder+Dir*(Distance*.5f)+Bend*FMath::Sqrt(FMath::Max(0.f,29.f*29.f-Distance*Distance*.25f));
        Set(2+Side,Shoulder,SegmentRotation(Elbow-Shoulder));
        Set(7+Side,Elbow,SegmentRotation(Shoulder+Dir*Distance-Elbow));
        const FVector Hip(0,Y*10,-23+C*9+Bounce);
        const int Leg=2+Side*3;
        FVector Thigh=FMath::Lerp(FVector(.09,Y*.07,-1), (J(Leg+1)-J(Leg)).GetSafeNormal(),TravelWeight);
        FVector Shin=FMath::Lerp(FVector(-.09,Y*.07,-1), (J(Leg+2)-J(Leg+1)).GetSafeNormal(),TravelWeight);
        if(Air){Thigh=FVector(Side?.9:.22,Y*.12,-1);Shin=FVector(-.85,Y*.1,-1);}
        if(C>0){Thigh.X+=1.1;Shin.X-=1.15;}
        Thigh.Normalize();Shin.Normalize();
        Set(4+Side,Hip,SegmentRotation(Thigh));
        Set(9+Side,Hip+Thigh*28,SegmentRotation(Shin));
    }
    WorldWeapon->SetRelativeLocationAndRotation(Grip,GunRot);
}
void AContractCharacter::SetTeam(int32 NewTeam){Team=FMath::Clamp(NewTeam,0,1);OnRep_Team();ForceNetUpdate();}
void AContractCharacter::RefreshBody(bool bCrouched){
    // Same visible components provide their query collision. Crouch compresses
    // the limb volumes at the same time as the rendered limbs.
    if(bDetailedOperator){PoseOperator(0);return;}
    for(int32 I=0;I<6;++I){
        FVector L=BodyLocations[I],S=BodyScales[I];
        if(bCrouched){L.Z*=.59f; S.Z*=I==1?1.f:.58f;}
        BodyParts[I]->SetRelativeLocation(L);
        BodyParts[I]->SetRelativeScale3D(S);
    }
}
void AContractCharacter::OnStartCrouch(float A,float B){Super::OnStartCrouch(A,B);RefreshBody(true);}
void AContractCharacter::OnEndCrouch(float A,float B){Super::OnEndCrouch(A,B);RefreshBody(false);}
void AContractCharacter::OnRep_Weapon(){AimRecovery={};DrawAge=0;LocalKick=0;ShotAge=1;bLocalScope=false;RefreshModels();LocalMagazine.Equip();LocalBurst=0;NextLocalShot=GetWorld()->GetTimeSeconds()+.28f;}
void AContractCharacter::SetSpectatorView(bool Hide){
    // Local rendering only. Never changes the query hitboxes or replicated state.
    const bool Show=!Hide||!IsAlive();
    for(int I=0;I<BodyParts.Num();++I)BodyParts[I]->SetVisibility(Show&&(bDetailedOperator||I<6));
    WorldAction->SetVisibility(Show&&WorldAction->GetStaticMesh());
    WorldWeapon->SetVisibility(Show);WorldSight->SetVisibility(Show&&WorldSight->GetStaticMesh());WorldMag->SetVisibility(Show&&bArtV2&&WorldMag->GetStaticMesh()!=nullptr);
}
void AContractCharacter::OnRep_Health(){
    HurtAt=GetWorld()->GetTimeSeconds();
    if(!IsAlive()){
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        bUseControllerRotationYaw=false;
        for(UStaticMeshComponent* P:BodyParts)P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetSpectatorView(false);
        ViewWeapon->SetVisibility(false,true);
        GetWorldTimerManager().ClearTimer(ReloadTimer);bReloading=false;
        if(FallStart.IsEmpty()){
            for(auto& PartMesh:BodyParts)FallStart.Add(PartMesh->GetRelativeTransform());
            FallStart.Add(WorldWeapon->GetRelativeTransform());
            FHitResult GroundHit;
            const FVector Origin=GetActorLocation();
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(ContractFloor),false,this);
            FloorDepth=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            if(GetWorld()->LineTraceSingleByChannel(GroundHit,Origin,Origin-FVector(0,0,600),ECC_WorldStatic,Query))
                FloorDepth=FMath::Max(12.f,GroundHit.Distance);
            // Prefer falling backwards, then turn toward open floor beside a wall.
            float Best=-1;
            for(float Angle:{0.f,-90.f,90.f,180.f}){
                const FVector Back=FRotator(0,GetActorRotation().Yaw+Angle,0).Vector()*-155;
                FHitResult Wall;
                const FVector Start=Origin-FVector(0,0,FloorDepth-30);
                const bool Blocked=GetWorld()->SweepSingleByChannel(Wall,Start,Start+Back,FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeSphere(18),Query);
                const float Room=Blocked?Wall.Distance:155.f;
                if(Room>Best){Best=Room;CollapseYaw=Angle;}
                if(!Blocked)break;
            }
        }
        GetCharacterMovement()->DisableMovement();
        bTrigger=false;Flash->SetIntensity(0.f);ViewThrow->SetVisibility(false);
    }
}
void AContractCharacter::SetFrozen(bool bNew){
    bFrozen=bNew;if(bNew){bScoped=false;bLocalScope=false;}
    if(bNew){GetCharacterMovement()->StopMovementImmediately();GetCharacterMovement()->DisableMovement();bTrigger=false;}
    else if(IsAlive()){GetCharacterMovement()->SetMovementMode(MOVE_Walking);}
    ForceNetUpdate();
}
void AContractCharacter::ServerDevice_Implementation(bool Held){
    if(!Held){
        bWantsDevice=false;
        if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->ReleaseDevice(this);
        return;
    }
    auto* State=GetWorld()->GetGameState<AContractState>();
    if(State&&State->bBreach&&State->Phase==EContractPhase::Live&&CanAct()){
        bWantsDevice=true;
    }
}
void AContractCharacter::MulticastTool_Implementation(){
    PlayCue(BoltSound,.85f);
}
bool AContractCharacter::CanUseDevice() const{
    return CanAct()&&!bReloading&&GetCharacterMovement()->IsMovingOnGround()&&
        GetVelocity().SizeSquared2D()<30*30&&GetWorld()->GetTimeSeconds()>=NextServerShot;
}
bool AContractCharacter::CanAct() const {return IsAlive()&&!bFrozen;}
FString AContractCharacter::WeaponLabel() const{return Names[FMath::Min<uint8>(WeaponIndex,ContractMatch::Knife)];}
bool AContractCharacter::SteadyAim() const{
    return !GetCharacterMovement()->IsFalling()&&GetVelocity().Size2D()<=WeaponRunSpeed()*ContractFeedback::SteadyFraction;
}
void AContractCharacter::RecoverPitch(float Now,float Dt){
    if(!Controller||!CanAct()||!LocalInputAllowed()){AimRecovery={};return;}
    if(AimRecovery.remaining<=0.f)return;
    FRotator R=Controller->GetControlRotation();
    const float Before=FRotator::NormalizeAxis(R.Pitch);
    const float After=AimRecovery.Step(Before,Now-LastLocalShot,Dt,Spec(WeaponIndex).recovery);
    if(After!=Before){R.Pitch=After;Controller->SetControlRotation(R);}
}
float AContractCharacter::CurrentSpread() const{
    if(WeaponIndex==ContractMatch::Knife)return 0.f;
    return ContractWeapon::Spread(Spec(WeaponIndex),GetVelocity().Size2D()/WeaponRunSpeed(),GetCharacterMovement()->IsFalling(),LocalBurst)+(WeaponIndex==4&&!IsLocalScoped()?.85f:0.f);
}
void AContractCharacter::SetupPlayerInputComponent(UInputComponent* I){
    Super::SetupPlayerInputComponent(I);
    I->BindAxis(TEXT("MoveForward"),this,&AContractCharacter::MoveForward);
    I->BindAxis(TEXT("MoveRight"),this,&AContractCharacter::MoveRight);
    I->BindAxis(TEXT("Turn"),this,&AContractCharacter::Turn);
    I->BindAxis(TEXT("LookUp"),this,&AContractCharacter::Look);
    I->BindAction(TEXT("Jump"),IE_Pressed,this,&AContractCharacter::JumpPress);
    I->BindAction(TEXT("Jump"),IE_Released,this,&AContractCharacter::JumpRelease);
    I->BindAction(TEXT("PracticeRunway"),IE_Pressed,this,&AContractCharacter::PracticeRunway);
    I->BindAction(TEXT("PracticePlatforms"),IE_Pressed,this,&AContractCharacter::PracticePlatforms);
    I->BindAction(TEXT("PracticeDamage"),IE_Pressed,this,&AContractCharacter::PracticeDamage);
    I->BindAction(TEXT("PracticeRange"),IE_Pressed,this,&AContractCharacter::PracticeRange);
    I->BindAction(TEXT("Walk"),IE_Pressed,this,&AContractCharacter::WalkPress);
    I->BindAction(TEXT("Walk"),IE_Released,this,&AContractCharacter::WalkRelease);
    I->BindAction(TEXT("Crouch"),IE_Pressed,this,&AContractCharacter::CrouchPress);
    I->BindAction(TEXT("Crouch"),IE_Released,this,&AContractCharacter::CrouchRelease);
    I->BindAction(TEXT("Fire"),IE_Pressed,this,&AContractCharacter::FirePress);
    I->BindAction(TEXT("Fire"),IE_Released,this,&AContractCharacter::FireRelease);
    I->BindAction(TEXT("Reload"),IE_Pressed,this,&AContractCharacter::ReloadPress);
    I->BindAction(TEXT("Scope"),IE_Pressed,this,&AContractCharacter::ScopePress);
    I->BindAction(TEXT("PreviousWeapon"),IE_Pressed,this,&AContractCharacter::LastWeapon);
    I->BindAction(TEXT("Pistol"),IE_Pressed,this,&AContractCharacter::SelectPistol);
    I->BindAction(TEXT("SMG"),IE_Pressed,this,&AContractCharacter::SelectSMG);
    I->BindAction(TEXT("Rifle"),IE_Pressed,this,&AContractCharacter::SelectRifle);
    I->BindAction(TEXT("Heavy"),IE_Pressed,this,&AContractCharacter::SelectHeavy);
    I->BindAction(TEXT("Marksman"),IE_Pressed,this,&AContractCharacter::SelectMarksman);
    I->BindAction(TEXT("Knife"),IE_Pressed,this,&AContractCharacter::SelectKnife);
    I->BindAction(TEXT("Armour"),IE_Pressed,this,&AContractCharacter::ArmourPress);
    I->BindAction(TEXT("Flash"),IE_Pressed,this,&AContractCharacter::FlashPress);
    I->BindAction(TEXT("HE"),IE_Pressed,this,&AContractCharacter::HEPress);
    I->BindAction(TEXT("Smoke"),IE_Pressed,this,&AContractCharacter::SmokePress);
    I->BindAction(TEXT("PracticeReset"),IE_Pressed,this,&AContractCharacter::PracticeReset);
}
void AContractCharacter::MoveForward(float V){if(CanAct()&&Controller&&LocalInputAllowed())AddMovementInput(FRotator(0,Controller->GetControlRotation().Yaw,0).Vector(),V);}
void AContractCharacter::MoveRight(float V){if(CanAct()&&Controller&&LocalInputAllowed())AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),V);}
bool AContractCharacter::LocalInputAllowed() const{const auto* PC=Cast<AContractController>(Controller);return !PC||!PC->bSettingsOpen;}
float AContractCharacter::AudioGain() const{const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));return PC?PC->Volume:1.f;}
void AContractCharacter::Turn(float V){if(!LocalInputAllowed())return;const auto* PC=Cast<AContractController>(Controller);if(PC&&PC->IsBuyCursor())return;AddControllerYawInput(V*(PC?PC->Sensitivity:MouseSensitivity)*(IsLocalScoped()?.43f:1.f));}
void AContractCharacter::Look(float V){if(!LocalInputAllowed())return;const auto* PC=Cast<AContractController>(Controller);if(PC&&PC->IsBuyCursor())return;AddControllerPitchInput(V*(PC?PC->Sensitivity:MouseSensitivity)*(PC&&PC->bInvertY?-1.f:1.f)*(IsLocalScoped()?.43f:1.f));}
void AContractCharacter::JumpPress(){
    if(!CanAct()||!LocalInputAllowed())return;
    // One press or scroll detent queues only one jump; held space never auto-hops.
    const float Now=GetWorld()->GetTimeSeconds();
    if(Now<NextJumpPress)return;
    NextJumpPress=Now+ContractMotor::JumpRetry;
    bJumpHeld=true;JumpBufferedUntil=Now+ContractMotor::JumpBuffer;
    if(GetCharacterMovement()->IsMovingOnGround()){Jump();JumpBufferedUntil=-1.f;}
}
void AContractCharacter::JumpRelease(){bJumpHeld=false;/* Consume next physics tick even for a scroll detent. */}
void AContractCharacter::WalkPress(){CastChecked<UContractMovement>(GetCharacterMovement())->bWalkRequested=true;}
void AContractCharacter::WalkRelease(){CastChecked<UContractMovement>(GetCharacterMovement())->bWalkRequested=false;}
void AContractCharacter::CrouchPress(){if(CanAct()&&LocalInputAllowed())Crouch();}
void AContractCharacter::CrouchRelease(){UnCrouch();}
void AContractCharacter::Landed(const FHitResult& Hit){
    Super::Landed(Hit);
    auto* Motor=CastChecked<UContractMovement>(GetCharacterMovement());
    Motor->LandingWindow=ContractMotor::LandingGrace;
    if(IsLocallyControlled()){
        bLastGround=true;
        Hops.Land(GetVelocity().Size2D(),GetWorld()->GetTimeSeconds());
    }
}
void AContractCharacter::FirePress(){if(!CanAct()||!LocalInputAllowed())return;if(auto* PC=Cast<AContractController>(Controller);PC&&PC->IsBuyCursor())return;bTrigger=true;LocalFire();if(!Spec(WeaponIndex).automatic)bTrigger=false;}
void AContractCharacter::FireRelease(){bTrigger=false;}
void AContractCharacter::LastWeapon(){Select(ContractMatch::WeaponCount);}
void AContractCharacter::SelectPistol(){Select(0);}
void AContractCharacter::SelectSMG(){Select(1);}
void AContractCharacter::SelectRifle(){Select(2);}
void AContractCharacter::SelectHeavy(){Select(3);}
void AContractCharacter::SelectMarksman(){Select(4);}
void AContractCharacter::SelectKnife(){Select(5);}
uint8 AContractCharacter::GrenadeCount(uint8 Id) const{return Id==0?FlashCount:Id==1?HECount:Id==2?SmokeCount:0;}
void AContractCharacter::SetGrenadeCount(uint8 Id,uint8 Count){if(!HasAuthority())return;if(Id==0)FlashCount=Count;else if(Id==1)HECount=Count;else if(Id==2)SmokeCount=Count;ForceNetUpdate();}
int32 AContractCharacter::LoadoutCost() const{return ReservationCost(RoundPrimary)+(Armour>0?ContractMatch::ArmourPrice:0)+FlashCount*ContractMatch::GrenadePrice(0)+HECount*ContractMatch::GrenadePrice(1)+SmokeCount*ContractMatch::GrenadePrice(2);}
void AContractCharacter::ArmourPress(){if(LocalInputAllowed())ServerArmour();}
void AContractCharacter::FlashPress(){UtilityPress(0);}
void AContractCharacter::HEPress(){UtilityPress(1);}
void AContractCharacter::SmokePress(){UtilityPress(2);}
void AContractCharacter::UtilityPress(uint8 Id){
    if(UseStart>=0||!LocalInputAllowed()||!IsAlive()||!Controller)return;auto* GS=GetWorld()->GetGameState<AContractState>();
    if(GS&&GS->Phase!=EContractPhase::Prep){
        if(!CanAct()||GetWorld()->GetTimeSeconds()<NextLocalThrow||(GS->Phase!=EContractPhase::Practice&&(GS->Phase!=EContractPhase::Live||GrenadeCount(Id)==0)))return;
        NextLocalThrow=GetWorld()->GetTimeSeconds()+1.f;
    }
    if(GS&&(GS->Phase==EContractPhase::Practice||GS->Phase==EContractPhase::Live)&&CanAct()&&UtilityAnim<=0){
        bTrigger=false;bLocalScope=false;ServerScope(false);UtilityAnim=.48f;NextLocalShot=FMath::Max(NextLocalShot,GetWorld()->GetTimeSeconds()+.48f);PlayCue(PinSound,.55f);
        ViewThrow->SetVisibility(ViewThrow->GetStaticMesh()!=nullptr);
        const TCHAR* Mat=Id==0?TEXT("/Game/ContractArtV2/Materials/M_TeamBlue.M_TeamBlue"):Id==1?TEXT("/Game/ContractArtV2/Materials/M_TeamOrange.M_TeamOrange"):TEXT("/Game/ContractArtV2/Materials/M_GunSteel.M_GunSteel");
        if(auto* M=Art<UMaterialInterface>(Mat))for(int I=0;I<ViewThrow->GetNumMaterials();++I){auto* Old=ViewThrow->GetStaticMesh()?ViewThrow->GetStaticMesh()->GetMaterial(I):nullptr;if(Old&&(Old->GetName().Contains(TEXT("OperatorTeam"))||Old->GetName().Contains(TEXT("TeamBlue"))||Old->GetName().Contains(TEXT("TeamOrange"))))ViewThrow->SetMaterial(I,M);}
    }
    ServerUtility(Id,FVector_NetQuantizeNormal(Controller->GetControlRotation().Vector()));
}
void AContractCharacter::ServerArmour_Implementation(){if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->BuyArmour(this);}
void AContractCharacter::ServerUtility_Implementation(uint8 Id,FVector_NetQuantizeNormal Aim){
    if(Id>2||UseStart>=0||!IsAlive()||!Controller)return;auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();if(!GM)return;
    auto* GS=GetWorld()->GetGameState<AContractState>();if(GS&&GS->Phase==EContractPhase::Prep){GM->BuyGrenade(this,Id);return;}
    if(!CanAct()||(!GM->IsPractice()&&GrenadeCount(Id)==0)||(!GM->IsPractice()&&(!GS||GS->Phase!=EContractPhase::Live)))return;
    const float Now=GetWorld()->GetTimeSeconds();if(Now<NextThrow)return;
    FVector Direction=FVector(Aim).GetSafeNormal();if(Direction.IsNearlyZero()||FVector::DotProduct(Direction,Controller->GetControlRotation().Vector())<.94f)return;
    const FVector Eye=GetPawnViewLocation();FVector Start=Eye+Direction*44.f;
    FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(GrenadeSpawn),true,this);
    if(GetWorld()->LineTraceSingleByObjectType(Hit,Eye,Start,FCollisionObjectQueryParams(ECC_WorldStatic),Params))Start=Hit.ImpactPoint+Hit.ImpactNormal*12.f;
    FActorSpawnParameters Spawn;Spawn.Owner=this;Spawn.Instigator=this;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Grenade=GetWorld()->SpawnActor<AContractGrenade>(AContractGrenade::StaticClass(),Start,Direction.Rotation(),Spawn);
    if(!Grenade)return;GetWorldTimerManager().ClearTimer(ReloadTimer);bReloading=false;bScoped=false;Grenade->Launch(Id,Direction*1100.f+GetVelocity()*.35f+FVector(0,0,160));
    if(!GM->IsPractice())SetGrenadeCount(Id,GrenadeCount(Id)-1);NextThrow=Now+1.f;NextServerShot=FMath::Max(NextServerShot,Now+.38f);
}
void AContractCharacter::Select(uint8 I){if(IsAlive()&&LocalInputAllowed()){bTrigger=false;ServerSelect(I);}}
void AContractCharacter::ScopePress(){if(!CanAct()||UseStart>=0||!LocalInputAllowed()||WeaponIndex!=4||bReloading)return;bLocalScope=!bLocalScope;ServerScope(bLocalScope);}
void AContractCharacter::ServerScope_Implementation(bool Aim){if(CanAct()&&UseStart<0&&WeaponIndex==4&&!bReloading){bScoped=Aim;ForceNetUpdate();}}
void AContractCharacter::ReloadPress(){if(CanAct()&&LocalInputAllowed()){bTrigger=false;bLocalScope=false;ServerScope(false);ServerReload();}}
void AContractCharacter::PracticeRunway(){ChooseLane(0);}
void AContractCharacter::PracticePlatforms(){ChooseLane(1);}
void AContractCharacter::PracticeRange(){ChooseLane(2);}
void AContractCharacter::ChooseLane(int32 Lane){
    if(!bTrialMap||!HasAuthority()||!LocalInputAllowed())return;
    PracticeLane=Lane;
    if(Lane==2&&WeaponIndex==ContractMatch::Knife)ApplyRoundWeapon(2);
    ResetForPractice();
}
void AContractCharacter::PracticeReset(){if(LocalInputAllowed())ServerPracticeReset();}
void AContractCharacter::ServerPracticeReset_Implementation(){
    if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();GM&&GM->IsPractice())ResetForPractice();
}
void AContractCharacter::PracticeDamage(){
    // Real TakeDamage and owner notification path, restricted to the solo range.
    if(!bTrialMap||GetNetMode()!=NM_Standalone||!HasAuthority()||!CanAct()||!LocalInputAllowed())return;
    auto* PC=Cast<AContractController>(Controller);
    if(!PC||GetWorld()->GetTimeSeconds()-HurtAt<.35f)return;
    const int Index=DrillImpact++%4;
    Health=100;HitsTaken=0;bHelmetBroken=false;
    bHelmet=Index==1;Armour=Index==2?ContractCombat::VestCapacity:0;
    OnRep_Helmet();PC->Incoming={};
    FHitResult Contact;
    Contact.Component=BodyParts[Index==1?1:0].Get();
    const FVector Heading=FRotator(0,PC->GetControlRotation().Yaw+Index*90.f,0).Vector();
    const float Amount=Index==1?88.f:38.f;
    FPointDamageEvent Simulated(Amount,Contact,-Heading,UDamageType::StaticClass());
    TakeDamage(Amount,Simulated,PC,this);
}
void AContractCharacter::ResetForPractice(){
    if(bTrialMap){
        DrillImpact=0;HitsTaken=0;LastLoss=0;Armour=0;bHelmetBroken=bHelmet=bLastHead=false;HurtAt=-10.f;
        OnRep_Helmet();if(auto* PC=Cast<AContractController>(Controller))PC->Incoming={};
    }
    GetCharacterMovement()->StopMovementImmediately();
    Health=100;const auto S=Spec(WeaponIndex);Ammo=S.magazine;Reserve=S.reserve;
    GetWorldTimerManager().ClearTimer(ReloadTimer);bReloading=false;
    if(bTrialMap){
        UnCrouch();StopJumping();bJumpHeld=false;
        CastChecked<UContractMovement>(GetCharacterMovement())->bWalkRequested=false;
        const bool Range=PracticeLane==2;
        const FVector At=Range?FVector(2970,1320,94):FVector(-3950,PracticeLane==1?-200:-1450,94);
        SetActorLocationAndRotation(At,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        if(Controller)Controller->SetControlRotation(FRotator::ZeroRotator);
        for(TActorIterator<AContractTarget> It(GetWorld());It;++It)It->ResetDrill(Range);
        for(TActorIterator<AContractGrenade> It(GetWorld());It;++It)It->Destroy();
        RangeTrial.Reset(WeaponIndex);
        bScoped=bLocalScope=false;NextLocalThrow=NextThrow=UtilityAnim=0;
        ViewThrow->SetVisibility(false);
        LastLocalShot=LastServerShot=-100.f;
        ShotFade=LandingDip=StrafeLean=0.f;
        BlindDuration=BlindStrength=0;BlindEndServerTime=-1.f;
        if(auto* PC=Cast<AContractController>(Controller))PC->FlashEnd=-1.f;
    }else if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>()){
        if(auto* Start=GM->ChoosePlayerStart(Controller)){
            SetActorLocationAndRotation(Start->GetActorLocation(),Start->GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
            if(Controller)Controller->SetControlRotation(Start->GetActorRotation());
        }
    }
    Attempts=HeadHits=OpeningSpeed=ConfirmedKills=0;DamageDealt=0;OpeningStance=0;
    ImpactMarks->ClearInstances();NextMark=0;AimRecovery={};LastDamageFeedback=-100.f;
    Hops={};bLastGround=false;
    CastChecked<UContractMovement>(GetCharacterMovement())->LandingWindow=0.f;
    Trial.Reset();PeakSpeed=0;HopCount=0;ConfirmedHits=0;FallSpeed=StepDistance=0;
    LocalBurst=ServerBurst=0;LocalKick=0;bTrigger=false;
    NextLocalShot=NextServerShot=0;JumpBufferedUntil=-1.f;NextJumpPress=0.f;ForceNetUpdate();
}
void AContractCharacter::Tick(float Dt){
    Super::Tick(Dt);
    if(!IsAlive()){PoseFall(Dt);return;}
    ShotAge=FMath::Min(1.f,ShotAge+Dt);
    ToolBlend=ContractHandling::Follow(ToolBlend,UseStart>=0?1.f:0.f,Dt,16.f);
    if(UseStart>=0){bTrigger=false;bLocalScope=false;}
    const float Now=GetWorld()->GetTimeSeconds();
    const float Speed=GetVelocity().Size2D();
    const bool Ground=GetCharacterMovement()->IsMovingOnGround();
    View->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    if(bDetailedOperator)PoseOperator(Dt);
    if(bReloading){
        const float Prev=ReloadElapsed;ReloadElapsed+=Dt;
        if(!bWasReloading){ReloadElapsed=0;PlayCue(MagOutSound?MagOutSound.Get():ReloadSound.Get(),.65f);}
        const float Duration=Spec(WeaponIndex).reload;
        if(Prev<Duration*.48f&&ReloadElapsed>=Duration*.48f&&MagOutSound)PlayCue(ReloadSound,.60f);
        if(Prev<Duration*.83f&&ReloadElapsed>=Duration*.83f)PlayCue(BoltSound,.52f);
    }else ReloadElapsed=0.f;
    if(bArtV2&&WeaponIndex==2&&WorldMag){
        const auto Pose=ContractHandling::Rifle(ReloadElapsed/Spec(WeaponIndex).reload);
        WorldMag->SetRelativeLocation(FVector(-3,-1,-21)*Pose.magazine);
    }
    const auto Handling=ContractHandling::Rifle(bReloading?ReloadElapsed/Spec(WeaponIndex).reload:0.f);
    const float Slide=WeaponIndex==0?(1.f-ContractHandling::Ease(ShotAge,0,.115f)):0.f;
    const float Rack=(WeaponIndex==2||WeaponIndex==3)?Handling.bolt:0.f;
    const FVector ActionOffset(-2.5f*Slide-4.5f*Rack,0,0);
    WorldAction->SetRelativeLocation(ActionOffset);
    ViewAction->SetRelativeLocation(ActionOffset);
    bWasReloading=bReloading;
    if(IsLocallyControlled()&&IsPlayerControlled()){
        if(bFrozen)bLocalScope=false;
        if(auto* PC=Cast<AContractController>(Controller)){PC->ApplyExposure(View);View->SetFieldOfView(FMath::FInterpTo(View->FieldOfView,IsLocalScoped()?40.f:PC->Fov,Dt,20.f));if(PC->bSettingsOpen)bTrigger=false;}
        if(bTrialMap){
            const FVector Pos=GetActorLocation();
            if(PracticeLane==2)RangeTrial.Update(Pos.X,Now);
            Trial.Sample(Pos.X,Pos.Y,Pos.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Ground,Now);
        }
        PeakSpeed=FMath::Max(PeakSpeed,Speed);
        if(!Ground&&bLastGround&&GetVelocity().Z>0){
            ++HopCount;Hops.Jump(Speed,Now);
        }
        bLastGround=Ground;
        if(bPressedJump&&!Ground)StopJumping();
        if(LocalInputAllowed()&&JumpBufferedUntil>=0&&Ground&&Now<=JumpBufferedUntil){JumpBufferedUntil=-1;Jump();}
        RecoverPitch(Now,Dt);
        if(bTrigger&&Spec(WeaponIndex).automatic)LocalFire();
        if(Now-LastLocalShot>.23f)LocalBurst=0;
        LocalKick=ContractHandling::Follow(LocalKick,0.f,Dt,Spec(WeaponIndex).recovery);
        DrawAge+=Dt;
        const float Draw=1.f-ContractHandling::Ease(DrawAge,0,.28f);
        const float Seat=ContractHandling::Ease(DrawAge,.12f,.21f)-ContractHandling::Ease(DrawAge,.21f,.31f);
        const float Breath=FMath::Sin(Now*1.86f)*.115f;
        const bool Blade=WeaponIndex==ContractMatch::Knife;
        const auto Cut=ContractHandling::Slash(Now-LastLocalShot);
        const float Side=FMath::Clamp(float(FVector::DotProduct(GetVelocity(),GetActorRightVector()))/WeaponRunSpeed(),-1.f,1.f);
        StrafeLean=ContractHandling::Follow(StrafeLean,Side,Dt,14.f);
        if(Ground&&FallSpeed>245.f)LandingDip=FMath::Min(1.6f,FallSpeed/350.f);
        LandingDip=ContractHandling::Follow(LandingDip,0.f,Dt,12.f);
        ShotFade=FMath::Max(0.f,ShotFade-Dt);
        Flash->SetIntensity(ShotFade>0&&WeaponIndex!=ContractMatch::Knife?5500.f:0.f);Muzzle->SetVisibility(bArtV2&&ShotFade>0&&WeaponIndex!=ContractMatch::Knife&&!IsLocalScoped());
        if(WeaponIndex==4){ViewWeapon->SetVisibility(!IsLocalScoped());ViewArmR->SetVisibility(bArtV2&&!IsLocalScoped());ViewArmL->SetVisibility(bArtV2&&!IsLocalScoped());}
        ViewBob+=Dt*FMath::Clamp(Speed/550.f,0.f,1.f)*13.f;
        const float BobScale=Ground?FMath::Clamp(Speed/550.f,0.f,1.f):0.f;
        FVector Offset(-LocalKick*1.28f,FMath::Sin(ViewBob*.5f)*BobScale*.47f,FMath::Cos(ViewBob)*BobScale*.36f);
        const float T=FMath::Clamp(ReloadElapsed/Spec(WeaponIndex).reload,0.f,1.f);
        const auto ReloadPose=ContractHandling::Rifle(T);
        const float Tilt=bReloading?ReloadPose.turn:0.f;
        const float Pull=bReloading?FMath::Clamp(FMath::Min(T/.31f,(.77f-T)/.24f),0.f,1.f):0.f;
        Offset+=FVector(-5,2,WeaponIndex==2?-5:-11)*Tilt;
        Offset+=FVector(-5,2,-14)*Draw+FVector(0,-.64f*StrafeLean,-LandingDip);
        UtilityAnim=FMath::Max(0.f,UtilityAnim-Dt);const float ThrowT=1.f-UtilityAnim/.48f;
        if(UtilityAnim>0){Offset+=FVector(-4,2,-23)*FMath::Sin(PI*ThrowT);ViewThrow->SetRelativeLocation(FVector(30+24*ThrowT,13,-19+25*FMath::Sin(PI*ThrowT)));ViewThrow->SetRelativeRotation(FRotator(ThrowT*50,0,ThrowT*25));}
        ViewThrow->SetVisibility(UtilityAnim>.17f&&ViewThrow->GetStaticMesh()!=nullptr);
        if(bArtV2){
            ViewArmL->SetRelativeRotation(FRotator(-11*ReloadPose.reach,5*ReloadPose.bolt,-19*ReloadPose.reach));
            ViewMag->SetRelativeRotation(FRotator(9*ReloadPose.magazine,0,-6*ReloadPose.magazine));
            if(WeaponIndex==2){
                const FVector Magazine=FVector(-3,-1,-21)*ReloadPose.magazine+FVector(0,0,.75f)*ReloadPose.seat;
                ViewMag->SetRelativeLocation(Magazine);
                ViewArmL->SetRelativeLocation(FVector(-22,1,-5)*ReloadPose.reach+Magazine+FVector(-34,1,4)*ReloadPose.bolt);
            }else{
                ViewMag->SetRelativeLocation(FVector(-3,-1,-25)*Pull);
                ViewArmL->SetRelativeLocation((WeaponIndex==0?FVector(-2.0,2.25,-1.4):FVector::ZeroVector)+FVector(WeaponIndex==0?-4:-12,3,-24)*Pull+FVector(0,0,1)*ReloadPose.seat);
            }
        }
        // Cosmetic motion only. Camera, movement and server shot origin stay untouched.
        Offset+=FVector(.8f*Seat,Draw*4,Breath+.45f*Seat)+FVector(-4,6,-21)*ToolBlend;
        if(Blade)Offset+=FVector(-3,4,1)*Cut.wind+FVector(8,-24,5)*Cut.sweep;
        // A short shove on the arms only. No forced camera rotation or aim correction.
        if(const auto* PC=Cast<AContractController>(Controller)){
            const auto& Hit=PC->Incoming.recent[0];
            const float Shove=Hit.Pulse(Now)*Hit.Weight();
            Offset+=FVector(-1.9f,.55f,-1.48f)*Shove;
        }
        ViewWeapon->SetRelativeLocation(ViewRest+Offset);
        const float Pitch=(Blade?31.f+6*Cut.wind-29*Cut.sweep:LocalKick*1.35f)-(WeaponIndex==2?7.f:15.f)*Tilt-23.f*Draw+2.1f*Seat;
        const float Yaw=Blade?-31.f+14*Cut.wind-49*Cut.sweep:9.f*Draw-1.5f*StrafeLean;
        const float Roll=FMath::Sin(ViewBob*.5f)*BobScale*.6f-1.35f*StrafeLean+21.f*Draw+(Blade?19.f+43*Cut.sweep:(WeaponIndex==2?24.f:16.f)*Tilt);
        const bool LongGun=WeaponIndex>=1&&WeaponIndex<=4;
        ViewWeapon->SetRelativeRotation(FRotator(Pitch+(LongGun?1.f:0.f),Yaw-(LongGun?5.f:Blade?2.f:7.f),Roll+(LongGun?3.f:0.f)));
    }
    // Use the floor the movement solver actually hit, including on remote pawns.
    // An idle character never makes a "landing" sound on spawn or during prep.
    if(GetNetMode()==NM_DedicatedServer||!CanAct()){StepDistance=FallSpeed=0;return;}
    if(!Ground){FallSpeed=FMath::Max(FallSpeed,-float(GetVelocity().Z));StepDistance=0;return;}
    const bool Landing=FallSpeed>245.f;
    const float LandingGain=FMath::Clamp(FallSpeed/520.f,.45f,1.f);
    FallSpeed=0;
    if(Speed<45.f)StepDistance=0;
    else StepDistance+=Speed*Dt;
    const bool Quiet=Speed<.55f*WeaponRunSpeed();
    const float Stride=bIsCrouched?175.f:Quiet?125.f:170.f;
    if(!Landing&&StepDistance<Stride)return;
    StepDistance=Landing?0.f:FMath::Fmod(StepDistance,Stride);
    const auto& Floor=GetCharacterMovement()->CurrentFloor.HitResult;
    const auto* Underfoot=Floor.GetActor();
    int Surface=0;
    if(Underfoot){
        if(Underfoot->ActorHasTag(TEXT("Step_metal")))Surface=1;
        else if(Underfoot->ActorHasTag(TEXT("Step_wood")))Surface=2;
        else if(Underfoot->ActorHasTag(TEXT("Step_cobble")))Surface=3;
        else if(!Underfoot->ActorHasTag(TEXT("Step_stone"))){
            // Existing editable maps are preserved on import. Recognise their kit materials too.
            if(auto* Component=Floor.GetComponent())if(auto* Mat=Component->GetMaterial(0)){
                const FName Id=Mat->GetFName();
                if(Id==TEXT("M_Steel")||Id==TEXT("M_SatinSteel")||Id==TEXT("M_Corrugated")||Id==TEXT("M_Container")||Id==TEXT("M_Roof"))Surface=1;
                else if(Id==TEXT("M_Wood")||Id==TEXT("M_CrateWood"))Surface=2;
                else if(Id==TEXT("M_Pavers")||Id==TEXT("M_Brick")||Id==TEXT("M_RedBrick")||Id==TEXT("M_Asphalt"))Surface=3;
            }
        }
    }
    const int Variant=(StepIndex++%4);
    const int Index=Surface*4+Variant;
    if(!StepSounds.IsValidIndex(Index)||!StepSounds[Index])return;
    const float Gain=Landing?LandingGain:bIsCrouched?.11f:Quiet?.18f:.63f;
    const FVector Feet=GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    UGameplayStatics::PlaySoundAtLocation(this,StepSounds[Index],Feet,Gain*AudioGain(),Landing?.85f:.96f+Variant*.03f,0.f,SpatialAudio);
}
void AContractCharacter::LocalFire(){
    if(!CanAct()||UseStart>=0||bReloading||!Controller||!LocalInputAllowed()||UtilityAnim>0)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto S=Spec(WeaponIndex);
    if(Now<NextLocalShot)return;
    if(WeaponIndex!=ContractMatch::Knife&&DisplayAmmo()<=0)return;
    if(Now-LastLocalShot>.23f)LocalBurst=0;
    NextLocalShot=ContractWeapon::NextShot(Now,NextLocalShot,ContractWeapon::Interval(S),S.automatic&&LocalBurst>0);
    LastLocalShot=Now;++LocalBurst;
    const FVector Aim=Controller->GetControlRotation().Vector();
    ServerFire(FVector_NetQuantizeNormal(Aim),LocalMagazine.Request(),WeaponIndex);
    // Immediate local kick and audio; the server independently validates/damages.
    PlayShot(true);
    LocalKick=FMath::Min(3.f,LocalKick+(WeaponIndex==ContractMatch::Knife?2.6f:.85f));ShotFade=.035f;
    if(auto* PC=Cast<APlayerController>(Controller)){
        FRotator R=PC->GetControlRotation();
        const float Before=FRotator::NormalizeAxis(R.Pitch);
        R.Pitch=FMath::Clamp(Before+ContractWeapon::Pitch(static_cast<ContractWeapon::Type>(WeaponIndex),LocalBurst),-85.f,85.f);
        AimRecovery.Kick(Before,R.Pitch);
        R.Yaw+=ContractWeapon::Yaw(static_cast<ContractWeapon::Type>(WeaponIndex),LocalBurst);
        PC->SetControlRotation(R);
    }
}
void AContractCharacter::PlayShot(bool bFirstPerson){
    if(ShotSounds.IsValidIndex(WeaponIndex)&&ShotSounds[WeaponIndex]){
        if(bFirstPerson)UGameplayStatics::PlaySound2D(this,ShotSounds[WeaponIndex],.75f*AudioGain(),1.f);
        else UGameplayStatics::PlaySoundAtLocation(this,ShotSounds[WeaponIndex],GetActorLocation()+FVector(0,0,50),.9f*AudioGain(),1.f,0.f,SpatialAudio);
    }
}
int32 AContractCharacter::DisplayAmmo() const{
    if(HasAuthority()||!IsLocallyControlled()||WeaponIndex==ContractMatch::Knife)return Ammo;
    return LocalMagazine.Available(Ammo,ProcessedShot);
}
void AContractCharacter::BotShoot(const FVector& Direction){
    if(HasAuthority()&&!IsPlayerControlled())ServerFire_Implementation(FVector_NetQuantizeNormal(Direction),0,WeaponIndex);
}
void AContractCharacter::BotReload(){
    if(HasAuthority()&&!IsPlayerControlled()){
        if(Reserve>0)ServerReload_Implementation();
        else if(WeaponIndex!=0)Equip(0);
    }
}
void AContractCharacter::ServerFire_Implementation(FVector_NetQuantizeNormal Aim,uint16 RequestId,uint8 ExpectedWeapon){
    // Acknowledge rejected requests too. RequestId affects local display only.
    ProcessedShot=RequestId;
    ForceNetUpdate();
    if(WeaponIndex!=ExpectedWeapon||UseStart>=0)return;
    if(!CanAct()||!Controller||bReloading||(WeaponIndex!=ContractMatch::Knife&&Ammo<=0))return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto S=Spec(WeaponIndex);
    const bool Continuing=ServerBurst>0&&Now-LastServerShot<=.23f;
    if(!ContractWeapon::CanFire(Now,NextServerShot,Continuing))return;
    const FVector Trusted=Controller->GetControlRotation().Vector();
    const FVector Direction=FVector(Aim).GetSafeNormal();
    if(Direction.IsNearlyZero()||FVector::DotProduct(Trusted,Direction)<.94f)return;
    NextServerShot=ContractWeapon::NextShot(Now,NextServerShot,ContractWeapon::Interval(S),Continuing);
    if(Now-LastServerShot>.23f)ServerBurst=0;
    LastServerShot=Now;
    if(WeaponIndex!=ContractMatch::Knife)--Ammo;
#if !UE_BUILD_SHIPPING
    if(auto* GS=GetWorld()->GetGameState<AContractState>();GS&&GS->bRifleDuel&&FParse::Param(FCommandLine::Get(),TEXT("ContractSmoke")))
        UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET shot team=%d ammo=%d"),Team,Ammo);
#endif
    const float Spread=WeaponIndex==ContractMatch::Knife?0.f:ContractWeapon::Spread(S,GetVelocity().Size2D()/WeaponRunSpeed(),GetCharacterMovement()->IsFalling(),ServerBurst++)+(WeaponIndex==4&&!bScoped?.85f:0.f);
    const FVector From=GetPawnViewLocation();
    const FVector To=From+FMath::VRandCone(Direction,FMath::DegreesToRadians(Spread))*(WeaponIndex==ContractMatch::Knife?ContractCombat::KnifeReach:15000.f);
    FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(ContractShot),true,this);
    const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Params);
    if(bTrialMap&&PracticeLane==2)RangeTrial.Fire(GetActorLocation().X,Now);
    if(Attempts++==0){
        OpeningSpeed=FMath::RoundToInt(GetVelocity().Size2D());
        OpeningStance=static_cast<uint8>(ContractFeedback::Opening(
            GetVelocity().Size2D()/WeaponRunSpeed(),GetCharacterMovement()->IsFalling()));
    }
    bool Mark=false;
    if(bHit&&Hit.GetActor()){
        auto* Victim=Cast<AContractCharacter>(Hit.GetActor());
        auto* Target=Cast<AContractTarget>(Hit.GetActor());
        auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();
        const auto Kind=ContractFeedback::Classify(Victim!=nullptr,
            Victim&&GM&&GM->CanDamage(Controller,Victim->GetController()),Target&&GM&&GM->IsPractice());
        Mark=Kind==ContractFeedback::Contact::World&&Hit.GetComponent()
            &&Hit.GetComponent()->GetCollisionObjectType()==ECC_WorldStatic;
        if(ContractFeedback::Scores(Kind)){
            const bool Head=Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
            const float Amount=WeaponIndex==ContractMatch::Knife?55.f:ContractWeapon::Damage(S,Head,FVector::Distance(From,Hit.ImpactPoint));
            FPointDamageEvent Event(Amount,Hit,Direction,UDamageType::StaticClass());
            const float Applied=Hit.GetActor()->TakeDamage(Amount,Event,Controller,this);
            if(Applied>0){
                ++ConfirmedHits;
                DamageDealt+=Applied;
                if(Head)++HeadHits;
                if(Target&&bTrialMap&&PracticeLane==2&&Target->Health<=0)RangeTrial.Down(Head);
                const bool Kill=Victim&&!Victim->IsAlive();
                if(Kill)++ConfirmedKills;
                if(IsPlayerControlled())ClientHit(Kill,Head);
            }
        }
    }
    MulticastShot(FVector_NetQuantize10(Mark?FVector(Hit.ImpactPoint):FVector::ZeroVector),
        FVector_NetQuantizeNormal(Mark?FVector(Hit.ImpactNormal):FVector::UpVector),Mark);
    ForceNetUpdate();
}
int32 AContractCharacter::MarkCount() const{
    return ImpactMarks?ImpactMarks->GetInstanceCount():0;
}
void AContractCharacter::MulticastShot_Implementation(FVector_NetQuantize10 Point,FVector_NetQuantizeNormal Normal,bool bMark){
    ShotAge=0;
    if(GetNetMode()==NM_DedicatedServer)return;
    if(!IsLocallyControlled()||!IsPlayerControlled())PlayShot(false);
    if(!bMark||WeaponIndex==ContractMatch::Knife||!ImpactMarks||!ImpactMarks->GetStaticMesh())return;
    // One bounded instance buffer per shooter. Never add collision or attach marks to a victim.
    const FVector N=FVector(Normal).GetSafeNormal();
    if(N.IsNearlyZero())return;
    const FTransform Stamp(FRotationMatrix::MakeFromZ(N).ToQuat(),FVector(Point)+N*.08,
        FVector(.029,.029,.003));
    if(MarkCount()<ContractFeedback::MaxMarks)ImpactMarks->AddInstance(Stamp,true);
    else {
        ImpactMarks->UpdateInstanceTransform(NextMark,Stamp,true,true,true);
        NextMark=(NextMark+1)%ContractFeedback::MaxMarks;
    }
}
void AContractCharacter::ClientHit_Implementation(bool bKill,bool bHead){
    LastDamageFeedback=GetWorld()->GetTimeSeconds();
    bHitWasHead=bHead;bHitWasKill=bKill;
    USoundBase* Cue=bKill?KillSound.Get():bHead?HeadSound.Get():HitSound.Get();
    if(!Cue)Cue=HitSound.Get();
    if(Cue)UGameplayStatics::PlaySound2D(this,Cue,(bKill?.48f:.32f)*AudioGain());
}
void AContractCharacter::ServerReload_Implementation(){
    if(UseStart>=0||!CanAct()||WeaponIndex==ContractMatch::Knife||bReloading||Ammo>=Spec(WeaponIndex).magazine||Reserve<=0)return;
    bReloading=true;MulticastReload();
    GetWorldTimerManager().SetTimer(ReloadTimer,this,&AContractCharacter::FinishReload,Spec(WeaponIndex).reload,false);
    ForceNetUpdate();
}
void AContractCharacter::FinishReload(){
    if(!IsAlive()){bReloading=false;return;}
    const int32 Add=FMath::Min(Spec(WeaponIndex).magazine-Ammo,Reserve);
    Ammo+=Add;Reserve-=Add;bReloading=false;ForceNetUpdate();
}
void AContractCharacter::ApplyFlash(float Strength,float Duration){
    if(!HasAuthority()||!IsAlive())return;auto* GS=GetWorld()->GetGameState<AContractState>();
    const float Now=GS?GS->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();if(BlindEndServerTime-Now>Duration)return;
    BlindStrength=FMath::Clamp(Strength,0.f,1.f);BlindDuration=FMath::Clamp(Duration,.1f,3.5f);BlindEndServerTime=Now+BlindDuration;
    if(auto* PC=Cast<AContractController>(Controller))PC->ClientFlash(BlindStrength,BlindDuration);ForceNetUpdate();
}
void AContractCharacter::PlayCue(USoundBase* Sound,float Gain){
    if(!Sound||GetNetMode()==NM_DedicatedServer)return;
    if(IsLocallyControlled()&&IsPlayerControlled())UGameplayStatics::PlaySound2D(this,Sound,Gain*AudioGain());
    else UGameplayStatics::PlaySoundAtLocation(this,Sound,GetActorLocation(),Gain*.8f*AudioGain(),1.f,0.f,SpatialAudio);
}
void AContractCharacter::MulticastReload_Implementation(){/* Staged cues follow replicated reload state. */}
void AContractCharacter::ServerSelect_Implementation(uint8 I){
    if(UseStart>=0||!IsAlive()||I>ContractMatch::WeaponCount)return;
    const bool Previous=I==ContractMatch::WeaponCount;
    auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();if(!GM)return;
    auto* GS=GetWorld()->GetGameState<AContractState>();
    if(GM->IsPractice()){
        if(Previous)I=LastHeld;
        if(bTrialMap&&PracticeLane==2&&I==ContractMatch::Knife)return;
        if(I!=WeaponIndex)LastHeld=WeaponIndex;
        if(bTrialMap&&PracticeLane==2){
            ApplyRoundWeapon(I);ResetForPractice();
        }else ApplyRoundWeapon(I);
        return;
    }
    if(!GS)return;
    if(GS->Phase==EContractPhase::Prep){if(I<=ContractMatch::PrimaryMax)GM->BuyWeapon(this,I);return;}
    if(GS->Phase!=EContractPhase::Live)return;
    const int Desired=ContractMatch::LiveWeapon(I,RoundPrimary,LastHeld);
    if(ContractMatch::CanSwapLive(WeaponIndex,RoundPrimary,Desired))Equip(Desired);
}
void AContractCharacter::Equip(uint8 I){
    if(!HasAuthority()||I>=ContractMatch::WeaponCount)return;
    LastHeld=WeaponIndex;Inventory.Save(WeaponIndex,Ammo,Reserve);
    GetWorldTimerManager().ClearTimer(ReloadTimer);bReloading=false;bScoped=false;
    WeaponIndex=I;Ammo=Inventory.rounds[I];Reserve=Inventory.reserve[I];ServerBurst=0;
    NextServerShot=GetWorld()->GetTimeSeconds()+.28f;OnRep_Weapon();ForceNetUpdate();
}
void AContractCharacter::ApplyRoundWeapon(uint8 I){
    if(!HasAuthority()||I>=ContractMatch::WeaponCount)return;
    RoundPrimary=I==ContractMatch::Knife?0:I;
    Inventory.Reset();
    GetWorldTimerManager().ClearTimer(ReloadTimer);WeaponIndex=I;Ammo=Inventory.rounds[I];Reserve=Inventory.reserve[I];bReloading=false;bScoped=false;ServerBurst=0;
    NextServerShot=GetWorld()->GetTimeSeconds()+.28f;OnRep_Weapon();ForceNetUpdate();
}
float AContractCharacter::TakeDamage(float Amount,const FDamageEvent& Event,AController* DamageInstigator,AActor* Causer){
    if(!HasAuthority()||!CanAct()||Amount<=0)return 0;
    const auto* Point=Event.IsOfType(FPointDamageEvent::ClassID)?static_cast<const FPointDamageEvent*>(&Event):nullptr;
    const auto* Shooter=Cast<AContractCharacter>(Causer);
    const int32 VestBefore=Armour;
    const bool Protected=bHelmet;
    LastSource=Shooter?Shooter->WeaponIndex:255;
    bLastHead=Point&&Point->HitInfo.GetComponent()&&Point->HitInfo.GetComponent()->ComponentHasTag(TEXT("Head"))
        &&Shooter&&(Shooter->WeaponIndex!=ContractMatch::Knife||(bTrialMap&&Shooter==this));
    if(bLastHead){
        if(bHelmet){
            bHelmetBroken=true;
            Amount=ContractCombat::ApplyHelmet(Amount,bHelmet);
            OnRep_Helmet();
        }
    }else if(Armour>0)Amount=ContractCombat::ApplyArmour(Amount,Armour);
    ++HitsTaken;
    const float Actual=FMath::Min(Health,Amount);
    LastLoss=FMath::CeilToInt(Actual);
    Health-=Actual;
    if(auto* OwnerPC=Cast<AContractController>(Controller)){
        const FVector Source=Point?-FVector(Point->ShotDirection)*100.:Causer?Causer->GetActorLocation()-GetActorLocation():FVector::ZeroVector;
        const uint8 Sector=ContractFeedback::Bearing(float(Source.X),float(Source.Y));
        OwnerPC->ClientImpact(Sector,uint8(LastLoss),uint8(FMath::CeilToInt(Health)),uint8(VestBefore-Armour),
            (Protected&&bLastHead?1:0)|(bLastHead?2:0));
    }
    OnRep_Health();
    if(!IsAlive()){
        if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->OnEliminated(this,DamageInstigator);
    }
    ForceNetUpdate();return Actual;
}
void AContractCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractCharacter,Health);
    DOREPLIFETIME(AContractCharacter,UseStart);
    DOREPLIFETIME_CONDITION(AContractCharacter,UseSite,COND_OwnerOnly);
    DOREPLIFETIME(AContractCharacter,bHelmet);
    DOREPLIFETIME_CONDITION(AContractCharacter,LastSource,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,HitsTaken,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,LastLoss,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,bLastHead,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,bHelmetBroken,COND_OwnerOnly);
    DOREPLIFETIME(AContractCharacter,WeaponIndex);
    DOREPLIFETIME_CONDITION(AContractCharacter,Ammo,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,Reserve,COND_OwnerOnly);
    DOREPLIFETIME(AContractCharacter,bReloading);DOREPLIFETIME(AContractCharacter,BlindEndServerTime);DOREPLIFETIME(AContractCharacter,BlindDuration);DOREPLIFETIME(AContractCharacter,BlindStrength);DOREPLIFETIME_CONDITION(AContractCharacter,bScoped,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,RoundPrimary,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,CarriedPrimary,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,Armour,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,FlashCount,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,HECount,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractCharacter,SmokeCount,COND_OwnerOnly);DOREPLIFETIME(AContractCharacter,bFrozen);
    DOREPLIFETIME(AContractCharacter,Team);
    DOREPLIFETIME_CONDITION(AContractCharacter,ConfirmedHits,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,ConfirmedKills,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,ProcessedShot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,Attempts,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,HeadHits,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,DamageDealt,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,OpeningSpeed,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractCharacter,OpeningStance,COND_OwnerOnly);
}
