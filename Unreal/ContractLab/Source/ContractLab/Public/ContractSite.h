#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ContractSite.generated.h"
class UStaticMeshComponent;
class UTextRenderComponent;
class UInstancedStaticMeshComponent;
UCLASS()
class CONTRACTLAB_API AContractSite : public AActor {
    GENERATED_BODY()
public:
    AContractSite();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Contract") int32 SiteIndex=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Contract") float CaptureRadius=270.f;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ring;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Terminal;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Sign;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> RingMarks;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
private:
    void RefreshMarker();
};
