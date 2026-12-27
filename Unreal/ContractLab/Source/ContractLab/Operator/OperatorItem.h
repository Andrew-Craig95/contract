#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorItem.generated.h"

class AOperatorCharacter;
class UPointLightComponent;
class UStaticMeshComponent;

/** Things in the world that people take, plant or open. The match decides what happens to them. */
UCLASS()
class CONTRACTLAB_API AOperatorItem : public AActor {
    GENERATED_BODY()
public:
    enum EKind : uint8 {Trophy,Bomb,Stash,Drop,Gun,Kit,FuseBox};
    AOperatorItem();
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(ReplicatedUsing=OnRep_Kind) uint8 Kind=Trophy;
    UPROPERTY(Replicated) uint8 Site=0;
    UPROPERTY(Replicated) FVector_NetQuantize At;          // Foot height. Used while nobody carries it.
    UPROPERTY(Replicated) TObjectPtr<AOperatorCharacter> Carrier;
    UPROPERTY(Replicated) bool bHome=true;                 // A trophy still on its plinth.
    UPROPERTY(Replicated) bool bPlanted=false;
    UPROPERTY(Replicated) bool bOpen=false;                // A stash or drop that can be used now, or a fuse box that is still on.

    UPROPERTY(Replicated) int8 Pool=-1;                    // A gun left for this team before the round.
    UPROPERTY(Replicated) float Facing=0;                  // A fuse box: which way it looks.

    FIntPoint Rounds=FIntPoint::ZeroValue;                 // Server: loaded and spare, for a gun.
    TWeakObjectPtr<AOperatorCharacter> Keeper;             // Server: only they may take it, while they carry the trophy.
    float PickAfter=0;                                     // Server: nobody picks it up before this.
    void Place(uint8 InKind,uint8 InSite,const FVector& Where);
    FVector Where() const;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Extra;
    UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Look;
    float DingAt=0;
    bool bWasOpen=false;
    int32 Shown=-1;   // A fuse box: what its light shows.
    UFUNCTION() void OnRep_Kind();
};
