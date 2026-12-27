#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ContractArchitecture.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

// One actor per architectural group. The editor serialises completed sections
// into the level, so packaged clients never need Python or loose geometry.
UCLASS()
class CONTRACTLAB_API AContractArchitecture : public AActor
{
    GENERATED_BODY()
public:
    AContractArchitecture();

    UPROPERTY(VisibleAnywhere, Category="Cala")
    TObjectPtr<UProceduralMeshComponent> Geometry;

    UFUNCTION(BlueprintCallable, Category="Cala")
    bool BakeSurface(UMaterialInterface* Finish, const TArray<FVector>& Points, bool Solid);
};
