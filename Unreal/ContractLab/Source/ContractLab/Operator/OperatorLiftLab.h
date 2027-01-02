#pragma once
#include "CoreMinimal.h"
#include "OperatorLiftTiming.h"
#include "Subsystems/WorldSubsystem.h"
#include "OperatorLiftLab.generated.h"

class AOperatorCharacter;
class AOperatorLift;

/**
 * A stand-in for the extraction rules, so the lifts can be seen and heard before those exist. Off unless the game starts with
 * -OperatorLifts on Customs. It runs on one screen, sends nothing, and never touches health, kit, money or the match.
 * -OperatorLiftShots=<folder> checks the pads, photographs every state and quits.
 * Delete this file once the match publishes its own FCue for each lift.
 */
UCLASS()
class CONTRACTLAB_API UOperatorLiftLab : public UTickableWorldSubsystem {
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(UOperatorLiftLab,STATGROUP_Tickables);}
private:
    void Call(AOperatorLift* L);
    void Draw(class AHUD* Hud,class UCanvas* Canvas);
    void Tour();
    void CheckPads();
    void CheckLayouts();
    void Expect(bool bOk,const FString& What);
    UPROPERTY() TArray<TObjectPtr<AOperatorLift>> Lifts;
    UPROPERTY() TObjectPtr<class ACameraActor> Camera;
    FDelegateHandle Drawing;
    FString Folder;
    double OpensAt=0,Deadline=0,NextAt=0,LeftAt=-10;
    int32 Step=-1,Stage=0,Pass=0,Fail=0,Aboard=0,LastCycle[3]={0,0,0};
    FVector Held;
};
