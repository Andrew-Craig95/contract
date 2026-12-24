#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorContracts.generated.h"

/** What the use key does right now. */
UENUM()
enum class EOperatorUse : uint8 { None, TakeTrophy, PlantBomb, Defuse, OpenStash, OpenDrop, TakeGun };

/**
 * The contract people and what they offer. Everything here is plain data: to add a person, a job
 * or a site layout, add a line to the tables in OperatorContracts.cpp.
 */
enum class EOperatorWork : uint8 {
    Setup,    // Defence: decides what sites A and B look like.
    Carry,    // Take the trophy and bring it to the exit.
    Plant,    // Plant the bomb and guard it until it goes off.
    Hold      // Stay on a site until the bar fills. The flags below change what counts.
};
namespace OperatorHold {constexpr uint8 Vip=1,Quiet=2,Clear=4,Both=8;}

struct FOperatorJob {
    const TCHAR* Name;
    const TCHAR* Brief;
    int32 Pay;                          // To the team bank when it comes off.
    EOperatorWork Work=EOperatorWork::Setup;
    int8 Site=-1;                       // 0 A, 1 B, -1 either.
    float Seconds=0;                    // Hold time, or the bomb's fuse.
    uint8 Flags=0;
    bool bNearExit=false;               // Hand over at mid instead of at base.
    int8 Layout[2]={0,0};               // Setups only: the layout at A and at B.
};
struct FOperatorBroker {const TCHAR* Name;const TCHAR* Trade;FOperatorJob Jobs[3];};

/** Things a team can buy with its bank before a round. */
struct FOperatorService {const TCHAR* Name;const TCHAR* Brief;int32 Price;};

struct FOperatorPiece {
    enum EKind : uint8 {Wall,Crate,Container,Deck,Ramp} Kind;
    // In site space: X runs from the attackers' side to the defenders', Y away from mid. Heights from the floor.
    // A ramp climbs from X0 at Z0 to X1 at Z1.
    float X0,Y0,X1,Y1,Z0,Z1;
};
struct FOperatorPlace {float X,Y,Z,Yaw;};
struct FOperatorLayout {
    const TCHAR* Name;
    float Radius,Height;                // Ring size, and the floor height under the objective.
    TArray<FOperatorPiece> Pieces;
    TArray<FOperatorPlace> Posts;       // Where defenders like to stand.
};
namespace OperatorContracts {
    constexpr int32 Brokers=4,Jobs=12,Services=3;
    constexpr uint8 None=255;
    enum EService : uint8 {Wiretap,Racket,Jammer};
    /** Side 0 is attack, 1 defence. */
    CONTRACTLAB_API const FOperatorBroker& Broker(int32 Side,int32 I);
    inline const FOperatorJob& Job(int32 Side,int32 I){return Broker(Side,I/3).Jobs[I%3];}
    CONTRACTLAB_API const FOperatorService& Service(int32 I);
    CONTRACTLAB_API const TArray<FOperatorLayout>& Layouts();
    /** Site space to world. Site B is site A mirrored. */
    inline FVector Place(int32 Site,const FVector& Middle,float X,float Y,float Z){return Middle+FVector(X,Site?-Y:Y,Z);}
}

/** One built site. Server and clients each build their own copy from the layout number. */
UCLASS()
class CONTRACTLAB_API AOperatorSite : public AActor {
    GENERATED_BODY()
public:
    AOperatorSite();
    void Build(int32 InSite,int32 InLayout);
    void Paint(const FLinearColor& Ring);
    int32 Site=0,Layout=-1;
private:
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Parts;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> RingLook;
    void Box(const FVector& Low,const FVector& High,const TCHAR* Material,const TCHAR* Step,bool bSolid,const FRotator& Turn=FRotator::ZeroRotator);
};
