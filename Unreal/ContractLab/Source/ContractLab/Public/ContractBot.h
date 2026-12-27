#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "ContractBotRules.h"
#include "ContractBot.generated.h"

class AContractCharacter;
UCLASS()
class CONTRACTLAB_API AContractBot : public AAIController {
    GENERATED_BODY()
public:
    AContractBot();
    virtual void Tick(float DeltaSeconds) override;
    void Prepare(int32 SlotIndex,int32 Level,TSharedPtr<ContractBots::Routes> Field);
    void ResetFight();
    int32 Slot=0;
private:
    TSharedPtr<ContractBots::Routes> Routes;
    ContractBots::Skill Skill{};
    TWeakObjectPtr<AContractCharacter> Enemy;
    FVector Travel=FVector::ZeroVector;
    float ScanAt=0,FireAt=0;
    int32 BurstLeft=0;
    bool bOuterRoute=false;
    void Think(AContractCharacter* Self,float Now);
};
