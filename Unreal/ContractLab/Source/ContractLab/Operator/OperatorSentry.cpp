#include "OperatorSentry.h"
#include "ContractGame.h"
#include "OperatorCharacter.h"
#include "OperatorFx.h"
#include "OperatorGrenade.h"
#include "OperatorMatch.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

AOperatorSentry::AOperatorSentry(){
    PrimaryActorTick.bCanEverTick=true;bReplicates=true;bAlwaysRelevant=true;SetNetUpdateFrequency(15);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    auto Part=[&](const TCHAR* Name){
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(Name);C->SetupAttachment(RootComponent);C->SetCanEverAffectNavigation(false);
        // Bullets hit it. Nobody bumps into it.
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->SetCollisionObjectType(ECC_WorldDynamic);C->SetCollisionResponseToAllChannels(ECR_Ignore);C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        C->ComponentTags.Add(TEXT("Step_metal"));return C;
    };
    Post=Part(TEXT("Post"));Head=Part(TEXT("Head"));Barrel=Part(TEXT("Barrel"));Eye=Part(TEXT("Eye"));Drum=Part(TEXT("Drum"));
    for(int32 I=0;I<3;++I)Legs[I]=Part(*FString::Printf(TEXT("Leg%d"),I));
    Barrel->SetupAttachment(Head);Eye->SetupAttachment(Head);Drum->SetupAttachment(Head);
}
void AOperatorSentry::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorSentry,Team);DOREPLIFETIME(AOperatorSentry,Health);DOREPLIFETIME(AOperatorSentry,Aim);DOREPLIFETIME(AOperatorSentry,bLocked);
}
void AOperatorSentry::BeginPlay(){
    Super::BeginPlay();
    auto Dress=[](UStaticMeshComponent* C,const TCHAR* Mesh,const FVector& Size,const FVector& At,const TCHAR* Material,const FRotator& Turn=FRotator::ZeroRotator){
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Mesh,Mesh)));C->SetRelativeScale3D(Size/100);C->SetRelativeLocationAndRotation(At,Turn);
        if(auto* M=LoadObject<UMaterialInterface>(nullptr,Material))C->SetMaterial(0,M);
    };
    const TCHAR* Dark=TEXT("/Game/Operator/Scenery/Materials/M_Trim.M_Trim"),*Steel=TEXT("/Game/Operator/Scenery/Materials/M_Steel.M_Steel");
    Dress(Post,TEXT("Cylinder"),FVector(11,11,44),FVector(0,0,82),Dark);
    for(int32 I=0;I<3;++I){   // A tripod.
        const FVector Foot=FRotator(0,60+I*120,0).Vector()*42,Top(0,0,66);Dress(Legs[I],TEXT("Cylinder"),FVector(7,7,(Top-Foot).Size()+4),(Foot+Top)/2,Dark);Legs[I]->SetRelativeRotation(FRotationMatrix::MakeFromZ(Top-Foot).Rotator());}
    Dress(Head,TEXT("Cube"),FVector(50,22,20),FVector(0,0,112),Steel);
    // These two sit on the head, so their sizes are shares of it.
    Barrel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));Barrel->SetRelativeTransform(FTransform(FRotator(90,0,0),FVector(95,0,0),FVector(.28,.23,1.15)));
    if(auto* M=LoadObject<UMaterialInterface>(nullptr,Dark))Barrel->SetMaterial(0,M);
    Drum->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));Drum->SetRelativeTransform(FTransform(FRotator(0,0,90),FVector(-12,78,-15),FVector(.5,1.2,.75)));
    if(auto* M=LoadObject<UMaterialInterface>(nullptr,Dark))Drum->SetMaterial(0,M);
    Eye->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));Eye->SetRelativeTransform(FTransform(FRotator::ZeroRotator,FVector(49,0,30),FVector(.06,.6,.2)));
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_Mark.M_Mark"))){Look=UMaterialInstanceDynamic::Create(Base,this);Eye->SetMaterial(0,Look);}
    OnRep_Health();
}
void AOperatorSentry::OnRep_Health(){
    if(Health>0||GetNetMode()==NM_DedicatedServer)return;
    Head->SetRelativeRotation(FRotator(-34,Head->GetRelativeRotation().Yaw,12));if(Look)Look->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.02f,.02f,.02f));
    if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>())for(int32 I=0;I<4;++I)Fx->Impact(Core()+FMath::VRand()*18,FMath::VRand(),EOperatorSurface::Metal);
}
float AOperatorSentry::TakeDamage(float Amount,const FDamageEvent&,AController* From,AActor* Causer){
    const auto* By=Cast<AOperatorCharacter>(Causer);if(!HasAuthority()||!Works()||Amount<=0||(By&&By->Team==Team))return 0;
    Health=FMath::Max(0.f,Health-Amount);ForceNetUpdate();
    if(!Works()){OnRep_Health();if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->OnSentryDown(By);}
    return Amount;
}
void AOperatorSentry::Tick(float Dt){
    Super::Tick(Dt);
    if(!Works())return;
    const float Now=GetWorld()->GetTimeSeconds();
    if(HasAuthority()&&Now>=ThinkAt){
        ThinkAt=Now+.1f;const auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();
        AOperatorCharacter* Best=nullptr;float Near=Reach;
        if(M&&M->IsLive()&&!M->IsDark())for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||It->Team<0||It->Team==Team)continue;
            const float D=FVector::Dist(It->GetActorLocation(),Core())*(*It==Target?.7f:1.f);if(D>=Near)continue;
            if(GetWorld()->LineTraceTestByObjectType(Core(),It->GetActorLocation()+FVector(0,0,30),FCollisionObjectQueryParams(ECC_WorldStatic))||AOperatorGrenade::Blocks(GetWorld(),Core(),It->GetActorLocation()))continue;
            Near=D;Best=*It;
        }
        if(Best!=Target.Get()){Target=Best;SeenFor=0;Burst=0;}
        SeenFor=Best?SeenFor+.1f:0;bLocked=Best!=nullptr;
        if(Best)Aim=Best->GetActorLocation()+FVector(0,0,20);
        // A moment to get out of its sight before it opens up, then bursts of six.
        if(Best&&SeenFor>=.8f&&Now>=FireAt){
            if(Burst<=0)Burst=6;
            FireAt=Now+(--Burst>0?.1f:1.f);
            const float D=FVector::Dist(Aim,Core());const bool Hit=FMath::FRand()<FMath::Lerp(.7f,.3f,D/Reach)*(Best->GetVelocity().Size2D()>250?.7f:1.f);
            const FVector End=Hit?FVector(Aim):FVector(Aim)+FMath::VRand()*FVector(70,70,40);MulticastShot(End,Hit);
            if(Hit){
                auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>();FHitResult At;At.BoneName=TEXT("spine_03");At.ImpactPoint=End;
                Match->Accused=TEXT("Sentry gun");Best->TakeDamage(7,FPointDamageEvent(7,At,(End-Core()).GetSafeNormal(),UDamageType::StaticClass()),nullptr,this);Match->Accused.Reset();
            }
        }
    }
    if(GetNetMode()==NM_DedicatedServer)return;
    // Sweeps slowly until it sees someone.
    const FRotator Want=bLocked?(FVector(Aim)-Core()).Rotation():FRotator(0,GetActorRotation().Yaw+FMath::Sin(Now*.6f)*50,0);
    Head->SetWorldRotation(FMath::RInterpTo(Head->GetComponentRotation(),Want,Dt,bLocked?9.f:3.f));
    if(Look)Look->SetVectorParameterValue(TEXT("Tint"),bLocked?FLinearColor(1,.06f,.03f)*(FMath::Fmod(Now,.24f)<.12f?1.f:.35f):FLinearColor(1.f,.55f,.08f));
}
void AOperatorSentry::MulticastShot_Implementation(FVector_NetQuantize End,bool bHit){
    if(GetNetMode()==NM_DedicatedServer)return;
    const FVector From=Core()+(FVector(End)-Core()).GetSafeNormal()*75;
    if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>()){Fx->Tracer(From,End);if(!bHit){FHitResult W;if(GetWorld()->LineTraceSingleByObjectType(W,From,From+(FVector(End)-From)*1.6f,FCollisionObjectQueryParams(ECC_WorldStatic)))Fx->Impact(W.ImpactPoint,W.ImpactNormal,EOperatorSurface::Stone);}}
    static TWeakObjectPtr<USoundAttenuation> Space;
    if(!Space.IsValid()){auto* A=NewObject<USoundAttenuation>();A->AddToRoot();A->Attenuation.AttenuationShapeExtents=FVector(200,0,0);A->Attenuation.FalloffDistance=3200;Space=A;}
    const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));
    if(auto* S=LoadObject<USoundBase>(nullptr,TEXT("/Game/Operator/Audio/S_Quiet_Close_1.S_Quiet_Close_1")))UGameplayStatics::PlaySoundAtLocation(this,S,Core(),FRotator::ZeroRotator,.4f*(PC?PC->Volume:1.f),.9f,0,Space.Get());
}
