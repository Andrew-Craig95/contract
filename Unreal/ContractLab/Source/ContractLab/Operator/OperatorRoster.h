#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OperatorRoster.generated.h"

class USkeletalMesh;

/**
 * One wearable operator. An artist's character only needs to be skinned to the UE5 mannequin
 * skeleton (SK_Mannequin) and carry the HandGrip_R socket; put its mesh here and nothing else changes.
 */
USTRUCT(BlueprintType)
struct FOperatorLook {
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FText Name;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<USkeletalMesh> Mesh;
    /** First-person arms. Empty keeps the standard ones. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") TObjectPtr<USkeletalMesh> Arms;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FLinearColor Paint=FLinearColor::White;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Look") FLinearColor Accent=FLinearColor::White;
};
/** The five operators on each team: /Game/Operator/Teams/DA_Roster. */
UCLASS(BlueprintType)
class CONTRACTLAB_API UOperatorRoster : public UDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Teams") TArray<FOperatorLook> Blue;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Teams") TArray<FOperatorLook> Orange;
};
