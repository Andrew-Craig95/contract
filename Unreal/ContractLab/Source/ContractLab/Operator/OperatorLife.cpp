#include "OperatorLife.h"
#include "ContractGame.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

namespace {constexpr int32 FlockCount=3,PerFlock=7,LitterCount=14;}
bool UOperatorLife::ShouldCreateSubsystem(UObject* Outer) const{
    const auto* W=Cast<UWorld>(Outer);return W&&W->IsGameWorld()&&!IsRunningDedicatedServer()&&Super::ShouldCreateSubsystem(Outer);
}
void UOperatorLife::OnWorldBeginPlay(UWorld& World){
    Super::OnWorldBeginPlay(World);
    if(!World.GetMapName().Contains(TEXT("Operator_"))||World.GetMapName().Contains(TEXT("Operator_Range")))return;
    for(TActorIterator<AStaticMeshActor> It(&World);It;++It)if(It->ActorHasTag(TEXT("Plan")))Area+=It->GetComponentsBoundingBox(true);
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));auto* Dark=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_Chip.M_Chip"));
    if(!Area.IsValid||!Cube||!Dark)return;
    FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;Host=World.SpawnActor<AActor>(P);if(!Host)return;
    auto* Root=NewObject<USceneComponent>(Host);Host->SetRootComponent(Root);Root->RegisterComponent();
    auto Many=[&](int32 Count){
        auto* C=NewObject<UInstancedStaticMeshComponent>(Host);C->SetStaticMesh(Cube);C->SetMaterial(0,Dark);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->SetCanEverAffectNavigation(false);
        C->SetupAttachment(Root);C->RegisterComponent();for(int32 I=0;I<Count;++I)C->AddInstance(FTransform(FQuat::Identity,FVector(0,0,-90000),FVector(.001)),true);return C;
    };
    Wings=Many(FlockCount*PerFlock*2);Paper=Many(LitterCount);
    for(int32 F=0;F<FlockCount;++F){
        Flocks.Add({FVector2D(FMath::FRandRange(Area.Min.X,Area.Max.X),FMath::FRandRange(Area.Min.Y,Area.Max.Y))*.7f,0,FMath::FRandRange(0.f,6.f)});
        for(int32 I=0;I<PerFlock;++I)Birds.Add({F*2.1f+I*.17f+FMath::FRandRange(-.06f,.06f),FMath::FRandRange(1300.f,1900.f),FMath::FRandRange(1300.f,1900.f),FMath::FRandRange(.9f,1.1f),FMath::FRandRange(0.f,6.f),F});
    }
    Litter.SetNum(LitterCount);
    if(auto* S=LoadObject<USoundBase>(nullptr,TEXT("/Game/Operator/Audio/S_Air.S_Air"))){if(auto* Wave=Cast<USoundWave>(S))Wave->bLooping=true;Air=UGameplayStatics::SpawnSound2D(&World,S,.0001f,1,0,nullptr,false,false);}
}
void UOperatorLife::Startle(const FVector& At){for(auto& F:Flocks)if(FVector2D::Distance(F.Centre,FVector2D(At))<3800)F.Fright=FMath::Min(1.f,F.Fright+.35f);}
void UOperatorLife::Tick(float Dt){
    Super::Tick(Dt);if(!Host)return;
    const float Now=GetWorld()->GetTimeSeconds();
    if(Air){
        const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));
        Air->SetVolumeMultiplier(FMath::Max(.0001f,.16f*(PC?PC->Volume:1.f)));if(!Air->IsPlaying())Air->Play();
    }
    for(auto& F:Flocks){F.Fright=FMath::Max(0.f,F.Fright-Dt*.12f);F.Drift+=Dt;}
    for(int32 I=0;I<Birds.Num();++I){
        auto& B=Birds[I];const auto& F=Flocks[B.Flock];const float Scare=F.Fright;
        B.Angle+=Dt*(520*B.Pace*(1+1.6f*Scare))/B.Radius;B.Flap+=Dt*(7+12*Scare);
        const FVector2D Mid=F.Centre+FVector2D(FMath::Cos(F.Drift*.05f),FMath::Sin(F.Drift*.07f))*900;
        const FVector At(Mid.X+FMath::Cos(B.Angle)*B.Radius,Mid.Y+FMath::Sin(B.Angle)*B.Radius*.7f,B.Height+500*Scare+FMath::Sin(B.Angle*2+B.Flap*.1f)*70);
        const FRotator Way(0,FMath::RadiansToDegrees(FMath::Atan2(FMath::Cos(B.Angle)*.7f,-FMath::Sin(B.Angle))),0);
        const float Beat=FMath::Sin(B.Flap)*(FMath::Sin(B.Flap*.21f+I)>-.2f||Scare>.2f?38.f:8.f);   // Beats, then glides.
        for(int32 S=0;S<2;++S){
            const FQuat Q=Way.Quaternion()*FRotator(0,S?14:-14,S?-Beat:Beat).Quaternion();
            Wings->UpdateInstanceTransform(I*2+S,FTransform(Q,At+Q.RotateVector(FVector(0,S?17:-17,0)),FVector(.13,.36,.02)),true,false,true);
        }
    }
    // Moved instances are sent on their own. Marking the whole mesh dirty would rebuild it in the scene every frame.
    // Scraps of paper roll along with the wind near whoever is watching.
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC||!PC->PlayerCameraManager)return;
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();const float Gust=.6f+.4f*FMath::Sin(Now*.35f)+.3f*FMath::Sin(Now*.9f+1);
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    for(int32 I=0;I<Litter.Num();++I){
        auto& L=Litter[I];L.Life-=Dt;
        if(L.Life<=0||FVector::Dist2D(L.At,Eye)>3200){
            FHitResult H;const FVector From=Eye+FVector(FMath::FRandRange(-2600.f,2600.f),FMath::FRandRange(-2600.f,2600.f),0);
            const bool Ok=Area.IsInsideXY(From)&&GetWorld()->LineTraceSingleByObjectType(H,FVector(From.X,From.Y,1200),FVector(From.X,From.Y,-100),Solid)&&H.ImpactPoint.Z<20;
            L.Life=Ok?FMath::FRandRange(8.f,18.f):.4f;L.At=Ok?H.ImpactPoint+FVector(0,0,4):FVector(0,0,-90000);L.Turn=FRotator(0,FMath::FRandRange(0.f,360.f),0);if(!Ok){L.At=FVector(Eye.X,Eye.Y,-9000);}
        }
        if(L.At.Z>-100){
            const float Lift=FMath::Max(0.f,FMath::Sin(Now*1.7f+I*2.3f))*Gust;L.Speed=FVector(120,46+26*FMath::Sin(Now*.8f+I),0)*Gust;
            FHitResult H;const FVector To=L.At+L.Speed*Dt;if(GetWorld()->LineTraceSingleByObjectType(H,L.At+FVector(0,0,10),To+L.Speed.GetSafeNormal()*15+FVector(0,0,10),Solid))L.Life=FMath::Min(L.Life,1.f);else L.At=To;
            L.Turn+=FRotator(0,60,0)*Dt*Gust;L.Turn.Pitch=Lift*50;L.Turn.Roll=Lift*60*FMath::Sin(Now*3+I);
            const float Size=FMath::Clamp(L.Life,0.f,1.f);Paper->UpdateInstanceTransform(I,FTransform(L.Turn,L.At+FVector(0,0,Lift*26),FVector(.15,.11,.004)*FMath::Max(.001f,Size)),true,false,true);
        }else Paper->UpdateInstanceTransform(I,FTransform(FQuat::Identity,L.At,FVector(.001)),true,false,true);
    }
}
