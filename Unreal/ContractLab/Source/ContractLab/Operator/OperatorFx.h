#pragma once
#include "CoreMinimal.h"
#include "OperatorSurface.h"
#include "Subsystems/WorldSubsystem.h"
#include "OperatorFx.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

/** Pooled tracers, bullet marks, dust, chips and spent cases for the whole world. */
UCLASS()
class CONTRACTLAB_API UOperatorFx : public UTickableWorldSubsystem {
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(UOperatorFx,STATGROUP_Tickables);}

    /** Build the pools ahead of time, so the first shot doesn't stall. */
    bool Ready();
    void Tracer(const FVector& From,const FVector& To);
    void Impact(const FVector& At,const FVector& Normal,EOperatorSurface Surface);
    void Case(const FVector& From,const FVector& Speed);
private:
    struct FStreak{FVector At,Way;float Left=0;};
    struct FSpark{FVector At,Velocity;float Life=0;};
    struct FBit{FVector At,Speed;FRotator Turn,Spin;float Age=9,Life=1,Size=1;};
    struct FPuff{FVector At,Drift;float Age=9,Size=1;};
    UPROPERTY() TObjectPtr<AActor> Host;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> StreakMeshes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PuffMeshes;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PuffLooks;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> ChipMesh;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> CaseMesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> Hole;
    TArray<FStreak> Streaks;
    TArray<FSpark> Sparks;
    int32 NextSpark=0;
    TArray<FPuff> Puffs;
    TArray<FBit> Chips,Cases;
    int32 NextStreak=0,NextPuff=0,NextChip=0,NextCase=0;
    void Move(TArray<FBit>& Bits,UInstancedStaticMeshComponent* Mesh,const FVector& Shape,float Dt);
};
