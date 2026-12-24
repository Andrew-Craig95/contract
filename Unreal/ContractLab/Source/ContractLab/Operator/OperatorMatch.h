#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "ContractMatchRules.h"
#include "OperatorGrid.h"
#include "OperatorMatch.generated.h"

class AOperatorBot;
class AOperatorCharacter;

UENUM()
enum class EOperatorPhase : uint8 { Waiting, Ready, Live, Over, Finished };

struct FOperatorKill {FString By,Down;int8 ByTeam=-1;bool bHead=false;double At=0;};

UCLASS()
class CONTRACTLAB_API AOperatorState : public AGameStateBase {
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) EOperatorPhase Phase=EOperatorPhase::Waiting;
    UPROPERTY(Replicated) float EndsAt=0;       // Server time.
    UPROPERTY(Replicated) int32 Round=0;
    UPROPERTY(Replicated) int32 Blue=0;
    UPROPERTY(Replicated) int32 Orange=0;
    UPROPERTY(Replicated) int8 Attack=0;        // Team on the attack.
    UPROPERTY(Replicated) bool bOvertime=false; // The match is past twelve rounds.
    UPROPERTY(Replicated) bool bLastPush=false; // Time is out but a takeover is still running.
    UPROPERTY(Replicated) FVector_NetQuantize SiteAt[2];
    UPROPERTY(Replicated) uint8 Capture[2];     // Percent.
    UPROPERTY(Replicated) uint8 Taking[2];      // ContractMatch::Site::state.
    UPROPERTY(Replicated) int8 Winner=-1;       // Of the last round, or the match once finished.
    UPROPERTY(Replicated) FString Reason;
    TArray<FOperatorKill> Feed;
    float Left() const{return FMath::Max(0.f,EndsAt-float(GetServerWorldTimeSeconds()));}
    UFUNCTION(NetMulticast,Reliable) void MulticastKill(const FString& By,const FString& Down,int8 ByTeam,bool bHead);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
UCLASS()
class CONTRACTLAB_API AOperatorPlayer : public APlayerState {
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) int8 Team=-1;
    UPROPERTY(Replicated) int32 Kills=0;
    UPROPERTY(Replicated) int32 Deaths=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
/**
 * Attackers take over one of two sites by standing on it; defenders stop them. One life a round,
 * sides swap after six, first to seven. Scoring and takeover timing come from ContractMatchRules.h.
 * URL options: ?Size=1..5 players a side, ?Bots=1..3 difficulty, ?Time=seconds a round. Empty places are filled by bots.
 *
 * Maps need PlayerStarts tagged Attack and Defend, TargetPoints tagged Site_A and Site_B, and for
 * bots TargetPoints tagged Post, Attack or Defend, Lane_0..2 (A side to B side) and Depth_0..1.
 */
UCLASS()
class CONTRACTLAB_API AOperatorMatch : public AGameModeBase {
    GENERATED_BODY()
public:
    AOperatorMatch();
    virtual void InitGame(const FString& Map,const FString& Options,FString& Error) override;
    virtual void StartPlay() override;
    virtual void Tick(float Dt) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;

    FOperatorGrid Grid;
    void OnDown(AOperatorCharacter* Who,AController* By,bool bHead);
    void OnContact(){if(FirstContact<0)FirstContact=LiveFor();}
    static constexpr float SiteRadius=330;
    bool Post(bool bAttack,int32 Lane,int32 Depth,FTransform& Out) const;
    FVector Site(int32 I) const{return Sites[I&1];}
    FVector2D RingSpot(int32 I) const;
    /** Attackers take ground first, then move onto the site together. */
    bool Going() const{return LiveFor()>=GoAt;}
    /** Site being taken over now, or -1. */
    int32 Alarm() const;
    /** 1 while there is time to be patient, 0 when the clock is nearly out. */
    float Rush() const{return FMath::Clamp((RoundTime-LiveFor()-20)/25,0.f,1.f);}
private:
    int32 Size=5,Level=2,SimRounds=0;
    float ReadyTime=5,RoundTime=ContractMatch::LiveSeconds,OverTime=5,LiveAt=0,GoAt=0,FirstContact=-1;
    bool bReady=false;
    UPROPERTY() TArray<TObjectPtr<AOperatorBot>> Bots;
    TArray<FTransform> Starts[2],Posts[2][3][2];
    FVector Sites[2];
    ContractMatch::Site Progress[2];
    float SiteAt=0;
    int32 AttackWins=0,Takeovers=0;
    int32 BotName=0;
    TArray<float> Lengths,Contacts;

    AOperatorState* State() const;
    float LiveFor() const;
    void SetPhase(EOperatorPhase To,float For);
    void FillTeams();
    void TickSites();
    void StartRound();
    void EndRound(int32 Winner,const FString& Why);
    void Alive(int32 (&Count)[2],float (&Health)[2]) const;
    void Report();
};
