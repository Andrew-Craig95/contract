#pragma once
#include "CoreMinimal.h"
#include "ContractGame.h"
#include "ContractHUD.h"
#include "GameFramework/GameModeBase.h"
#include "OperatorRange.generated.h"

class AOperatorCharacter;

/** Reuses the existing settings menu, sensitivity, field of view and volume. */
UCLASS()
class CONTRACTLAB_API AOperatorController : public AContractController {
    GENERATED_BODY()
public:
    virtual void PlayerTick(float Dt) override;
    virtual void SetupInputComponent() override;
    bool bHelp=true;
private:
    void ToggleShooter();
    /** After death, watch through a living teammate's eyes. */
    void Watch();
    void WatchNext();
    float DiedAt=-1;
    float TourAt=0;
    int32 TourStep=-1;
    void Tour();
    void ResetRange();
    void ToggleHelp(){bHelp=!bHelp;}
    // Scripted check, enabled with -OperatorCheck=<folder>. See Tools/CheckOperator.ps1.
    int32 CheckStep=-1,CheckPass=0,CheckFail=0;
    float CheckAt=0,CheckValue=0,CheckMark=0;
    FString CheckFolder;
    void RunCheck(float Dt);
    void Expect(bool bOk,const FString& What);
    void Shoot(const TCHAR* Name);
};
UCLASS()
class CONTRACTLAB_API AOperatorHUD : public AContractHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    void DrawMatch(class AOperatorController* PC,const class AOperatorState* GS,const TFunctionRef<void(const FString&,float,float,float,FLinearColor,float)>& Text);
};
/** Practice level with living targets. Place TargetPoints tagged Dummy, plus Strafe, Crouch or Shooter. */
UCLASS()
class CONTRACTLAB_API AOperatorRange : public AGameModeBase {
    GENERATED_BODY()
public:
    AOperatorRange();
    virtual void StartPlay() override;
    virtual void Tick(float Dt) override;
    bool bShooterActive=false;
    void ResetAll();
    AOperatorCharacter* Dummy(int32 I) const{return Dummies.IsValidIndex(I)?Dummies[I].Body.Get():nullptr;}
private:
    struct FDummy{TWeakObjectPtr<AOperatorCharacter> Body;FTransform Home;float Strafe=0,DownAt=-1,NextShot=0;bool bCrouch=false,bShooter=false;int32 Burst=0;};
    TArray<FDummy> Dummies;
    TMap<TWeakObjectPtr<AController>,float> Down;
};
