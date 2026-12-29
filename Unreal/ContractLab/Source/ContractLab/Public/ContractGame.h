#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "ContractMatchRules.h"
#include "ContractBreach.h"
#include "ContractFeedback.h"
#include "ContractGame.generated.h"
class AContractCharacter;
class AContractBot;
class AContractSite;
class APointLight;
class ACameraActor;
class SWidget;
class SEditableTextBox;
struct FContractFeedItem { FString By,Target; int32 Team; uint8 Weapon; bool Head; double At; };
UENUM(BlueprintType)
enum class EContractPhase : uint8 { Practice, Waiting, Prep, Live, Settlement, MatchOver };
UCLASS()
class CONTRACTLAB_API AContractState : public AGameStateBase {
    GENERATED_BODY()
public:
    UPROPERTY(ReplicatedUsing=OnRep_Phase,BlueprintReadOnly) EContractPhase Phase=EContractPhase::Practice;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Seconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 BlueScore=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 OrangeScore=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 BlueAlive=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 OrangeAlive=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Result=-1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Round=1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 AttackTeam=0;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bRifleDuel=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bTakeover=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bOvertime=false;
    UPROPERTY(Replicated) bool bBreach=false;
    UPROPERTY(Replicated) int32 ArmedSite=-1;
    UPROPERTY(Replicated) float Deadline=0;
    UFUNCTION(NetMulticast,Reliable) void MulticastDevice(int32 Site,uint8 EventType);
    UFUNCTION(NetMulticast,Reliable) void MulticastElimination(const FString& Killer,const FString& Victim,int32 Crew,uint8 Weapon,bool Headshot);
    TArray<FContractFeedItem> Feed;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ProgressA=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 ProgressB=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 StatusA=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 StatusB=0;
    UPROPERTY(Replicated,BlueprintReadOnly) FVector SiteA=FVector::ZeroVector;
    UPROPERTY(Replicated,BlueprintReadOnly) FVector SiteB=FVector::ZeroVector;
    UPROPERTY(Replicated,BlueprintReadOnly) FString Notice;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 NoticeSeconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly) FString ResultReason;
    UPROPERTY(ReplicatedUsing=OnRep_Blackout) int32 BlackoutSeconds=0;
    void SetBlackout(int32 Seconds);
    UFUNCTION() void OnRep_Blackout();
    UFUNCTION() void OnRep_Phase();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
    TMap<TWeakObjectPtr<APointLight>,float> OriginalLights;
};
UCLASS()
class CONTRACTLAB_API AContractPlayerState : public APlayerState {
    GENERATED_BODY()
public:
    UPROPERTY(Replicated,BlueprintReadOnly) bool bLobbyReady=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bWantsSwap=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bRoomHost=false;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Team=0;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 PreferredWeapon=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Kills=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Deaths=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Bank=0;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 Org=0;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bOrgUsed=false;
    UPROPERTY(Replicated,BlueprintReadOnly) bool bCaptain=false;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 TeamSize=1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 IntelA=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 IntelB=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 IntelSeconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 LastAward=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
UCLASS()
class CONTRACTLAB_API AContractController : public APlayerController {
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void ReturnToMenu();
    ContractFeedback::DamageHistory Incoming;
    UFUNCTION(Client,Reliable) void ClientImpact(uint8 Bearing,uint8 Loss,uint8 HpLeft,uint8 Absorbed,uint8 Flags);
    UPROPERTY() TObjectPtr<class USoundBase> HurtSound;
    UPROPERTY() TObjectPtr<class USoundBase> ShellSound;
    float ExposureEV=-1.25f;
    void SoftenOldLight();
    void ApplyExposure(class UCameraComponent* Camera) const;
    void StepResolution(int32 Direction);
    float Sensitivity=.18f,Fov=103.f,Volume=1.f,CrosshairSize=8.f,CrosshairGap=5.f;
    bool bInvertY=false,bDynamicCrosshair=true,bSettingsOpen=false,bScoreboard=false;
    float FlashEnd=-1.f,FlashDuration=0.f,FlashStrength=0.f;
    FString Feedback;
    float FeedbackEnd=0.f;
    bool IsBuyCursor() const{return bBuyCursor;}
    virtual void RefreshCursorMode();
    void ToggleSettings();
    void ToggleFullscreen();
    void CycleFPSLimit();
    void ApplyRenderProfile();
    bool bFastRender=false,bFrameStats=false;
    double FrameSampleStart=0;
    uint64 FrameSampleIndex=0;
    FString FrameReadout;
    void AdjustSetting(FName Name);
    void SaveSettings();
    void SelectOrgNone();void SelectOrgMerc();void SelectOrgIntel();void SelectOrgBlackout();void ActivateOrg();
    void ScorePress(){bScoreboard=true;}void ScoreRelease(){bScoreboard=false;}
    void InteractPress();
    void InteractRelease();
    void SpectateNext();
    FString SpectatingName() const;
    AContractCharacter* SpectatingPawn() const;
    UFUNCTION(Client,Reliable) void ClientFeedback(const FString& Text);
    UFUNCTION(Client,Reliable) void ClientFlash(float Strength,float Duration);
    void ToggleReady();
    void SwitchCrew();
    void StartPrivate();
    UFUNCTION(Server,Reliable) void ServerLobby(uint8 Action);
    UFUNCTION(Server,Reliable) void ServerOrg(uint8 Choice);
    UFUNCTION(Server,Reliable) void ServerActivateOrg();
private:
    UPROPERTY() TObjectPtr<ACameraActor> SpectatorCamera;
    TSharedPtr<SWidget> FrontEndWidget;
    TSharedPtr<SEditableTextBox> JoinAddress;
    FString MenuError;
    int32 MenuPage=0;   // 1 how to play, 2 credits, 3 older modes.
    int32 BotLevel=2;
    int32 MapPick=0;   // Customs, Cala or the first arena.
    bool bClassicControl=false;
    bool bBuyCursor=false;
    // Opt-in local validation. Inactive during normal games.
    FString ValidationDir;
    int32 ValidationStep=0;
    float ValidationNext=0.f;
    int32 ValidationAmmo=0,ValidationReserve=0;
    TWeakObjectPtr<class AContractTarget> ValidationTarget;
    FVector ValidationStart=FVector::ZeroVector;
    void TickValidation();
    int32 SmokeRound=-1,DuelStep=0;
    float SmokeNext=0.f;
    void ShowFrontEnd();
    void SetMenuScene();
    void RemoveFrontEnd();
    TWeakObjectPtr<AContractCharacter> Spectating;
};
UCLASS()
class CONTRACTLAB_API AContractGameMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AContractGameMode();
    virtual void BeginPlay() override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    void ReleaseDevice(AContractCharacter* User);
    void OnEliminated(AContractCharacter* Victim,AController* Killer);
    bool CanDamage(const AController* Attacker,const AController* Victim) const;
    bool IsPractice() const;
    bool BuyWeapon(AContractCharacter* P,uint8 Id);
    bool BuyArmour(AContractCharacter* P);
    bool BuyGrenade(AContractCharacter* P,uint8 Id);
    void LobbyAction(AContractController* PC,uint8 Action);
    void ChooseOrg(AContractController* PC,uint8 Id);
    void ActivateOrg(AContractController* PC);
private:
    FTimerHandle Clock,SiteClock;
    FTimerHandle MercTimer[2],ServiceTimer[2];
    TWeakObjectPtr<AController> PendingMerc[2];
    bool bPractice=true,bTakeover=false,bMatchStarted=false,bDuel=false;
    int32 Completed=0;
    ContractMatch::Ledger Budgets[2];
    ContractMatch::Site Progress[2];
    UPROPERTY() TArray<TObjectPtr<AContractSite>> Sites;
    void UpdateClock();void TickSites();
    void TickBreach(AContractState* State);
    ContractBreach::Hold DeviceHolds[2];
    TWeakObjectPtr<AContractCharacter> DeviceUsers[2];
    void ResetDevices();
    void ReturnToLobby();
    void StartMatch();void StartRound();void EndRound(int32 Winner,const FString& Reason);
    void CountAlive();void CountRoster(int32 (&Counts)[2]) const;
    void SyncTeams();void SetPlayersFrozen(bool bFrozen);
    void Notice(const FString& Text,int32 Duration=5);
    void DeployMerc(int32 Team);void ExecuteService(int32 Team,uint8 Id);
    void CancelServices();void EvaluateWipe();
    void InitPlayer(AController* PC,bool bPlanning);
    UPROPERTY() TArray<TObjectPtr<AContractBot>> Bots;
    void StartOffline();
    void ShopOffline();
    void Feedback(AController* C,const FString& Message) const;
};
