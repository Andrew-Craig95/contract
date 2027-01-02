#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorLiftTiming.h"
#include "OperatorLift.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

enum class EOperatorLiftKind : uint8 {Service,Freight,Personnel};
struct FOperatorLiftPlace {const TCHAR* Code;const TCHAR* Name;EOperatorLiftKind Kind;FVector At;float Yaw;};

/**
 * One extraction lift as seen and heard. It draws an FCue and has no say in who leaves: no collision, no navigation, no overlap events,
 * nothing replicated. X points out of the front, towards whoever walks up to it.
 */
UCLASS(NotPlaceable,Transient)
class CONTRACTLAB_API AOperatorLift : public AActor {
    GENERATED_BODY()
public:
    AOperatorLift();
    /** The three on Customs, pad centres on the ground. */
    static TConstArrayView<FOperatorLiftPlace> Customs();
    void Build(int32 InId,const FOperatorLiftPlace& InPlace);
    void SetCue(const OperatorLift::FCue& In){Cue=In;}
    const OperatorLift::FCue& GetCue() const{return Cue;}
    OperatorLift::EState State() const{return OperatorLift::StateAt(Cue,Clock());}
    /** The same test the server can use: feet inside the painted border. */
    static bool Holds(const FTransform& Pad,const FVector& At);
    bool Holds(const FVector& At) const{return Holds(GetActorTransform(),At);}
    void Refuse();
    double Clock() const;
    virtual void Tick(float Dt) override;
    int32 Id=-1;
    FOperatorLiftPlace Place{};
private:
    UStaticMeshComponent* Part(const TCHAR* Name,bool bShadow=false);
    UTextRenderComponent* Words(const FVector& At,const FRotator& Turn,float Size,bool bLeft=false);
    void Play(const TCHAR* Name,float Reach,float Level,float Pitch=1);
    void Enter(OperatorLift::EState S,double Late);
    void Say(const FString& Big,const FString& Small);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Leaves[2];
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Edges[4];
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Bars[4];
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Rails[4];
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring[4];
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Slats;
    UPROPERTY() TObjectPtr<UPointLightComponent> Lamp;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Board;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Inside;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Title;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Hint;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Signal;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Car;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Accent;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Pulse;
    UPROPERTY() TMap<FName,TObjectPtr<class USoundAttenuation>> Spaces;
    OperatorLift::FCue Cue;
    OperatorLift::EState Seen=OperatorLift::EState::Locked;
    int32 SeenCycle=0,Beeps=0;
    float ShownShutter=-1,ShownDoor=-1;
    double RefusedAt=-10;
    FString ShownBig,ShownSmall;
};
