#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OperatorContracts.generated.h"

/** What the use key does right now. */
UENUM()
enum class EOperatorUse : uint8 { None, TakeTrophy, PlantBomb, Defuse, OpenStash, OpenDrop, TakeGun, Deny, CutBox, FixBox, RemoteDefuse };

/**
 * The contract people and what they offer. Everything here is plain data: to add a person, a job
 * or a site layout, add a line to the tables in OperatorContracts.cpp. A person can know any number of jobs.
 *
 * Every offer covers both sites. Attackers get an easy and a hard goal, defenders a strong and a weak
 * site. Which side is which is drawn when the offer is made.
 */
enum class EOperatorWork : uint8 {
    Setup,    // Defence: what the site looks like.
    Carry,    // Take the trophy and bring it to the exit.
    Plant,    // Plant the bomb and guard it until it goes off.
    Hold,     // Stay on the site until the bar fills. The flags below change what counts.
    Cut,      // Switch off the fuse boxes spread over the site. Defenders can switch them back on.
    Hunt      // Take down this many defenders while they stand on the site.
};
namespace OperatorHold {constexpr uint8 Vip=1,Quiet=2,Clear=4,Crew=8,Linked=16;constexpr int32 CrewSize=3;}

struct FOperatorGoal {
    EOperatorWork Work;
    const TCHAR* Brief;
    int32 Pay;                          // To the team bank when it comes off.
    float Seconds=0;                    // Hold time, the bomb's fuse, or how long the trophy takes to lift.
    uint8 Flags=0;
    bool bNearExit=false;               // Hand over at mid instead of at base.
    int8 Layout=0;
    float Arm=3.5f;                     // How long the bomb takes to plant, or one fuse box to cut.
    int32 Need=0;                       // Fuse boxes, or defenders.
};
/** Goal 0 is the easy one or the strong site, goal 1 the hard one or the weak site. */
struct FOperatorJob {const TCHAR* Name;FOperatorGoal Goals[2];};
/** The extra a contract person offers once hired. Pay now, or later: more after a win, much more after a loss. */
struct FOperatorPerk {const TCHAR* Name;const TCHAR* Brief;int32 Price;int32 IfWon() const{return Price*3/2;}int32 IfLost() const{return Price*5/2;}};
/** What a contract person brings along for free, whichever job it is. It is what makes hiring one unlike hiring another. */
struct FOperatorGift {const TCHAR* Name;const TCHAR* Brief;const TCHAR* Hello;};
struct FOperatorBroker {const TCHAR* Name;const TCHAR* Trade;TArray<FOperatorJob> Jobs;FOperatorPerk Perk;FOperatorGift Gift;};

/** Things a team can buy with its bank before a round. */
struct FOperatorService {const TCHAR* Name;const TCHAR* Brief;int32 Price;};

/** One of these a round, locked in with the vote. Only the Sixth Man comes in three sizes. */
struct FOperatorOrg {const TCHAR* Name;const TCHAR* House;const TCHAR* Brief;int32 Price[3];};
/** What a Timed Clause asks for. */
enum class EOperatorFeat : uint8 {FirstKill,Streak,Heads,Intel,Arrive,Win,Intact,Shut};
/** From and To are seconds into the round, 0 for no limit. Span is how close together a streak has to be. */
struct FOperatorClause {const TCHAR* Name;const TCHAR* Brief;EOperatorFeat What;uint8 Need;float From,To;int32 Pay;float Span=0;};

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
    constexpr int32 Brokers=4,Services=4;
    constexpr uint8 None=255;
    enum EService : uint8 {Wiretap,Racket,Jammer,Embargo};
    // Whose perk is whose.
    enum EAttackPerk : uint8 {LightFingers,ShortFuse,BodyDouble,RushJob};
    enum EDefencePerk : uint8 {FloorPlates,Reinforced,TallTales,MuzzleWatch};
    /** Free extras are switched off: whatever anybody carries has been paid for. Only the -Tour Gifts check still turns them on. */
    CONTRACTLAB_API bool Extras();
    // The gifts, in the same order.
    enum EAttackGift : uint8 {QuickFeet,Fireworks,SuitedUp,OpenDoors};
    enum EDefenceGift : uint8 {Sentry,Plated,SmokeTrap,Spotter};
    constexpr int32 Orgs=3,Boxes=3;
    constexpr float SpotEvery=14;       // Seconds between the spotter's looks.
    /** Seconds, as in Counter-Strike. A kit halves the defuse. */
    constexpr float Fuse=45,DefuseBare=10,DefuseKit=5,BlastRadius=900;
    enum EOrg : uint8 {Vanguard,Spectre,Grid};
    constexpr float DarkFor=8;
    CONTRACTLAB_API const FOperatorOrg& Org(int32 I);
    CONTRACTLAB_API const TCHAR* KitName(int32 I);
    CONTRACTLAB_API const TArray<FOperatorClause>& Clauses(int32 Side);
    /** A team this far under gets no more credit. */
    constexpr int32 CreditFloor=-10000;
    /** What attackers get for winning without finishing the contract, and how many losses in a row raise the loss payment (13,000 at most). */
    constexpr int32 PlainWin=15000,LossSteps=3;
    /** Side 0 is attack, 1 defence. */
    CONTRACTLAB_API const FOperatorBroker& Broker(int32 Side,int32 I);
    /** An offer in one byte: three bits job, two bits person, and bit 5 set when goal 0 is at site B. */
    inline uint8 Offer(int32 Person,int32 Job,bool bSwap){return uint8(Job|Person<<3|(bSwap?32:0));}
    inline int32 Person(uint8 O){return O>>3&3;}
    // Sixth regular Landlord card. Also selectable on its own in development.
    constexpr uint8 LiveWire=29;
    inline bool IsLiveWire(uint8 O){return (O&31)==LiveWire;}
    // Reserved Fuse job 5. Keep it outside the random pool during the playtest.
    constexpr uint8 FalseFlag=13;
    inline bool IsFalseFlag(uint8 O){return (O&31)==FalseFlag;}
    CONTRACTLAB_API const FOperatorJob& FalseFlagJob();
    // Reserve Fuse job 6 for the opt-in trial. The high site bit flips A and B.
    constexpr uint8 DoubleCross=14;
    inline bool IsDoubleCross(uint8 O){return (O&31)==DoubleCross;}
    CONTRACTLAB_API const FOperatorJob& DoubleCrossJob();
    inline const FOperatorJob& Job(int32 Side,uint8 O){
        if(!Side&&IsFalseFlag(O))return FalseFlagJob();
        if(!Side&&IsDoubleCross(O))return DoubleCrossJob();
        const auto& J=Broker(Side,Person(O)).Jobs;return J[FMath::Min<int32>(O&7,J.Num()-1)];}
    /** Which of the two goals is at this site. */
    inline int32 GoalIndex(uint8 O,int32 Site){return (O>>5&1)^(Site&1);}
    inline const FOperatorGoal& GoalAt(int32 Side,uint8 O,int32 Site){return Job(Side,O).Goals[GoalIndex(O,Site)];}
    CONTRACTLAB_API const FOperatorService& Service(int32 I);
    CONTRACTLAB_API const TArray<FOperatorLayout>& Layouts();
    /** Layouts are drawn for a site on the y+ side of mid, and mirrored for one on the other side. That is B, except on Cala. */
    inline bool Flipped(int32 Site,const FVector& Middle){return Middle.Y==0?Site!=0:Middle.Y<0;}
    /** Site space to world. */
    inline FVector Place(int32 Site,const FVector& Middle,float X,float Y,float Z){return Middle+FVector(X,Flipped(Site,Middle)?-Y:Y,Z);}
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
