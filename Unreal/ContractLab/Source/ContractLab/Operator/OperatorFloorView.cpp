#include "OperatorMatch.h"
#include "OperatorSkyline.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

void AOperatorMatch::AdvanceTowerView(){
    auto* S=State();
    const int32 Floor=OperatorFloors::Address(PreviewFloor)?PreviewFloor:S->Round;
    S->TowerView=uint8(OperatorFloors::Address(Floor,bSwapDistricts));
    S->OnRep_TowerView();
    S->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_FLOOR seq=%d round=%d view=%d swapped=%d"),
        S->TowerRound,S->Round,Floor,int32(bSwapDistricts));
}

void AOperatorState::OnRep_TowerView(){
    namespace Floors=OperatorFloors;
    if(GetNetMode()==NM_DedicatedServer)return;
    if(!Floors::Number(TowerView)){
        if(IsValid(TowerBackdrop.Get()))TowerBackdrop->Destroy();
        TowerBackdrop=nullptr;TowerLooks.Reset();return;
    }
    // One local non-replicated actor. No combat geometry, ticking or live map reload.
    if(!IsValid(TowerBackdrop.Get())){
        auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Operator/Materials/M_TowerVista.M_TowerVista"));
        if(!Cube||!Base){
            UE_LOG(LogTemp,Warning,TEXT("OPERATOR_FLOOR keeping Customs backdrop. Run Tools/SetupTowerVista.ps1."));
            return;
        }
        FActorSpawnParameters Spawn;Spawn.ObjectFlags|=RF_Transient;
        TowerBackdrop=GetWorld()->SpawnActor<AActor>(Spawn);
        if(!TowerBackdrop)return;
        TowerBackdrop->SetActorEnableCollision(false);
        auto* Root=NewObject<USceneComponent>(TowerBackdrop.Get());
        Root->SetMobility(EComponentMobility::Movable);
        TowerBackdrop->SetRootComponent(Root);Root->RegisterComponent();
        TArray<FTransform> Groups[Floors::Count];
        Floors::BuildSkyline([&](const Floors::Block& B){
            const FRotator Side(0,90.*B.Side,0);
            const FVector At=Side.RotateVector(FVector(B.X,B.Y,B.Z)*100.);
            const FRotator Face(0,Side.Yaw,-FMath::RadiansToDegrees(B.Tilt));
            Groups[B.Finish].Emplace(Face.Quaternion(),At,FVector(B.Depth,B.Width,B.Height));
        });
        TowerLooks.Reset();
        for(int32 I=0;I<Floors::Count;++I){
            auto* Look=UMaterialInstanceDynamic::Create(Base,TowerBackdrop.Get());
            if(!Look){
                TowerBackdrop->Destroy();TowerBackdrop=nullptr;TowerLooks.Reset();return;
            }
            TowerLooks.Add(Look);
            auto* Batch=NewObject<UInstancedStaticMeshComponent>(TowerBackdrop.Get());
            Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetStaticMesh(Cube);Batch->SetMaterial(0,Look);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetGenerateOverlapEvents(false);Batch->SetCanEverAffectNavigation(false);
            Batch->SetCastShadow(false);
            Batch->bVisibleInRealTimeSkyCaptures=false;
            Batch->bVisibleInReflectionCaptures=false;
            Batch->SetupAttachment(Root);
            Batch->AddInstances(Groups[I],false,false,false);
            Batch->RegisterComponent();
        }
    }
    const int32 Rise=Floors::Height(TowerView);
    TowerBackdrop->SetActorLocation(FVector(0,0,-Rise));
    for(int32 I=0;I<TowerLooks.Num();++I){
        const auto Hue=Floors::Palette(Floors::Theme(TowerView),Floors::Surface(I));
        TowerLooks[I]->SetVectorParameterValue(TEXT("Tint"),FLinearColor(Hue.R,Hue.G,Hue.B));
        TowerLooks[I]->SetScalarParameterValue(TEXT("Rise"),float(Rise));
        TowerLooks[I]->SetScalarParameterValue(TEXT("Windows"),I==Floors::Glass?1.f:0.f);
    }
}
