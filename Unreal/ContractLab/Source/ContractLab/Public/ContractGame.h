#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "ContractGame.generated.h"
class AContractCharacter;

UENUM(BlueprintType)
enum class EContractPhase : uint8 { Practice, Waiting, Prep, Live, Settlement };

UCLASS()
class CONTRACTLAB_API AContractState : public AGameStateBase {
    GENERATED_BODY()
public:
    UPROPERTY(Replicated,BlueprintReadOnly) EContractPhase Phase=EContractPhase::Practice;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Seconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 BlueScore=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 OrangeScore=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 BlueAlive=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 OrangeAlive=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Result=-1;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
UCLASS()
class CONTRACTLAB_API AContractPlayerState : public APlayerState {
    GENERATED_BODY()
public:
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Team=0;
    UPROPERTY(Replicated,BlueprintReadOnly) uint8 PreferredWeapon=2;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Kills=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Deaths=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
UCLASS()
class CONTRACTLAB_API AContractController : public APlayerController {
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    float Sensitivity=.18f,Fov=103.f,Volume=1.f,CrosshairSize=8.f,CrosshairGap=5.f;
    bool bInvertY=false,bDynamicCrosshair=true,bSettingsOpen=false;
    void ToggleSettings();
    void AdjustSetting(FName Name);
    void SaveSettings();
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
    void OnEliminated(AContractCharacter* Victim,AController* Killer);
    bool CanDamage(const AController* Attacker,const AController* Victim) const;
    bool IsPractice() const;
private:
    FTimerHandle Clock;
    bool bPractice=true;
    int32 NextTeam=0;
    void UpdateClock();
    void StartRound();
    void EndRound(int32 Winner);
    void CountAlive();
    void SetPlayersFrozen(bool bFrozen);
};
