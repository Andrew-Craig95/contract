#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "OperatorLife.generated.h"

class UInstancedStaticMeshComponent;

/** Small things that move and a quiet background, so an arena doesn't feel frozen. Local to each screen, with no effect on play. */
UCLASS()
class CONTRACTLAB_API UOperatorLife : public UTickableWorldSubsystem {
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(UOperatorLife,STATGROUP_Tickables);}
    /** Something loud: birds take off. */
    void Startle(const FVector& At);
private:
    struct FBird{float Angle=0,Radius=1,Height=0,Pace=1,Flap=0;int32 Flock=0;};
    struct FFlock{FVector2D Centre;float Fright=0,Drift=0;};
    struct FLitter{FVector At,Speed;FRotator Turn;float Life=0;};
    UPROPERTY() TObjectPtr<AActor> Host;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Wings;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Paper;
    UPROPERTY() TObjectPtr<class UAudioComponent> Air;
    TArray<FBird> Birds;TArray<FFlock> Flocks;TArray<FLitter> Litter;
    FBox Area=FBox(ForceInit);
};
