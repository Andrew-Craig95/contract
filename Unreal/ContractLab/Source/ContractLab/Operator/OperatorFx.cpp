#include "OperatorFx.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
constexpr int32 StreakCount=20,SparkCount=12,PuffCount=20,ChipCount=90,CaseCount=30;
constexpr float StreakSpeed=30000.f,StreakLength=420.f,PuffLife=.55f;
template<class T> T* Asset(const TCHAR* Path){return LoadObject<T>(nullptr,Path);}
}
bool UOperatorFx::ShouldCreateSubsystem(UObject* Outer) const{
    const auto* W=Cast<UWorld>(Outer);
    return W&&W->IsGameWorld()&&!IsRunningDedicatedServer()&&Super::ShouldCreateSubsystem(Outer);
}
bool UOperatorFx::Ready(){
    if(Host)return true;
    auto* Cube=Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Cylinder=Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Plane=Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Glow=Asset<UMaterialInterface>(TEXT("/Game/Operator/Materials/M_Tracer.M_Tracer"));
    auto* Dust=Asset<UMaterialInterface>(TEXT("/Game/Operator/Materials/M_Dust.M_Dust"));
    auto* Chip=Asset<UMaterialInterface>(TEXT("/Game/Operator/Materials/M_Chip.M_Chip"));
    auto* Brass=Asset<UMaterialInterface>(TEXT("/Game/Operator/Materials/M_Brass.M_Brass"));
    Hole=Asset<UMaterialInterface>(TEXT("/Game/Operator/Materials/M_BulletHole.M_BulletHole"));
    if(!Cube||!Cylinder||!Plane||!Glow||!Dust||!Chip||!Brass||!Hole)return false;
    FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;
    Host=GetWorld()->SpawnActor<AActor>(P);if(!Host)return false;
    auto* Root=NewObject<USceneComponent>(Host);Host->SetRootComponent(Root);Root->RegisterComponent();
    auto Setup=[&](UStaticMeshComponent* C,UStaticMesh* M,UMaterialInterface* Look){
        C->SetStaticMesh(M);C->SetMaterial(0,Look);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);
        C->SetUsingAbsoluteLocation(true);C->SetUsingAbsoluteRotation(true);C->SetUsingAbsoluteScale(true);
        C->SetupAttachment(Root);C->RegisterComponent();
    };
    for(int32 I=0;I<StreakCount+SparkCount;++I){auto* C=NewObject<UStaticMeshComponent>(Host);Setup(C,Cylinder,Glow);C->SetVisibility(false);StreakMeshes.Add(C);}
    for(int32 I=0;I<PuffCount;++I){
        auto* C=NewObject<UStaticMeshComponent>(Host);auto* Look=UMaterialInstanceDynamic::Create(Dust,this);
        Setup(C,Plane,Look);C->SetVisibility(false);PuffMeshes.Add(C);PuffLooks.Add(Look);
    }
    auto Many=[&](UStaticMesh* M,UMaterialInterface* Look,int32 Count){
        auto* C=NewObject<UInstancedStaticMeshComponent>(Host);Setup(C,M,Look);
        for(int32 I=0;I<Count;++I)C->AddInstance(FTransform(FQuat::Identity,FVector(0,0,-90000),FVector(.001)),true);
        return C;
    };
    ChipMesh=Many(Cube,Chip,ChipCount);CaseMesh=Many(Cylinder,Brass,CaseCount);
    Sparks.SetNum(SparkCount);Streaks.SetNum(StreakCount);Puffs.SetNum(PuffCount);Chips.SetNum(ChipCount);Cases.SetNum(CaseCount);
    return true;
}
void UOperatorFx::Tracer(const FVector& From,const FVector& To){
    const float Length=FVector::Distance(From,To);
    if(Length<500||!Ready())return;
    Streaks[NextStreak]={From,(To-From)/Length,Length};NextStreak=(NextStreak+1)%StreakCount;
}
void UOperatorFx::Impact(const FVector& At,const FVector& Normal,EOperatorSurface Surface){
    // A hit on yourself would puff in your own eyes.
    if(const auto* PC=GetWorld()->GetFirstPlayerController();Surface==EOperatorSurface::Flesh&&PC&&PC->PlayerCameraManager&&FVector::Dist(At,PC->PlayerCameraManager->GetCameraLocation())<130)return;
    if(!Ready())return;
    const FVector N=Normal.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
    const bool Flesh=Surface==EOperatorSurface::Flesh,Metal=Surface==EOperatorSurface::Metal;
    const FLinearColor Tint=Flesh?FLinearColor(.22f,.012f,.01f):Metal?FLinearColor(.5f,.5f,.52f):Surface==EOperatorSurface::Wood?FLinearColor(.36f,.25f,.15f):FLinearColor(.52f,.50f,.47f);
    // Reserve separate slots so gunfire cannot evict a tracer. Keep cosmetic
    // variation out of the global random sequence used by the simulation.
    if(Metal){
        FRandomStream Dice{int32(GetTypeHash(At))};
        for(int32 I=0;I<3;++I){
            const FVector Away=(N*.64+Dice.VRand()).GetSafeNormal();
            const FVector V=Away-N*FMath::Min(0.,2.*(Away|N));
            Sparks[NextSpark]={At+N*1.5,V*Dice.FRandRange(225.f,445.f),float(Dice.FRandRange(.047f,.093f))};
            NextSpark=(NextSpark+1)%SparkCount;
        }
    }
    if(!Flesh){
        FRotator Facing=(-N).Rotation();Facing.Roll=FMath::FRandRange(0.f,360.f);
        const float R=FMath::FRandRange(3.4f,4.6f);
        if(auto* D=UGameplayStatics::SpawnDecalAtLocation(this,Hole,FVector(5,R,R),At,Facing,24)){D->SetFadeScreenSize(.0015f);D->SetFadeOut(18,6,false);}
        for(int32 I=0;I<(Metal?3:5);++I){
            auto& B=Chips[NextChip];NextChip=(NextChip+1)%ChipCount;
            B={At+N*2,(N+FMath::VRand()*.75f).GetSafeNormal()*FMath::FRandRange(130.f,420.f)+FVector(0,0,70),FRotator(FMath::FRandRange(0.f,360.f),FMath::FRandRange(0.f,360.f),0),
                FRotator(FMath::FRandRange(-900.f,900.f),FMath::FRandRange(-900.f,900.f),0),0,FMath::FRandRange(.3f,.6f),FMath::FRandRange(.5f,1.35f)};
        }
    }
    Puffs[NextPuff]={At+N*5,N*FMath::FRandRange(50.f,85.f)+FVector(0,0,10),0,Flesh?13.f:Metal?12.f:22.f};
    PuffLooks[NextPuff]->SetVectorParameterValue(TEXT("Tint"),Tint);NextPuff=(NextPuff+1)%PuffCount;
}
void UOperatorFx::Case(const FVector& From,const FVector& Speed){
    if(!Ready())return;
    Cases[NextCase]={From,Speed,FRotator(FMath::FRandRange(0.f,360.f),FMath::FRandRange(0.f,360.f),0),FRotator(FMath::FRandRange(700.f,1400.f),FMath::FRandRange(-900.f,900.f),0),0,1.1f,1};
    NextCase=(NextCase+1)%CaseCount;
}
void UOperatorFx::Move(TArray<FBit>& Bits,UInstancedStaticMeshComponent* Mesh,const FVector& Shape,float Dt){
    for(int32 I=0;I<Bits.Num();++I){
        auto& B=Bits[I];if(B.Age>B.Life+.1f)continue;
        B.Age+=Dt;B.Speed.Z-=980*Dt;B.At+=B.Speed*Dt;B.Turn+=B.Spin*Dt;
        const float Size=B.Age>=B.Life?.001f:B.Size*FMath::Min(1.f,(B.Life-B.Age)*8);
        Mesh->UpdateInstanceTransform(I,FTransform(B.Turn,B.At,Shape*Size),true,false,true);   // Sent on its own, without rebuilding the mesh.
    }
}
void UOperatorFx::Tick(float Dt){
    Super::Tick(Dt);
    if(!Host)return;
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const FVector Eye=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():FVector::ZeroVector;
    for(int32 I=0;I<StreakCount;++I){
        auto& S=Streaks[I];auto* C=StreakMeshes[I].Get();
        if(S.Left<=0){if(C->IsVisible())C->SetVisibility(false);continue;}
        const float Length=FMath::Min(StreakLength,S.Left);
        const float Thick=FMath::Clamp(FVector::Dist(Eye,S.At)/100*.0024f,.011f,.10f);   // Never thinner than a pixel or two, so far shots can be traced back.
        C->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(S.Way).ToQuat(),S.At+S.Way*Length*.5f,FVector(Thick,Thick,Length/100)));
        C->SetVisibility(true);
        const float Go=StreakSpeed*Dt;S.At+=S.Way*Go;S.Left-=Go;
    }
    for(int32 I=0;I<SparkCount;++I){
        auto& S=Sparks[I];auto* C=StreakMeshes[StreakCount+I].Get();
        if(S.Life<=0){if(C->IsVisible())C->SetVisibility(false);continue;}
        const float Scale=FMath::Min(1.f,S.Life*24);
        C->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(S.Velocity).ToQuat(),S.At+S.Velocity*.006,
            FVector(.004*Scale,.004*Scale,.00012*S.Velocity.Size()*Scale)));
        C->SetVisibility(true);
        S.At+=S.Velocity*Dt;S.Velocity.Z-=980*Dt;S.Life-=Dt;
    }
    for(int32 I=0;I<PuffCount;++I){
        auto& P=Puffs[I];auto* C=PuffMeshes[I].Get();
        if(P.Age>=PuffLife){if(C->IsVisible())C->SetVisibility(false);continue;}
        P.Age+=Dt;P.At+=P.Drift*Dt;P.Drift*=FMath::Exp(-5*Dt);
        const float T=FMath::Clamp(P.Age/PuffLife,0.f,1.f);
        PuffLooks[I]->SetScalarParameterValue(TEXT("Fade"),FMath::Square(1-T)*.6f);
        C->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Eye-P.At).ToQuat(),P.At,FVector(P.Size*(.45f+1.5f*FMath::Sqrt(T))/100)));
        C->SetVisibility(true);
    }
    Move(Chips,ChipMesh,FVector(.012,.008,.008),Dt);
    Move(Cases,CaseMesh,FVector(.008,.008,.026),Dt);
}
