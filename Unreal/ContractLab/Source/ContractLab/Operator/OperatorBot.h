#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "OperatorBot.generated.h"

class AOperatorCharacter;
class AOperatorMatch;

/** What separates an easy opponent from a hard one. */
struct FOperatorSkill {
    float Notice;      // Seconds of clear view before it reacts.
    float Hand;        // Aim quickness.
    float Miss;        // Opening aim error, degrees.
    float Settle;      // Seconds for that error to shrink.
    float HeadShare;   // Chance of going for the head.
    float Pause;       // Seconds between bursts.
    float Recoil;      // Share of the kick it controls.
    static FOperatorSkill For(int32 Level);
};
/**
 * A computer player. It only knows what it has seen, heard or been told by a nearby
 * teammate, turns its view at a human rate, and fires through the same gun rules as a person.
 */
UCLASS()
class CONTRACTLAB_API AOperatorBot : public AAIController {
    GENERATED_BODY()
public:
    AOperatorBot();
    virtual void Tick(float Dt) override;
    virtual void UpdateControlRotation(float Dt,bool bUpdatePawn=true) override;

    /** Attackers work up a lane to their site. Defenders hold a lane and answer a takeover. */
    void NewRound(bool bInAttack,int32 InSite,int32 InLane,float InPatience,int32 Level);
    void Hurt(AOperatorCharacter* By);
    /** Can't see for this long. */
    void Blind(float For);
    /** A grenade went off. Everyone on the other side in earshot notices. */
    static void Bang(const AOperatorCharacter* By,const FVector& At,float Radius);
    void Hear(const FVector& At,float Doubt);
    static void Noise(const AOperatorCharacter* Who,float Radius);

    float StuckSeconds=0;
    bool HeadingToSite() const{return bHome;}
    bool Holds(const FVector& At) const{return !bAttack&&GetPawn()&&FVector::Dist(Goal,At)<90;}
    bool HasContact() const{return Target.IsValid();}
private:
    FOperatorSkill Skill=FOperatorSkill::For(2);
    bool bAttack=false,bHome=false;
    bool bGathered=false;
    int32 Site=0,Answered=-1,Lane=0,Depth=0,BurstLeft=0,StrafeWay=1,PathAt=0,StuckRow=0;
    uint32 Taste=0;
    float Patience=1,SenseAt=0,Awareness=0,FireAt=0,StrafeUntil=0,HoldUntil=0,ThreatAge=99,RouteAt=0,LookAt=0,StuckAt=0,CrouchUntil=0,HeardCall=0,AnswerAt=0,CarefulUntil=0;
    bool bVisible=false,bHead=false,bThreat=false,bPosted=false;
    TWeakObjectPtr<AOperatorCharacter> Target,Candidate;
    FVector Threat=FVector::ZeroVector,Spot=FVector::ZeroVector,LookPoint=FVector::ZeroVector,LastPlace=FVector::ZeroVector;
    FVector CornerFrom=FVector::ZeroVector,CornerTo=FVector::ZeroVector,CornerIs=FVector::ZeroVector;   // The last corner worked out.
    FVector2D AimSpeed=FVector2D::ZeroVector,Slip=FVector2D::ZeroVector;
    FVector Goal=FVector::ZeroVector,PathTo=FVector::ZeroVector,Chore=FVector::ZeroVector;
    bool bErrand=false,bUse=false;
    float ErrandAt=0;
    float PostYaw=0;
    TArray<FVector> Path;
    FVector Escape=FVector::ZeroVector;   // A way out after getting stuck several times running.
    float EscapeUntil=0,OnLineAt=0;       // When the way to the next corner was last open.

    TArray<TWeakObjectPtr<AOperatorCharacter>> Passing;   // Teammates it may walk through until they are clear of each other.
    void StopPassing(bool bAll);
    float FreeAt=0;                               // When it was last moving, or not trying to.

    AOperatorCharacter* Me() const;
    AOperatorMatch* Match() const;
    bool Sees(const AOperatorCharacter* Other,FVector& Where) const;
    void Sense(float Step);
    void Engage(float Dt,FVector& Travel);
    void Roam(float Dt,FVector& Travel);
    void Evacuate(float Dt,FVector& Travel);
    int32 LiftGoal=INDEX_NONE;
    double LiftReview=0,CoverUntil=0;
    bool bCovered=false,bSalvaged=false;
    void Steer(const FVector& At,float Quick,float Dt);
    void Halt(FVector& Travel) const;
    bool Follow(const FVector& To,FVector& Travel);
    void NextPost();
    void GoHome(int32 To);
    void Answer();
    FVector Corner(const FVector& Toward) const;
    FVector Ahead(const FVector& End) const;
    float BlindUntil=0,ThrowAt=0;
    void ThinkThrow();
    /** Finds a throw that ends near a spot. */
    bool Lob(const FVector& To,FVector& Aim) const;
};
