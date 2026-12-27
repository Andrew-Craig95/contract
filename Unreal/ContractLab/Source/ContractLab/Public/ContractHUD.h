#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ContractHUD.generated.h"
class UTexture2D;
UCLASS()
class CONTRACTLAB_API AContractHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
private:
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> WeaponIcons;
    UPROPERTY() TObjectPtr<UTexture2D> MenuImage;
    TArray<FBox> RadarCover;
    void DrawCalaRadar(const class AContractCharacter* Local, const class AContractState* State);
    float LayoutScale=1.f;
    void Line(float X1,float Y1,float X2,float Y2,FLinearColor C,float Thickness=1.f);
    void Hit(float X,float Y,float W,float H,FName Name);
    void Icon(int32 Id,float X,float Y,float W,float H,FLinearColor Tint);
    void Panel(float X,float Y,float W,float H,FLinearColor Accent);
    void Right(const FString& Value,float X,float Y,float Scale,FLinearColor C);
    void Center(const FString& Value,float X,float Y,float Scale,FLinearColor C);
    void DrawIncoming(float W,float H);
    void DrawSettings(float W,float H);
    void DrawLobby(float W,float H);
    void DrawPrep(float W,float H);
    void DrawScoreboard(float W,float H);
    void DrawFlashOverlay(float W,float H);
    void Label(const FString& Value,float X,float Y,float Scale,FLinearColor Color=FLinearColor::White);
    void Rect(float X,float Y,float W,float H,FLinearColor Color);
};
