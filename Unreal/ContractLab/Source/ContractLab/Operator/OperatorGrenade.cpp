#include "OperatorGrenade.h"
#include "OperatorRules.h"
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorFx.h"
#include "OperatorMatch.h"
#include "ContractGame.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace {const FCollisionObjectQueryParams Solid(ECC_WorldStatic);}

AOperatorGrenade::AOperatorGrenade(){
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    bReplicates=true;bAlwaysRelevant=true;SetNetUpdateFrequency(30);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    auto Part=[&](const TCHAR* Name){auto* C=CreateDefaultSubobject<UStaticMeshComponent>(Name);C->SetupAttachment(RootComponent);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCanEverAffectNavigation(false);return C;};
    Body=Part(TEXT("Body"));Cloud=Part(TEXT("Cloud"));Cloud->SetCastShadow(false);Cloud->SetVisibility(false);
    Glow=CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));Glow->SetupAttachment(RootComponent);Glow->SetCastShadows(false);Glow->SetIntensity(0);
}
void AOperatorGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorGrenade,Kind);DOREPLIFETIME(AOperatorGrenade,From);DOREPLIFETIME(AOperatorGrenade,Speed);
    DOREPLIFETIME(AOperatorGrenade,Born);DOREPLIFETIME(AOperatorGrenade,At);DOREPLIFETIME(AOperatorGrenade,Gone);
}
float AOperatorGrenade::Clock() const{const auto* GS=GetWorld()->GetGameState();return GS?float(GS->GetServerWorldTimeSeconds()):GetWorld()->GetTimeSeconds();}

// --- Flight ----------------------------------------------------------------------------
void AOperatorGrenade::Launch(const AOperatorCharacter* Who,const FVector& Aim,FVector& OutFrom,FVector& OutSpeed,bool bShort){
    const FVector Eye=Who->Eye(),Hand=Eye+Aim*38-FVector(0,0,6);FHitResult Hit;
    OutFrom=Who->GetWorld()->SweepSingleByObjectType(Hit,Eye,Hand,FQuat::Identity,Solid,FCollisionShape::MakeSphere(6))?Eye:Hand;
    OutSpeed=Aim*(bShort?620:1500)+FVector(0,0,bShort?230:190)+Who->GetVelocity()*.7f;
}
void AOperatorGrenade::Step(const UWorld* World,FVector& P,FVector& V,bool& bOnGround,bool& bBounced){
    bBounced=false;if(bOnGround)return;
    V.Z-=980*StepTime;FHitResult Hit;const FVector To=P+V*StepTime;
    if(!World->SweepSingleByObjectType(Hit,P,To,FQuat::Identity,Solid,FCollisionShape::MakeSphere(5))){P=To;return;}
    if(Hit.bStartPenetrating){P+=Hit.Normal*(Hit.PenetrationDepth+1);V*=.5f;return;}
    P=Hit.Location+Hit.ImpactNormal*.4f;
    const FVector In=Hit.ImpactNormal*FVector::DotProduct(V,Hit.ImpactNormal);
    bBounced=In.SizeSquared()>FMath::Square(90.f);V=(V-In)*.7f-In*.4f;
    if(Hit.ImpactNormal.Z>.7f&&V.SizeSquared()<FMath::Square(80.f)){bOnGround=true;V=FVector::ZeroVector;}
}
AOperatorGrenade* AOperatorGrenade::Throw(AOperatorCharacter* Who,uint8 Kind,const FVector& Aim,bool bShort){
    auto* G=Who->GetWorld()->SpawnActor<AOperatorGrenade>();if(!G)return nullptr;
    FVector A,V;Launch(Who,Aim.GetSafeNormal(),A,V,bShort);
    G->Kind=Kind;G->From=A;G->Speed=V;G->Born=G->Clock();G->Thrower=Who;G->SetActorLocation(A);return G;
}
AOperatorGrenade* AOperatorGrenade::Trap(UWorld* World,const FVector& Where){
    auto* G=World->SpawnActor<AOperatorGrenade>();if(!G)return nullptr;
    G->Kind=Smoke;G->From=Where;G->Speed=FVector::ZeroVector;G->Born=G->Clock();G->Spot=Where;G->SetActorLocation(Where);G->Pop();return G;
}
void AOperatorGrenade::Tick(float Dt){
    Super::Tick(Dt);
    const float Now=Clock();
    if(Steps<0){if(From.IsZero())return;Spot=From;Fly=Speed;Steps=0;Dress();}
    if(Gone<=0){
        const int32 Due=FMath::Min(FMath::FloorToInt((Now-Born)/StepTime),300);
        while(Steps<Due&&Gone<=0){
            bool Hit=false;Step(GetWorld(),Spot,Fly,bGround,Hit);++Steps;
            if(Hit)Play(TEXT("S_Impact_Metal_1"),1500,.35f);
            if(!HasAuthority())continue;
            const float Age=Steps*StepTime;
            if(Kind==Flash?Age>1.5f:Kind==Frag?Age>1.7f:Kind==Smoke?(bGround&&Age>.9f)||Age>3.f:(bGround||(Hit&&Fly.Z>=0&&Age>.05f)||Age>2.2f))Pop();
        }
        SetActorLocationAndRotation(Spot,FRotator(Steps*(bGround?0:9),Steps*(bGround?0:5),0));return;
    }
    const float Age=Now-Gone;
    if(HasAuthority()&&Kind==Fire&&Age<FireLife&&Now>=BurnAt){
        BurnAt=Now+.25f;auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>();
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&IsBurning(AOperatorMatch::Feet(*It))){
            if(Match)Match->Blame=OperatorArmory::Fire;It->TakeDamage(9,FDamageEvent(),Thrower.IsValid()?Thrower->GetController():nullptr,Thrower.Get());if(Match)Match->Blame=OperatorArmory::None;
        }
    }
    if(GetNetMode()==NM_DedicatedServer)return;
    if(Kind==Smoke&&Look){
        const auto ShapeNow=OperatorRules::SmokeAt(Age,SmokeSize,SmokeLife);
        const FVector Mid=FVector(At)+FVector(0,0,ShapeNow.Height);
        const float R=ShapeNow.Radius,Out=ShapeNow.Density;
        Cloud->SetWorldLocation(Mid);Cloud->SetWorldScale3D(FVector(R*2.3f/100));
        Look->SetVectorParameterValue(TEXT("Middle"),FLinearColor(Mid));Look->SetScalarParameterValue(TEXT("Size"),R);Look->SetScalarParameterValue(TEXT("Thick"),Out);
    }
    if(Kind==Frag&&Look){   // A quick dark burst, so nobody has to guess what hit them.
        const float T=FMath::Clamp((GetWorld()->GetTimeSeconds()-ShownAt)/1.1f,0.f,1.f),R=FMath::Lerp(90.f,230.f,1-FMath::Square(1-T));const FVector Mid=FVector(At)+FVector(0,0,50+T*70);
        Cloud->SetWorldLocation(Mid);Cloud->SetWorldScale3D(FVector(R*2.3f/100));
        Look->SetVectorParameterValue(TEXT("Middle"),FLinearColor(Mid));Look->SetScalarParameterValue(TEXT("Size"),R);Look->SetScalarParameterValue(TEXT("Thick"),FMath::Square(1-T)*.95f);Look->SetScalarParameterValue(TEXT("Tone"),FMath::Lerp(6.f,.3f,FMath::Clamp(T*7,0.f,1.f)));
    }
    if(Kind==Fire){
        const float Up=FMath::Clamp(Age*4,0.f,1.f)*FMath::Clamp((FireLife+.4f-Age)*1.5f,0.f,1.f);const auto* PC=GetWorld()->GetFirstPlayerController();
        const FVector Eye=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():FVector::ZeroVector;
        for(int32 I=0;I<Flames.Num();++I){
            const float High=(95+FMath::Frac(I*.618f)*75)*Up;
            const FVector P=FlameBases[I]+FVector(0,0,High*.5f-4);
            Flames[I]->SetWorldLocationAndRotation(P,FRotationMatrix::MakeFromZY((Eye-P).GetSafeNormal2D(),-FVector::UpVector).Rotator());Flames[I]->SetWorldScale3D(FVector(.95f,FMath::Max(.01f,High/100),1));
        }
        Glow->SetIntensity(Up*FMath::FRandRange(26.f,34.f));
    }
    if(Kind==Flash||Kind==Frag)Glow->SetIntensity(FMath::Max(0.f,1-(GetWorld()->GetTimeSeconds()-ShownAt)/.16f)*(Kind==Flash?900:420));
}
// Sample the route on static ground. A step is fine, a wall or a missing floor stops the flame.
bool AOperatorGrenade::FireFloor(const FVector& Point,FVector& Base) const{
    const FVector Start=At,Up(0,0,40);
    Base=Start;
    const int32 Pieces=FMath::Max(1,FMath::CeilToInt(float(FVector::Dist2D(Point,Start))/35.f));
    for(int32 I=1;I<=Pieces;++I){
        FVector Next=FMath::Lerp(Start,Point,double(I)/Pieces);Next.Z=Base.Z;
        FHitResult Ground;
        if(!GetWorld()->LineTraceSingleByObjectType(Ground,Next+Up,Next-Up,Solid)||
           Ground.ImpactNormal.Z<.7||FMath::Abs(Ground.ImpactPoint.Z-Start.Z)>85||
           GetWorld()->LineTraceTestByObjectType(Base+Up,Ground.ImpactPoint+Up,Solid))return false;
        Base=Ground.ImpactPoint;
    }
    return true;
}
bool AOperatorGrenade::IsBurning(const FVector& Feet) const{
    FVector Base;
    return Kind==Fire&&Gone>0&&Clock()-Gone<FireLife&&FVector::Dist2D(Feet,At)<FireSize&&
        FireFloor(Feet,Base)&&FMath::Abs(Feet.Z-Base.Z)<45;
}
bool AOperatorGrenade::Blocks(const UWorld* World,const FVector& A,const FVector& B){
    for(TActorIterator<AOperatorGrenade> It(World);It;++It)if(It->Kind==Smoke&&It->Gone>0){
        const auto ShapeNow=OperatorRules::SmokeAt(It->Clock()-It->Gone,SmokeSize,SmokeLife);
        const FVector Mid=FVector(It->At)+FVector(0,0,ShapeNow.Height);
        if(FMath::PointDistToSegmentSquared(Mid,A,B)<FMath::Square(ShapeNow.Core()))return true;
    }
    return false;
}

// --- Going off -------------------------------------------------------------------------
void AOperatorGrenade::Pop(){
    At=Spot;
    if(Kind==Smoke||Kind==Fire){   // Settles on the floor below.
        FHitResult Hit;if(GetWorld()->LineTraceSingleByObjectType(Hit,Spot+FVector(0,0,4),Spot-FVector(0,0,600),Solid))At=Hit.ImpactPoint;
    }
    Gone=FMath::Max(.001f,Clock());ForceNetUpdate();SetLifeSpan(Kind==Smoke?SmokeLife+2:Kind==Fire?FireLife+1:1.5f);
    auto* By=Thrower.IsValid()?Thrower->GetController():nullptr;auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>();
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It&&(Kind==Flash||Kind==Frag);++It){
        auto* C=*It;if(!C->IsAlive())continue;
        const FVector Eye=C->Eye(),Chest=C->GetActorLocation();const float D=FVector::Dist(Eye,Spot);
        auto Open=[&](const FVector& P){return !GetWorld()->LineTraceTestByObjectType(Spot+FVector(0,0,8),P,Solid);};
        if(Kind==Flash){
            if(D>3200||!Open(Eye)||Blocks(GetWorld(),Eye,Spot))continue;
            const FVector Look_=C->Controller?C->GetControlRotation().Vector():C->GetActorForwardVector();
            const float Turn=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Look_,(Spot-Eye).GetSafeNormal()),-1.,1.)));
            float Power=(Turn<55?1.f:Turn<95?.6f:.22f)*(1-.6f*FMath::Square(D/3200));
            if(Thrower.IsValid()&&C!=Thrower.Get()&&C->IsFriend(Thrower.Get()))Power*=.4f;   // Teammates get a warning in time to squint.
            C->Dazzle(Power);
        }else{
            const float Near=FMath::Min(D,float(FVector::Dist(Chest,Spot)));if(Near>480||(!Open(Eye)&&!Open(Chest)))continue;
            FRadialDamageEvent Event;Event.Origin=Spot;
            if(Match)Match->Blame=OperatorArmory::Frag;C->TakeDamage(115*FMath::Pow(1-Near/480,1.15f),Event,By,Thrower.Get());if(Match)Match->Blame=OperatorArmory::None;
        }
    }
    if(Kind!=Smoke&&Thrower.IsValid())AOperatorBot::Bang(Thrower.Get(),Spot,Kind==Fire?1800:4200);
    OnRep_Gone();
}
void AOperatorGrenade::OnRep_Gone(){
    if(Gone<=0||GetNetMode()==NM_DedicatedServer)return;
    Dress();SetActorLocationAndRotation(FVector(At)+FVector(0,0,Kind==Smoke?4:0),FRotator::ZeroRotator);
    if(ShownAt>0)return;
    ShownAt=GetWorld()->GetTimeSeconds();Body->SetVisibility(Kind==Smoke);
    Play(Kind==Flash?TEXT("S_Flashbang"):Kind==Smoke?TEXT("S_Smoke"):Kind==Frag?TEXT("S_Frag"):TEXT("S_Fire"),Kind==Smoke?2200:Kind==Fire?2600:6000,Kind==Smoke?.6f:1);
    auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>();
    if(Kind==Frag&&Fx)for(int32 I=0;I<12;++I)Fx->Impact(FVector(At)+FMath::VRand()*FVector(110,110,50)+FVector(0,0,45),FVector::UpVector,EOperatorSurface::Stone);
    if(Kind==Flash&&Fx)Fx->Impact(At,FVector::UpVector,EOperatorSurface::Metal);
    if(Kind==Smoke||Kind==Frag)if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_Smoke.M_Smoke"))){
        Look=UMaterialInstanceDynamic::Create(M,this);Cloud->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));Cloud->SetMaterial(0,Look);Cloud->SetVisibility(true);
        Cloud->SetTranslucentSortPriority(20);Cloud->SetUsingAbsoluteLocation(true);Cloud->SetUsingAbsoluteRotation(true);Cloud->SetUsingAbsoluteScale(true);
    }
    if(Kind==Fire)if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_Fire.M_Fire")))for(int32 I=0;I<26;++I){
        auto* C=NewObject<UStaticMeshComponent>(this);C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));auto* L=UMaterialInstanceDynamic::Create(M,this);L->SetScalarParameterValue(TEXT("Seed"),I*1.37f);
        C->SetMaterial(0,L);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->SetUsingAbsoluteLocation(true);C->SetUsingAbsoluteRotation(true);C->SetUsingAbsoluteScale(true);
        const float A=I*2.399f,R=FireSize*.92f*FMath::Sqrt((I+.5f)/26.f);
        FVector Base;
        if(!FireFloor(FVector(At)+FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,0),Base))continue;
        C->SetupAttachment(RootComponent);C->RegisterComponent();Flames.Add(C);FlameBases.Add(Base);
    }
    Glow->SetLightColor(Kind==Fire?FLinearColor(1,.42f,.1f):Kind==Frag?FLinearColor(1,.7f,.4f):FLinearColor(1,1,1));Glow->SetAttenuationRadius(Kind==Fire?700:1400);Glow->SetRelativeLocation(FVector(0,0,60));
}
void AOperatorGrenade::Dress(){
    if(bDressed||GetNetMode()==NM_DedicatedServer)return;
    bDressed=true;Shape(Body,Kind);
}
void AOperatorGrenade::Shape(UStaticMeshComponent* Body,uint8 Kind){
    // A body, a cap, a safety lever and a band, each kind in its own metal.
    static const TCHAR* Skins[4][3]={{TEXT("M_GunSteel"),TEXT("M_GunBlack"),TEXT("M_GunBlack")},{TEXT("M_GunTan"),TEXT("M_GunSteel"),TEXT("M_GunBlack")},{TEXT("M_GunDark"),TEXT("M_GunSteel"),TEXT("M_GunTan")},{TEXT("M_GunWood"),TEXT("M_GunSteel"),TEXT("M_GunSteel")}};
    const bool Round=Kind==Frag;Kind&=3;
    auto Dress=[](UStaticMeshComponent* C,const TCHAR* Mesh,const TCHAR* Skin){
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Mesh,Mesh)));
        if(auto* M=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Operator/Materials/%s.%s"),Skin,Skin)))C->SetMaterial(0,M);
    };
    Dress(Body,Round?TEXT("Sphere"):TEXT("Cylinder"),Skins[Kind][0]);
    Body->SetRelativeScale3D(Round?FVector(.075f,.075f,.085f):FVector(.055f,.055f,Kind==Fire?.15f:.115f));
    static const FName Extra(TEXT("NadePart"));TArray<UStaticMeshComponent*> Parts;
    for(auto& C:Body->GetAttachChildren())if(auto* P=Cast<UStaticMeshComponent>(C);P&&P->ComponentHasTag(Extra))Parts.Add(P);
    while(Parts.Num()<3){
        auto* P=NewObject<UStaticMeshComponent>(Body->GetOwner());P->ComponentTags.Add(Extra);P->SetupAttachment(Body);P->SetCollisionEnabled(ECollisionEnabled::NoCollision);P->SetCanEverAffectNavigation(false);
        P->bOnlyOwnerSee=Body->bOnlyOwnerSee;P->bOwnerNoSee=Body->bOwnerNoSee;P->SetCastShadow(Body->CastShadow);P->SetFirstPersonPrimitiveType(Body->FirstPersonPrimitiveType);P->RegisterComponent();Parts.Add(P);
    }
    Dress(Parts[0],TEXT("Cylinder"),Skins[Kind][1]);Parts[0]->SetRelativeTransform(FTransform(FRotator::ZeroRotator,FVector(0,0,58),FVector(.5f,.5f,.22f)));
    Dress(Parts[1],TEXT("Cube"),Skins[Kind][1]);Parts[1]->SetRelativeTransform(FTransform(FRotator(0,0,0),FVector(Round?46:50,0,24),FVector(.09f,.22f,.8f)));
    Dress(Parts[2],TEXT("Cylinder"),Skins[Kind][2]);Parts[2]->SetRelativeTransform(FTransform(FRotator::ZeroRotator,FVector(0,0,Round?0:18),FVector(Round?1.02f:1.05f,Round?1.02f:1.05f,Round?.1f:.16f)));
}
void AOperatorGrenade::Play(const TCHAR* Name,float Reach,float Level) const{
    if(GetNetMode()==NM_DedicatedServer)return;
    auto* S=LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/Operator/Audio/%s.%s"),Name,Name));if(!S)return;
    const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));
    static TMap<int32,TWeakObjectPtr<USoundAttenuation>> Spaces;auto& Space=Spaces.FindOrAdd(int32(Reach));
    if(!Space.IsValid()){auto* A=NewObject<USoundAttenuation>();A->AddToRoot();A->Attenuation.bAttenuate=A->Attenuation.bSpatialize=true;A->Attenuation.AttenuationShapeExtents=FVector(200,0,0);A->Attenuation.FalloffDistance=Reach;Space=A;}
    UGameplayStatics::PlaySoundAtLocation(this,S,GetActorLocation(),FRotator::ZeroRotator,Level*.6f*(PC?PC->Volume:1.f),1,0,Space.Get());
}
