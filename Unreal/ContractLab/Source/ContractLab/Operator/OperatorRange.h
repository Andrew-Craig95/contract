#pragma once
#include "CoreMinimal.h"
#include "ContractGame.h"
#include "ContractHUD.h"
#include "GameFramework/GameModeBase.h"
#include "ContractStartTrial.h"
#include "ContractM4Trial.h"
#include "OperatorRange.generated.h"

class AOperatorCharacter;
class AOperatorState;
struct FOperatorPen;
struct FDamageEvent;

/** Reuses the existing settings menu, sensitivity, field of view and volume. */
UCLASS()
class CONTRACTLAB_API AOperatorController : public AContractController {
    GENERATED_BODY()
public:
    virtual void PawnLeavingGame() override;
    virtual void PlayerTick(float Dt) override;
    virtual void SetupInputComponent() override;
    bool bHelp=true;
    bool bGuide=false;   // The rules, opened again by hand.
    bool bCombat=false;  // The combat overlay, F6. Never in Shipping.
    UFUNCTION(Server,Reliable) void ServerVote(uint8 Broker);
    UFUNCTION(Server,Reliable) void ServerBuy(uint8 Service);
    UFUNCTION(Server,Reliable) void ServerShop(uint8 Item);
    UFUNCTION(Server,Reliable) void ServerGive(uint8 Seat);
    UFUNCTION(Server,Reliable) void ServerBuyCall(uint8 Choice,int32 ForRound);
    int32 BuyGuideKit=0; // Local comparison only, no shared money moves.
    UFUNCTION(Server,Reliable) void ServerPool(class AOperatorItem* Gun);
    TArray<TWeakObjectPtr<class AOperatorItem>> PoolShown;
    UFUNCTION(Server,Reliable) void ServerReady();
    UFUNCTION(Server,Reliable) void ServerRespond(int32 Id);
    void RespondPressed();
    UFUNCTION(Server,Reliable) void ServerPerk(bool bLater);
    UFUNCTION(Server,Reliable) void ServerBook(uint8 What,uint8 Kit);
    UFUNCTION(Server,Reliable) void ServerClause(uint8 I);
    UFUNCTION(Server,Reliable) void ServerFireOrg();
    /** Voting is open. The whole screen can be clicked, or used with keys. */
    bool IsPlanning() const;
    void PlanKey(int32 Zone);
    // The buy screen. Zones are what can be clicked, in pixels; the HUD fills them as it draws.
    bool bShopOpen=false;
    int32 ShopColumn=-1;
    TArray<TPair<FBox2D,int32>> ShopZones;
    int32 GuideGapForCheck=0; // Two-loss shortfall shown in a scripted credit preview.
    int32 HoverForCheck=-1;   // Scripted checks point at a card without moving anyone's mouse.
    int32 ClickForCheck=-1;   // And click it, for the length of one call.
    bool CanShop() const;
    /** Something on screen can be clicked. */
    bool WantsCursor() const;
private:
    bool bCouldShop=false;
    /** One place decides about the mouse. The older game's rules would hide it every frame. */
    virtual void RefreshCursorMode() override{}
    void ShopTick();
    void ShopKey(int32 N);
    void ShopClick();
    void ShopToggle(){ShopColumn=-1;bShopOpen=!bShopOpen&&CanShop();}
    /** A check script is playing. It must not move the real mouse. */
    bool IsScripted() const{return TourStep!=-1||!CheckFolder.IsEmpty();}
    void UsePressed();
    void DropPressed();
    void UseReleased();
    void ToggleShooter();
    /** After death, watch through a living teammate's eyes. */
    void Watch();
    void WatchNext();
    float DiedAt=-1;
    float TourAt=0;
    int32 TourStep=-1;
    void Tour();
    void Album();
    void OrgTour();
    void LootTour();
    void GiftTour();
    void KitTour();
    void RuleTour();
    void LookTour();
    void MoveTour();
    void HitTour();
    void TrialTour();
    void M4Tour();
    void GuestTour();
    void ShopTour();
    void GuideTour();
    void MidTour();
    void ResetRange();
    void ToggleHelp(){bHelp=!bHelp;bGuide=!bGuide;}
    void GoOn();
    // Scripted check, enabled with -OperatorCheck=<folder>. See Tools/CheckOperator.ps1.
    int32 CheckStep=-1,CheckPass=0,CheckFail=0;
    float CheckAt=0,CheckValue=0,CheckMark=0;
    bool Hopping=false;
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
    void DrawAim(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C);
    void DrawVitals(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C,bool bGear);
    void DrawScore(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawWorldMarks(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawRadar(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawFeed(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawRadio(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawMessages(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawBoard(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawPlanning(const FOperatorPen& Pen,AOperatorController* PC,const AOperatorState* GS);
    void DrawGuide(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawShop(const FOperatorPen& Pen,AOperatorController* PC,const AOperatorState* GS);
    void DrawContract(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawGoalMarks(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorState* GS);
    void DrawPrompt(const FOperatorPen& Pen,const AOperatorCharacter* C);
    void DrawCombat(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C);
    void PaintRings(const AOperatorController* PC,const AOperatorState* GS);
    // The radar is drawn from the level's own walls (actors tagged Plan), so it can't go out of date.
    TArray<TPair<FBox2D,bool>> Walls;
    FBox2D Plan=FBox2D(ForceInit);
    bool bPlanMade=false;
};
/** Practice level with living targets. Place TargetPoints tagged Dummy, plus Strafe, Crouch or Shooter. */
UCLASS()
class CONTRACTLAB_API AOperatorRange : public AGameModeBase {
    GENERATED_BODY()
public:
    AOperatorRange();
    virtual void StartPlay() override;
    virtual void Tick(float Dt) override;
#if !UE_BUILD_SHIPPING
    ContractStartTrial::Session StartTrial;
    ContractM4Trial::Session M4Trial;
    uint8 PreviousVest=0;
    bool bPreviousHelmet=false;
    void BeginM4Trial();
    void M4Key(AOperatorController* PC,ContractStartTrial::Action Action);
    void M4TargetGear();
    void DrawM4Trial(const FOperatorPen& Pen,const AOperatorCharacter* C) const;
    bool M4Hit(const AOperatorCharacter* Shooter,const FDamageEvent& Event,FName Bone);
    void TrialKey(AOperatorController* PC,ContractStartTrial::Action Action);
    void UpdateTrial(AOperatorController* PC);
    void DrawTrial(const FOperatorPen& Pen) const;
#endif
    bool bShooterActive=false;
    void ResetAll();
    AOperatorCharacter* Dummy(int32 I) const{return Dummies.IsValidIndex(I)?Dummies[I].Body.Get():nullptr;}
private:
    struct FDummy{TWeakObjectPtr<AOperatorCharacter> Body;FTransform Home;float Strafe=0,DownAt=-1,NextShot=0;bool bCrouch=false,bShooter=false;int32 Burst=0;};
    TArray<FDummy> Dummies;
    TMap<TWeakObjectPtr<AController>,float> Down;
};
