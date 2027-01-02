#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "ContractMatchRules.h"
#include "OperatorContracts.h"
#include "OperatorGrid.h"
#include "OperatorFalseFlag.h"
#include "OperatorTower.h"
#include "OperatorMatch.generated.h"

class AOperatorBot;
class AOperatorCharacter;
class AOperatorItem;
class AOperatorSentry;

/** Ready is the planning phase: voting, buying, then a few seconds with the result. */
UENUM()
enum class EOperatorPhase : uint8 { Waiting, Ready, Live, Over, Finished, Extract };

UENUM()
enum class EOperatorExit : uint8 { None, Active, Saved, Killed, Stranded, Reset };

USTRUCT()
struct FOperatorLiftState {
    GENERATED_BODY()
    UPROPERTY() FVector Center=FVector::ZeroVector;
    UPROPERTY() double SealAt=0;     // Pending seal only.
    UPROPERTY() double LastSealAt=0; // Retained for reset cues, including late join.
    double CueSeal() const{return SealAt>0?SealAt:LastSealAt;}
    UPROPERTY() int32 Cycle=0;
};

USTRUCT()
struct FOperatorTransfer {
    GENERATED_BODY()
    UPROPERTY() int32 Sequence=0;
    UPROPERTY() EOperatorExit Outcome=EOperatorExit::None;
    UPROPERTY() int8 Lift=-1;
    UPROPERTY() uint8 Primary=255;
    UPROPERTY() uint8 Secondary=255;
    UPROPERTY() uint8 Armor=0;
    UPROPERTY() bool bHelmet=false;
    UPROPERTY() bool bKit=false;
    UPROPERTY() uint8 Utility[4]={0,0,0,0};
};

struct FOperatorKill {FString By,Down;int8 ByTeam=-1;bool bHead=false;uint8 With=255;double At=0;};

UCLASS()
class CONTRACTLAB_API AOperatorState : public AGameStateBase {
    GENERATED_BODY()
public:
    enum ESound : uint8 {Ding,Flare,Beep,Blast,Money,Alert,Defused};
    UPROPERTY(Replicated) EOperatorPhase Phase=EOperatorPhase::Waiting;
    UPROPERTY(Replicated) float EndsAt=0;       // Server time.
    UPROPERTY(Replicated) bool bLobby=false;
    UPROPERTY(Replicated) int32 SeatsPerTeam=5;
    UPROPERTY(Replicated) int32 Round=0;
    UPROPERTY(Replicated) int32 TowerRound=0;
    UPROPERTY(ReplicatedUsing=OnRep_TowerView) uint8 TowerView=0;
    UFUNCTION() void OnRep_TowerView();
    UPROPERTY(Replicated) double ExtractEnds=0;
    UPROPERTY(Replicated) TArray<FOperatorLiftState> Lifts;
    UPROPERTY(Replicated) int32 Blue=0;
    UPROPERTY(Replicated) int32 Orange=0;
    UPROPERTY(Replicated) int8 Attack=0;        // Team on the attack.
    UPROPERTY(Replicated) bool bLocked=false;   // Votes are in.
    UPROPERTY(Replicated) bool bBriefing=false; // The rules are up, before the first vote.
    UPROPERTY(Replicated) bool bOvertime=false; // The match is past twelve rounds.
    UPROPERTY(Replicated) bool bLastPush=false; // Time is out but the goal is still in progress.
    UPROPERTY(Replicated) FVector_NetQuantize SiteAt[2];
    /** The level needs these before anyone sees them, so clients know them early. The HUD doesn't say so. */
    UPROPERTY(ReplicatedUsing=OnRep_Layout) uint8 Layout[2]={OperatorContracts::None,OperatorContracts::None};
    UPROPERTY(Replicated) uint8 Capture[2];     // Percent.
    UPROPERTY(Replicated) uint8 Taking[2];      // 0 idle, 1 filling, 2 contested, 3 draining.
    UPROPERTY(Replicated) double FuseEnds=0;     // Server time the bomb goes off, 0 without one.
    UPROPERTY(Replicated) int8 FuseSite=-1;
    // Only public after a Double Cross plant. No player identity or position.
    UPROPERTY(Replicated) int8 RelaySite=-1;
    UPROPERTY(Replicated) double RelayEnds=0;
    // False Flag publishes equal-looking alarms. Neither reveals which one wins.
    UPROPERTY(Replicated) double SignalUntil[2]={0,0};
    UPROPERTY(Replicated) bool bDecoyGone=false;   // Announced to everyone, so whatever is left is real.
    int32 Alarms() const{return (SignalUntil[0]>0)+(SignalUntil[1]>0);}
    UPROPERTY(Replicated) FVector_NetQuantize Exit;
    UPROPERTY(Replicated) int8 Loose=-1;        // Which trophy is off its plinth.
    UPROPERTY(Replicated) FVector_NetQuantize Tracked; // Where that trophy was at its last ping.
    UPROPERTY(Replicated) int8 Winner=-1;       // Of the last round, or the match once finished.
    UPROPERTY(Replicated) FString Reason;
    /** How a round was won, for the scoreboard. */
    enum EWay : uint8 {Wiped,Bombed,Stolen,Held,Defused_,Clock};
    UPROPERTY(Replicated) TArray<uint8> History;   // Winner in bit 0, reason in 1-3, site plus one in 4-5.
    UPROPERTY(Replicated) uint8 LossRow[2]={0,0};  // Losses in a row, three at most.
    UPROPERTY(Replicated) float BlackAt=0;      // Server time the lights go out, 0 without a blackout.
    UPROPERTY(Replicated) int8 BlackBy=-1;
    /** How dark it is, 0 to 1. */
    float Dark() const;
    AOperatorState(){PrimaryActorTick.bCanEverTick=true;}
    virtual void Tick(float Dt) override;
    TArray<FOperatorKill> Feed;
    UPROPERTY() TObjectPtr<AOperatorSite> Built[2];
private:
    UPROPERTY(Transient) TObjectPtr<AActor> TowerBackdrop;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> TowerLooks;
    struct FLamp{TWeakObjectPtr<USceneComponent> Light;float Full,Low;};
    TArray<FLamp> Lamps;
    float ShownDark=0;
public:

    float Left() const{return FMath::Max(0.f,EndsAt-float(GetServerWorldTimeSeconds()));}
    void SetLayout(int32 A,int32 B){Layout[0]=uint8(A);Layout[1]=uint8(B);OnRep_Layout();}
    void Sound(ESound What,const FVector& At) const;
    UFUNCTION(NetMulticast,Reliable) void MulticastKill(const FString& By,const FString& Down,int8 ByTeam,bool bHead,uint8 With);
    UFUNCTION(NetMulticast,Reliable) void MulticastSound(uint8 What,FVector_NetQuantize At);
    UFUNCTION() void OnRep_Layout();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

/** What one team knows and has. Sent only to that team's players. */
USTRUCT()
struct FOperatorPlan {
    GENERATED_BODY()
    UPROPERTY() uint8 Offers[4]={255,255,255,255};  // One per contract person. 255 while they recover.
    UPROPERTY() TObjectPtr<AOperatorItem> DecoyDevice=nullptr; // Only in the attacking owner's plan.
    UPROPERTY() uint8 Votes[4]={0,0,0,0};
    UPROPERTY() uint8 Mine=255;                     // This player's vote.
    UPROPERTY() uint8 Job=255;                      // The team's contract, once voted.
    UPROPERTY() uint8 Seen=255;                     // The other team's contract, once known.
    UPROPERTY() uint8 SeenSites=0;                  // Bit per site whose layout is known.
    // Sent only to the owning player through Plan. Zero clears an advisory call.
    UPROPERTY() bool bBuyGuide=false;
    UPROPERTY() uint8 BuyCall=0;
    UPROPERTY() uint8 BuyCounts[4]={0,0,0,0};
    UPROPERTY() int32 RequestId=0;
    UPROPERTY() FString RequestText;
    UPROPERTY() uint8 Bought=0;                     // Bit per service.
    UPROPERTY() bool bJammed=false;
    UPROPERTY() uint8 Fooled=0;                     // Bit per site: a terminal lied, and described the other one.
    UPROPERTY() uint8 Deal=0;                       // The perk: 0 not taken, 1 paid, 2 on credit.
    UPROPERTY() bool bCredit=false;                 // Credit is on offer this round.
    UPROPERTY() int32 Collected=0;                  // What the credit cost, once the round is over.
    UPROPERTY() int32 Bank=0;                       // Below zero when the team owes.
    UPROPERTY() int32 Wallet=0;                     // This player's share, while buying.
    UPROPERTY() TArray<int32> Purse;                // Everyone's, by seat. -1 for no such seat.
    UPROPERTY() uint8 Banned=255;                   // A gun this team can't buy this round.
    UPROPERTY() uint8 BanOffer=255;                 // The gun an embargo would take from the others.
    UPROPERTY() TObjectPtr<AOperatorCharacter> Vip;
    UPROPERTY() TArray<FVector_NetQuantize> Spotted;    // Where the other team stood at SpottedAt.
    UPROPERTY() float SpottedAt=-100;
    UPROPERTY() uint8 Org=255;                      // The Org Contract, 255 for none.
    UPROPERTY() uint8 Kit=0;                        // Sixth Man: light, medium, full.
    UPROPERTY() uint8 OrgState=0;                   // 0 waiting, 1 on its way at OrgAt, 2 spent.
    UPROPERTY() float OrgAt=0;
    UPROPERTY() uint8 Swept[2]={0,0};               // How many of them were at each site at SweptAt.
    UPROPERTY() float SweptAt=-100;
    UPROPERTY() uint8 Clauses[2]={0,0};             // The two on offer.
    UPROPERTY() uint8 Clause=0;                     // Which of them was chosen.
    UPROPERTY() uint8 ClauseState=0;                // 0 not started, 1 running, 2 done, 3 missed.
    UPROPERTY() uint8 ClauseHave=0;
    UPROPERTY() float ClauseFrom=0;                 // Server times, 0 for no limit.
    UPROPERTY() float ClauseTo=0;
};
UCLASS()
class CONTRACTLAB_API AOperatorPlayer : public APlayerState {
    GENERATED_BODY()
public:
    // -1 is a neutral Watch viewer, -2 is waiting, with no planning rights.
    UPROPERTY(Replicated) int8 Team=-1;
    UPROPERTY(Replicated) int8 PendingTeam=-1;
    UPROPERTY(Replicated) FOperatorTransfer Transfer;
    OperatorTower::Claim TowerClaim;
    bool MayWatch(int32 SeenTeam) const;
    UPROPERTY(Replicated) int32 Kills=0;
    UPROPERTY(Replicated) int32 Deaths=0;
    UPROPERTY(Replicated) int32 Assists=0;
    UPROPERTY(Replicated) int32 HeadKills=0;
    UPROPERTY(Replicated) int32 Damage=0;
    UPROPERTY(Replicated) FOperatorPlan Plan;
    /** Short news for this player only, such as intel or money. */
    UFUNCTION(Client,Reliable) void ClientNote(const FString& Text);
    UPROPERTY(Replicated) bool bReady=false;
    // Server only. What they own: the main gun and the pistol. Lost on death.
    uint8 Own[2]={255,255},Before[2]={255,255};
    uint8 Nade[4]={0,0,0,0};
    // Owner-only receipts. Pool swaps clear the receipt for that slot.
    UPROPERTY(Replicated) bool bKitNew=false;
    UPROPERTY(Replicated) uint8 NadeNew[4]={0,0,0,0};
    UPROPERTY(Replicated) int32 Paid[2]={0,0};
    FString Note;
    float NoteAt=-100;
    /** How this player went down, for the card that says so. Left is the other one's health, Dealt and Took what passed between the two. */
    struct FEnd{FString By;int8 Team=-1;uint8 With=255;bool bHead=false;int32 Left=0,Dealt=0,Took=0;double At=-100;};
    FEnd End;
    UFUNCTION(Client,Reliable) void ClientDown(const FString& By,int8 ByTeam,uint8 With,bool bHead,int32 Left,int32 Dealt,int32 Took);
    /** Someone talking to the team: a teammate calling out what they see, or the contract person. */
    struct FLine{FString Who,Text;double At=0;bool bBoss=false;};
    TArray<FLine> Radio;
    UFUNCTION(Client,Unreliable) void ClientRadio(const FString& Who,const FString& Text,bool bBoss);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
/**
 * Defenders hire someone to build the sites, attackers hire someone for a goal. One life a round,
 * sides swap after six, first to seven.
 * URL options: ?Size=1..5 players a side, ?Bots=1..3 difficulty, ?Time=seconds a round, ?Plan=seconds
 * to choose. Empty places are filled by bots.
 *
 * Maps need PlayerStarts tagged Attack and Defend, TargetPoints tagged Site_A and Site_B, Exit_Base and
 * Exit_Mid, several Stash_A and Stash_B and Drop, and for bots Post, Attack or Defend, Lane_0..2 and Depth_0..1.
 */
UCLASS()
class CONTRACTLAB_API AOperatorMatch : public AGameModeBase {
    GENERATED_BODY()
public:
    /** The closest gun on the ground this one could take. */
    AOperatorItem* GunFor(const AOperatorCharacter* C) const;
    AOperatorMatch();
    virtual void InitGame(const FString& Map,const FString& Options,FString& Error) override;
    virtual void StartPlay() override;
    virtual void ChangeName(AController* Who,const FString& To,bool bLater) override;
    virtual void Tick(float Dt) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;

    FOperatorGrid Grid;
    void OnDown(AOperatorCharacter* Who,AController* By,bool bHead);
    /** Before OnDown, with what actually came off their health. */
    void OnHurt(AOperatorCharacter* Who,AController* By,float Amount);
    void OnContact(){if(FirstContact<0)FirstContact=LiveFor();}
    void DropKey(AOperatorCharacter* Who);
    void UseChanged(AOperatorCharacter* Who);
    /** Hands out everything that is done by now, in the order it was finished. Call it before anything that would interrupt work. */
    void SettleWork();
    void Respond(AOperatorPlayer* Who,int32 Id);
    void Depart(AController* Leaving);
    /** Puts down everything they carry, and settles who the VIP is if it was them. For whoever falls or leaves. */
    void LetGo(AOperatorCharacter* Who);
    virtual void Logout(AController* Exiting) override;
    bool PutInPool(AOperatorPlayer* Who);
    bool TakeFromPool(AOperatorPlayer* Who,AOperatorItem* Gun);
    void OnNoise(const AOperatorCharacter* Who,float Radius);
    void Vote(AOperatorPlayer* Who,int32 Broker);
    void Buy(AOperatorPlayer* Who,int32 Service);
    /** A gun or armour, from the player's share. Again to undo. */
    bool Purchase(AOperatorPlayer* Who,uint8 Item);
    void GiveMoney(AOperatorPlayer* Who,int32 Seat);
    void SetBuyCall(AOperatorPlayer* Who,uint8 Choice,int32 ForRound);
    void Ready(AOperatorPlayer* Who);
    /** Takes the contract person's perk, paid now or on credit. */
    bool TakePerk(AOperatorPlayer* Who,bool bLater);
    /** Books an Org Contract, swaps it for another or cancels it. */
    bool TakeOrg(AOperatorPlayer* Who,int32 What,int32 Kit);
    bool FireOrg(int32 Team);
    void PickClause(AOperatorPlayer* Who,int32 I);
    bool IsDark() const;
    /** For check scripts. */
    void EdgeCheck();
    void ShopCheck();
    void GuideCheck();
    void WeaponCheck();
    void Rig(int32 Team,int32 Org,int32 Kit){Orgs[Team]={uint8(Org),uint8(Kit),0,0};ShowOrg(Team);}
    float Drag() const{return HasPerk(1,OperatorContracts::Reinforced)?1.35f:1;}   // How much longer the attackers' work takes: bots buy that perk now and then.
    void Grant(int32 Team,int32 Money){Bank[Team]=Money;ShowMoney();}
    static int32 PriceFor(const AOperatorCharacter* C,uint8 Item);
    bool bTowerCover=false;
    bool Extracting() const{return State()&&State()->Phase==EOperatorPhase::Extract;}
    bool CanFight() const{return IsLive()||Extracting();}
    void ResolveSeals();
    void LiftAction(AOperatorCharacter* C,int32 Sequence,int32 Pad);
    bool IsLive() const{return State()&&State()->Phase==EOperatorPhase::Live;}
    FString Accused;                            // A name for the kill feed when no operator did it.
    void OnSentryDown(const AOperatorCharacter* By);
    AOperatorSentry* TheSentry() const{return Turret;}
    /** A bot tells its team what it has just seen. Not too often. */
    void Callout(const AOperatorBot* Bot,const FVector& Where);
    /** Tells the team where a grenade is going to land, whoever throws it. */
    void Warn(const AOperatorCharacter* Who,uint8 Kind,const FVector& Aim,bool bShort);
    /** What the defenders have told each other: attackers seen near a site in the last few seconds. */
    void Report(AOperatorCharacter* Seen);
    bool Pressed(int32 I) const;
    /** Sites more than 45 m from each other, as on the larger maps. */
    bool FarApart() const{return FVector::Dist2D(Sites[0],Sites[1])>4500;}
    uint8 Blame=255;                            // What is doing damage, when it isn't the gun in hand.
    int32 Thrown[4]={0,0,0,0};
    /** Sound is masked around here at the moment. */
    bool IsLoud(const FVector& At) const;

    // For bots.
    bool Post(bool bAttack,int32 Lane,int32 Depth,FTransform& Out) const;
    FVector Site(int32 I) const{return Sites[I&1]+FVector(0,0,Layout(I).Height);}
    const FOperatorLayout& Layout(int32 I) const;
    float Radius(int32 I) const{return Layout(I).Radius;}
    FVector RingSpot(int32 I) const;
    /** With the VIP down, only eliminating the defenders wins. */
    /** The VIP is gone and no other goal is left. */
    bool Hunting() const{return bVipDown&&NeedsVip(0)&&NeedsVip(1);}
    bool NeedsVip(int32 I) const{return (Goal(I).Flags&OperatorHold::Vip)&&!(Goal(I).Work==EOperatorWork::Carry&&State()->Loose==I);}   // Once lifted, anyone may carry it.
    bool IsVipDown() const{return bVipDown;}
    AOperatorCharacter* TheVip() const{return Vip.Get();}
    FVector HuntSpot() const;
    FVector AttackUtility(int32 SiteIndex) const;
    // Two attackers take the far ring. In a short team stay together.
    bool SplitPush() const{return Size>=4&&(Goal(0).Flags&OperatorHold::Linked);}
    int32 GoalSite(int32 Seat=-1) const{return Seat>=0&&Seat<Size&&Seat>=Size-2&&SplitPush()?1-Target:Target;}
    /** Attackers take ground first, then move onto the site together. */
    bool Going() const{return LiveFor()>=GoAt;}
    /** The last seconds before that, when they close up and throw their smokes. */
    bool Gathering() const{return !Going()&&LiveFor()>=GoAt-12;}
    float UntilGo() const{return GoAt-LiveFor();}
    /** Early enough to look around without hurry. */
    bool Probing() const{return GoAt>15&&LiveFor()<GoAt-12;}
    bool MayGo(const AOperatorCharacter* C) const;
    /** Site where something is happening that everyone can tell, or -1. */
    int32 Alarm(bool bAttack) const;
    /** 1 while there is time to be patient, 0 when the clock is nearly out. */
    float Rush() const{return FMath::Clamp((RoundTime-LiveFor()-20)/25,0.f,1.f);}
    /** A particular errand for this bot, such as carrying the trophy. */
    bool Errand(const AOperatorBot* Bot,FVector& Where,bool& bUse) const;
    bool IsQuiet(int32 Site) const;
    static FVector Feet(const AOperatorCharacter* C);
private:
    void SetupTower();
    void AdvanceTowerView();
    bool bFloorViews=false,bSwapDistricts=false;
    int32 PreviewFloor=0;
    bool BeginExtraction(bool bFinished,int32 Living);
    void TickExtraction();
    void FinishExtraction();
    void SavePassenger(AOperatorCharacter* C,AOperatorPlayer* PS,int32 Pad);
    bool RestoreTransfer(AOperatorCharacter* C,AOperatorPlayer* PS,bool bFresh);
    void TraceExit(const TCHAR* Event,const AOperatorCharacter* C,const AOperatorPlayer* PS) const;
    double SampledAt[OperatorTower::PadCount]={};
    TSet<TWeakObjectPtr<AOperatorCharacter>> Boarding[OperatorTower::PadCount];
    double NextTowerEvent=0;
    bool bWatch=false,bLobby=false;   // ?Watch=1: bots take every seat and people look on.
    int32 Size=5,Level=2,SimRounds=0,ForceJob=-1,ForceSetup=-1;
    float PlanTime=16,LockTime=4,BriefTime=0,RoundTime=115,OverTime=6;
    bool bSimOldClock=false,bSimFlagLanes=false;
    bool bSimQuick=false,bSimGroup=false;
    bool bTraceRetreat=false,bSimRetreat=false,bRetreatChecked=false;
    TMap<int32,FVector> RetreatGoals;
    void CheckRetreat();
    float PlannedGo=0;
    float LiveAt=0,GoAt=0,FirstContact=-1,NextTick=0;
    bool bReady=false;
    UPROPERTY() TArray<TObjectPtr<AOperatorBot>> Bots;
    UPROPERTY() TObjectPtr<AOperatorItem> Trophies[2];
    UPROPERTY() TObjectPtr<AOperatorItem> Bomb;
    UPROPERTY() TObjectPtr<AOperatorItem> Decoy;
    OperatorFalseFlag::Round Signals;
    double RealFuse() const;
    void UpdateRelay();
    const AOperatorCharacter* RelayBot() const;
    void PublishSignals();
    void DeviceLog(const TCHAR* What,const AOperatorItem* Device) const;
    void ClearDecoy();
    void AssignDevices(TArray<AOperatorCharacter*> Team);
    bool DeviceErrand(const AOperatorCharacter* C,FVector& Where,bool& bUse) const;
    UPROPERTY() TArray<TObjectPtr<AOperatorItem>> Caches;   // Stash A, stash B, drop.
    UPROPERTY() TObjectPtr<AOperatorItem> Boxes[6];         // Three a site. Fuse boxes, always there, so that seeing them gives nothing away.
    UPROPERTY() TObjectPtr<AOperatorSentry> Turret;
    UPROPERTY() TArray<TObjectPtr<AOperatorItem>> Guns;      // Left on the ground.
    UPROPERTY() TArray<TObjectPtr<AOperatorItem>> Kits;      // The same, for kits.
    TArray<FTransform> Starts[2],Posts[2][3][2];
    TArray<FVector> StashSpots[2],DropSpots;
    FVector Sites[2],Exits[2];
    FBox Area=FBox(ForceInit);
    int32 BotName=0;

    // This round's contracts. Side 0 attacks, 1 defends.
    uint8 Offer[2][4];int32 Rested[2][4];uint8 Job[2]={0,0};int32 Target=0;
    struct FSpendRequest {
        TWeakObjectPtr<AOperatorPlayer> Owner;
        int32 Key=-1,Id=0;
        double Expires=0;
        FString Quote;
    };
    FSpendRequest Requests[2];
    int32 NextRequest=0,Approving=0;
    bool Authorize(AOperatorPlayer* Who,int32 Key,const FString& Label,int32 Cost);
    void ClearRequest(int32 Team);
    int32 ShopShare[2]={};
    bool bBudgetTrial=false,bRestedLast[2]={};
    bool TryBotBudget(int32 Team);
    // Optional rows for economy studies, with -OperatorEconomy on the server. Only reads the match. See OperatorEconomyLog.cpp.
    struct FEconomy{int32 Start[2]={},Open[2]={},Purse[2][5]={},Spent[2][5][3]={},Held[2]={},Clause[2]={},Pay[2]={},Owed[2]={},Before[2]={};float FirstDown[2]={-1,-1},FirstSite=-1;};
    FEconomy Economy;bool bEconomy=false;
    FString GearOf(const AOperatorPlayer* Who) const;
    void EconomyStart();
    void EconomyOpen();
    void EconomySpend(int32 Team,int32 Seat,uint8 Item,int32 Cost);
    void EconomyClose() const;
    void EconomyTick();
    void EconomyEnd(bool bOver) const;
    int32 Bank[2],Losses[2],Purse[2][5]={};     // By team, then seat.
    uint8 Banned[2]={255,255},BanOffer[2]={255,255};
    int32 Sold[24]={},GunKills[24]={};
    uint8 Deal[2]={0,0};                        // By team. See FOperatorPlan::Deal.
    bool bBotsShop[2]={false,false},bDoubled=false;
    float BotsShopAt=0,MarkAt=0;
    TMap<TWeakObjectPtr<AOperatorCharacter>,float> Marked;   // Attackers a perk is showing to the defenders.
    int32 PerkUse[8][4]={};                     // For the report: taken, won, on credit, credit won.
    bool HasPerk(int32 Side,int32 Person) const;
    // What the contract people bring along. See FOperatorGift.
    bool HasGift(int32 Side,int32 Person) const{return OperatorContracts::Extras()&&OperatorContracts::Person(Job[Side])==Person;}
    void GiveGifts();
    bool bTrap[2]={false,false};
    float SpotAt=0,CallAt[2]={0,0},SamePlace[2]={0,0},WarnAt[2]={0,0};
    FString LastPlace[2];
    double HuntFinished=0;
    int32 HuntSite=-1;
    static constexpr float OnSite=720;          // How far from the middle still counts as being on a site.
    bool bPatched[2]={false,false};             // A defender's kit has already spared the team one.
    float SeekAt=0,LostAt[2]={-99,-99};
    TMap<TWeakObjectPtr<AOperatorCharacter>,TPair<int32,float>> Sighted;
    int32 Fell[2]={0,0},SentryKills=0;          // Defenders down on each site, for a hit list.
    bool PlaceBoxes();
    int32 CutAt(int32 Site) const;
    FString PlaceName(const FVector& At) const;
    void Say(int32 Team,const FString& Who,const FString& Text,bool bBoss=false) const;
    void BossSays(int32 Team,const TCHAR* Text) const;
    // Org Contracts and Timed Clauses, by team. See OperatorOrg.cpp.
    struct FOrg{uint8 What=255,Kit=0,State=0;float At=0;};
    struct FBet{uint8 Offer[2]={0,3},Pick=0,State=0,Have=0;float From=0,To=0;TArray<float> Kills;};
    FOrg Orgs[2];FBet Bets[2];
    TWeakObjectPtr<AController> Returning[2];
    int32 OrgUse[3][3]={},BetUse[2][8][2]={};   // For the report: taken, won, used. Taken, done.
    void OfferOrgs();
    void LockOrgs(int32 Team,bool bHuman);
    void ShowOrg(int32 Team);
    void ShowBet(int32 Team);
    void TickOrgs();
    void Fallen(AOperatorCharacter* Who);
    void Deploy(int32 Team);
    const FOperatorClause& Clause(int32 Team) const;
    void StartBets();
    void TickBets();
    void EndBets(int32 Winner);
    void SettleBet(int32 Team,bool bWon);
    void Feat(int32 Team,EOperatorFeat What);
    void BetOnKill(int32 By,int32 Down,bool bHead);
    bool HasCredit(int32 Team) const;
    bool Settle(int32 Team,bool bLater);
    void SendBotsShopping(int32 Team);
    void OpenShop();
    void RefreshBuyCalls(int32 Team);
    void ShowMoney();
    void BotShop(AOperatorBot* Bot);
    void Equip(const AOperatorPlayer* Who,AOperatorCharacter* C) const;
    float Capture[2]={0,0},NoiseAt=-10,PingAt=0,BlastAt=0,DropAt=0,PushUntil=0,LoudUntil[2]={0,0};
    bool bVipDown=false,bIntel=false,bRacket[2]={false,false};
    TWeakObjectPtr<AOperatorCharacter> Vip;
    struct FHands {
        EOperatorUse What=EOperatorUse::None;
        TWeakObjectPtr<AOperatorItem> Target;
        double Since=0;
        float Duration=0;
    };
    TMap<TWeakObjectPtr<AOperatorCharacter>,FHands> Hands;
    bool bSettling=false;
    TMap<TWeakObjectPtr<AOperatorCharacter>,TMap<TWeakObjectPtr<AController>,float>> Hits;   // Who hurt whom this round, for assists.
    // For the simulation report.
    int32 AttackWins=0,Takeovers=0,Opened=0,Denied=0,Picked=0;
    TArray<float> Lengths,Contacts;

    AOperatorState* State() const;
    const FOperatorGoal& Goal(int32 Site) const{return OperatorContracts::GoalAt(0,Job[0],Site);}
    bool Wants(EOperatorWork Work) const{return Goal(0).Work==Work||Goal(1).Work==Work;}
    bool WantsVip() const{return (Goal(0).Flags|Goal(1).Flags)&OperatorHold::Vip;}
    float LiveFor() const;
    void SetPhase(EOperatorPhase To,float For);
    void FillTeams();
    void NewMatch();
    void StartRound();
    void MakeOffers();
    void Lock();
    void GoLive();
    void EndRound(int32 Winner,const FString& Why,AOperatorState::EWay Way,int32 AtSite=-1);
    void Alive(int32 (&Count)[2]) const;
    void TickGoal(float Step);
    void TickHands();
    /** Walking over a kit picks it up, whoever dropped it. */
    void TickKits();
    void TickSides();
    void Use(AOperatorCharacter* C,EOperatorUse What,AOperatorItem* TargetItem,double Finish);
    /** Puts a gun someone holds on the ground, with the rounds left in it. */
    static constexpr int32 PoolLimit=16;   // Guns on the ground at once.
    AOperatorItem* Leave(AOperatorCharacter* Who,int32 Slot,const FVector& Where);
    bool Reachable(const AOperatorCharacter* C,const FVector& At) const;
    EOperatorUse CanUse(const AOperatorCharacter* C,AOperatorItem** OutItem=nullptr) const;
    float UseTime(EOperatorUse What,int32 Near,bool bKit) const;
    int32 SideOf(int32 Team) const;
    /** Attackers may change their minds. Bots do it on what their team has learned. */
    uint8 ServicesBought[2]={};
    bool Revealed[2]={};
    int32 ReportedSite[2]={-1,-1};
    bool HasRadar(int32 Team) const;
    void Rethink(int32 Weak);
    void Reveal(int32 ToSide);
    /** Every person in a team. Bots aren't included. */
    template<class T> void EachPlayer(T&& Do) const{
        for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PS=It->Get()?It->Get()->template GetPlayerState<AOperatorPlayer>():nullptr;PS&&PS->Team>=0)Do(*PS);
    }
    void Tell(int32 Team,const FString& Text) const;
    void Blast(const FVector& At,float Loud);
    void Report();
};
