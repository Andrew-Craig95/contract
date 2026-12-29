#include "OperatorItem.h"
#include "OperatorArmory.h"
#include "OperatorWeaponData.h"
#include "OperatorCharacter.h"
#include "OperatorMatch.h"
#include "OperatorFx.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

AOperatorItem::AOperatorItem(){
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostUpdateWork;   // After the camera, which it may follow.
    bReplicates=true;bAlwaysRelevant=true;SetNetUpdateFrequency(20);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    for(auto* Slot:{&Body,&Extra}){
        *Slot=CreateDefaultSubobject<UStaticMeshComponent>(Slot==&Body?TEXT("Body"):TEXT("Extra"));
        (*Slot)->SetupAttachment(RootComponent);(*Slot)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    Glow=CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));Glow->SetupAttachment(RootComponent);Glow->SetCastShadows(false);Glow->SetIntensity(0);
}
void AOperatorItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorItem,Kind);DOREPLIFETIME(AOperatorItem,Site);DOREPLIFETIME(AOperatorItem,At);DOREPLIFETIME(AOperatorItem,Carrier);
    DOREPLIFETIME(AOperatorItem,bHome);DOREPLIFETIME(AOperatorItem,bPlanted);DOREPLIFETIME(AOperatorItem,Facing);DOREPLIFETIME(AOperatorItem,Pool);DOREPLIFETIME(AOperatorItem,bOpen);
}
void AOperatorItem::Place(uint8 InKind,uint8 InSite,const FVector& Where){Kind=InKind;Site=InSite;At=Where;SetActorLocation(Where);OnRep_Kind();}
FVector AOperatorItem::Where() const{return Carrier?Carrier->GetActorLocation()-FVector(0,0,Carrier->GetSimpleCollisionHalfHeight()):FVector(At);}
void AOperatorItem::OnRep_Kind(){
    if(GetNetMode()==NM_DedicatedServer)return;
    auto Shape=[](UStaticMeshComponent* C,const TCHAR* Mesh,const FVector& Size,const FVector& Place,const FRotator& Turn=FRotator::ZeroRotator){
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Mesh,Mesh)));C->SetRelativeScale3D(Size/100);C->SetRelativeLocationAndRotation(Place,Turn);
    };
    FLinearColor Tint(1,1,1);const TCHAR* Second=TEXT("/Game/Operator/Scenery/Materials/M_Trim.M_Trim");
    switch(Kind){
    case Trophy:
        Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Operator/Items/SM_Trophy.SM_Trophy")));Tint=FLinearColor(1.f,.72f,.25f);
        Glow->SetLightColor(Tint);Glow->SetAttenuationRadius(300);Glow->SetRelativeLocation(FVector(0,0,95));return;
    case Gun:
        // Site holds which gun it is.
        if(const auto* W=OperatorArmory::Gun(Site);W&&W->Model){Body->SetStaticMesh(W->Model);Body->SetRelativeLocationAndRotation(FVector(0,0,4),FRotator(0,0,90));
            for(UStaticMesh* M:{W->BoltKind==EOperatorBolt::Cylinder?nullptr:W->MagazineModel.Get(),W->BoltModel.Get()})if(M){auto* Part=NewObject<UStaticMeshComponent>(this);Part->SetStaticMesh(M);Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->SetupAttachment(Body);Part->RegisterComponent();}}return;
    case Bomb:Shape(Extra,TEXT("Cube"),FVector(34,24,14),FVector(0,0,8));Shape(Body,TEXT("Cube"),FVector(12,8,4),FVector(0,0,16));Tint=FLinearColor(1,.08f,.04f);break;
    case Kit:Shape(Extra,TEXT("Cube"),FVector(40,26,18),FVector(0,0,9));Shape(Body,TEXT("Cube"),FVector(42,8,20),FVector(0,0,9));Tint=FLinearColor(.3f,1.f,.4f);break;
    case Stash:Shape(Extra,TEXT("Cube"),FVector(46,34,104),FVector(0,0,52));Shape(Body,TEXT("Cube"),FVector(48,26,20),FVector(0,0,84));Tint=FLinearColor(.25f,.95f,1.f);break;
    case FuseBox:Shape(Extra,TEXT("Cube"),FVector(26,58,96),FVector(0,0,92));Shape(Body,TEXT("Cube"),FVector(29,40,9),FVector(0,0,122));Tint=FLinearColor(.12f,.5f,.2f);break;
    default:Shape(Extra,TEXT("Cube"),FVector(74,52,42),FVector(0,0,21));Shape(Body,TEXT("Cylinder"),FVector(7,7,26),FVector(0,0,54));Tint=FLinearColor(1,.62f,.12f);
    }
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_Mark.M_Mark"))){
        Look=UMaterialInstanceDynamic::Create(Base,this);Look->SetVectorParameterValue(TEXT("Tint"),Tint);Body->SetMaterial(0,Look);
    }
    Extra->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Second));
    Glow->SetLightColor(Tint);Glow->SetAttenuationRadius(Kind==Drop?900:360);Glow->SetRelativeLocation(FVector(0,0,Kind==Drop?90:60));
}
void AOperatorItem::Tick(float Dt){
    Super::Tick(Dt);
    const float Now=GetWorld()->GetTimeSeconds();
    const FVector Feet=Where();
    const bool Mine=Carrier&&Carrier->IsViewed();
    if(Kind==Trophy&&Carrier){
        const auto* PC=GetWorld()->GetFirstPlayerController();
        if(Mine&&PC&&PC->PlayerCameraManager){
            // Seen in your own arms: to the left of the gun, or held in the middle without one.
            const FRotator Sight=PC->PlayerCameraManager->GetCameraRotation();const FRotationMatrix M(Sight);const bool Free=Carrier->bUnarmed;
SetActorScale3D(FVector(.58f));
            SetActorLocationAndRotation(PC->PlayerCameraManager->GetCameraLocation()+M.GetUnitAxis(EAxis::X)*(Free?58:62)-M.GetUnitAxis(EAxis::Y)*(Free?0:40)-M.GetUnitAxis(EAxis::Z)*(Free?66:64),Sight.Quaternion()*FRotator(Free?0:8,90,Free?10:4).Quaternion());
        }else{
            // On others: hugged to the chest with free hands, slung on the back with a gun.
            SetActorScale3D(FVector(1));const FVector Ahead=Carrier->GetActorForwardVector();const bool Free=Carrier->bUnarmed;
            SetActorLocationAndRotation(Feet+Ahead*(Free?38:-34)+FVector(0,0,Free?88:82),FRotator(0,Carrier->GetActorRotation().Yaw+90,0));
        }
    }else if(SetActorScale3D(FVector(1));true)SetActorLocationAndRotation(Feet+(Carrier?FVector(0,0,118)-Carrier->GetActorForwardVector()*24:FVector(0,0,Kind==Trophy&&bHome?78:0)),FRotator(0,Kind==Trophy&&bHome?Now*25:Kind==Gun?35:Kind==FuseBox?Facing:0,0));
    if(GetNetMode()==NM_DedicatedServer)return;
    const bool Lit=(Kind==Trophy&&!Carrier)||bPlanted||(Kind==FuseBox?!bOpen:bOpen);
    if(Kind==FuseBox&&Look&&Shown!=int32(bOpen)){   // Green while it is on. Cut, it turns red and throws a few sparks.
        const FLinearColor C=bOpen?FLinearColor(.12f,.5f,.2f):FLinearColor(.5f,.004f,.004f);Look->SetVectorParameterValue(TEXT("Tint"),C);Glow->SetLightColor(C);
        if(Shown==1&&!bOpen)if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>())for(int32 I=0;I<3;++I)Fx->Impact(Feet+FVector(0,0,115)+FMath::VRand()*12,FMath::VRand(),EOperatorSurface::Metal);
        Shown=bOpen;
    }
    const float Blink=Kind==Bomb?(FMath::Fmod(Now,.8f)<.12f?1.f:.1f):Kind==Stash?(FMath::Fmod(Now,1.2f)<.7f?1.f:.35f):Kind==Drop?FMath::FRandRange(.7f,1.f):Kind==FuseBox?(FMath::FRand()<.08f?.1f:.8f):.6f;
    Glow->SetIntensity(Lit?Blink*(Kind==Drop?26:7):0);
    // A closed stash is plain furniture. A drop isn't there until it lands.
    SetActorHiddenInGame((Kind==Drop&&!bOpen)||(Kind==Bomb&&Carrier&&Carrier->IsViewed()));
    if(Kind==Stash)Body->SetVisibility(bOpen);
    if(bOpen!=bWasOpen){   // One sound when it opens. After that the light and the radar show where it is.
        bWasOpen=bOpen;if(bOpen&&(Kind==Stash||Kind==Drop))if(const auto* GS=GetWorld()->GetGameState<AOperatorState>())GS->Sound(Kind==Stash?AOperatorState::Ding:AOperatorState::Flare,Feet);
    }
    if(bPlanted&&Now>=DingAt){
        const auto* GS=GetWorld()->GetGameState<AOperatorState>();
        const double End=GS&&Site<2&&GS->SignalUntil[Site]>0?GS->SignalUntil[Site]:GS?GS->FuseEnds:0.;
        DingAt=Now+FMath::Clamp((GS?float(End-GS->GetServerWorldTimeSeconds()):10)/22,.2f,1.f);
        if(GS)GS->Sound(AOperatorState::Beep,Feet);
    }
}
