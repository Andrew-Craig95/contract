#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ContractHUD.generated.h"
UCLASS()
class CONTRACTLAB_API AContractHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
private:
    void DrawSettings(float W,float H);
    void DrawPrep(float W,float H);
    void DrawScoreboard(float W,float H);
    void DrawFlashOverlay(float W,float H);
    void Label(const FString& Value,float X,float Y,float Scale,FLinearColor Color=FLinearColor::White);
    void Rect(float X,float Y,float W,float H,FLinearColor Color);
};
