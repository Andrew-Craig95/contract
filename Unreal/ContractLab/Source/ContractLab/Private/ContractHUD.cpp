#include "ContractHUD.h"
#include "ContractCharacter.h"
#include "ContractGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
void AContractHUD::Label(const FString& V,float X,float Y,float Scale,FLinearColor C){
    DrawText(V,C,X,Y,GEngine->GetSmallFont(),Scale,false);
}
void AContractHUD::Rect(float X,float Y,float W,float H,FLinearColor C){DrawRect(C,X,Y,W,H);}
void AContractHUD::DrawHUD(){
    Super::DrawHUD();if(!Canvas||!PlayerOwner)return;
    const float W=Canvas->ClipX,H=Canvas->ClipY,MX=W*.5f,MY=H*.5f;
    const FLinearColor Ink(.025f,.04f,.052f,.84f),Ice(.35f,.78f,.93f),Orange(1.f,.54f,.25f),Muted(.66f,.72f,.76f);
    auto* PC=Cast<AContractController>(PlayerOwner);
    Label(FString::Printf(TEXT("%.0f FPS   F10 SETTINGS"),1.f/FMath::Max(GetWorld()->GetDeltaSeconds(),.001f)),W-235,20,.95f,Muted);
    if(PC&&PC->bSettingsOpen){DrawSettings(W,H);return;}
    auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());
    auto* GS=GetWorld()->GetGameState<AContractState>();
    if(GS){
        FString Phase=TEXT("MOVEMENT LAB");
        switch(GS->Phase){
            case EContractPhase::Waiting:Phase=TEXT("WAITING FOR PLAYERS");break;
            case EContractPhase::Prep:Phase=TEXT("SELECT WEAPON  /  PREP");break;
            case EContractPhase::Live:Phase=TEXT("ELIMINATION");break;
            case EContractPhase::Settlement:Phase=GS->Result<0?TEXT("DRAW"):GS->Result==0?TEXT("BLUE WINS"):TEXT("ORANGE WINS");break;
            default:break;
        }
        Rect(MX-174,12,348,64,Ink);Rect(MX-174,12,348,2,Ice);
        Label(Phase,MX-150,20,1.05f,Muted);
        if(GS->Phase!=EContractPhase::Practice){
            Label(FString::Printf(TEXT("%d  [%d]"),GS->BlueScore,GS->BlueAlive),MX-150,43,1.35f,Ice);
            Label(FString::Printf(TEXT("%02d:%02d"),GS->Seconds/60,GS->Seconds%60),MX-25,43,1.35f);
            Label(FString::Printf(TEXT("[%d]  %d"),GS->OrangeAlive,GS->OrangeScore),MX+91,43,1.35f,Orange);
        }else Label(TEXT("1 / 2 / 3  LOADOUT     T  RESET"),MX-150,43,1.f);
    }
    if(!P){Label(TEXT("Waiting for the next round."),MX-100,MY,1.25f,Muted);return;}
    Rect(24,H-94,253,70,Ink);
    Label(FString::Printf(TEXT("%03d  HP"),FMath::CeilToInt(P->Health)),36,H-85,1.55f);
    Rect(36,H-49,228,5,Muted*.4f);
    Rect(36,H-49,228*P->Health/100.f,5,P->Team==0?Ice:Orange);
    Rect(W-270,H-94,246,70,Ink);
    Label(P->WeaponLabel().ToUpper(),W-256,H-85,1.0f,Muted);
    Label(FString::Printf(TEXT("%02d  /  %02d"),P->Ammo,P->Reserve),W-256,H-64,1.65f);
    if(P->bReloading) Label(TEXT("RELOADING"),MX-40,MY+44,1.f,Muted);
    if(!P->IsAlive()){Label(TEXT("ELIMINATED — NEXT ROUND"),MX-120,MY,1.4f,Orange);return;}
    const float Gap=(PC?PC->CrosshairGap:5.f)+((!PC||PC->bDynamicCrosshair)?FMath::Clamp(P->CurrentSpread()*4.5f,0.f,30.f):0.f);
    const float Size=PC?PC->CrosshairSize:8.f;
    const FLinearColor Cross=FLinearColor(.87f,.94f,.94f);
    Rect(MX-Gap-Size,MY-1,Size,2,Cross);Rect(MX+Gap,MY-1,Size,2,Cross);
    Rect(MX-1,MY-Gap-Size,2,Size,Cross);Rect(MX-1,MY+Gap,2,Size,Cross);Rect(MX-1,MY-1,2,2,Cross);
    if(GetWorld()->GetTimeSeconds()-P->LastDamageFeedback<.15f){
        DrawLine(MX-10,MY-10,MX-4,MY-4,Ice,2);DrawLine(MX+10,MY-10,MX+4,MY-4,Ice,2);
        DrawLine(MX-10,MY+10,MX-4,MY+4,Ice,2);DrawLine(MX+10,MY+10,MX+4,MY+4,Ice,2);
    }
    Rect(24,18,244,72,Ink);
    Label(FString::Printf(TEXT("SPEED  %.1f m/s"),P->GetVelocity().Size2D()/100.f),36,26,1.25f,Ice);
    Label(FString::Printf(TEXT("PEAK %.1f   JUMPS %d"),P->PeakSpeed/100.f,P->HopCount),36,49,1.f,Muted);
    Label(FString::Printf(TEXT("HITS %d"),P->ConfirmedHits),36,67,.95f,Muted);
    if(P->bFrozen)Label(TEXT("Round starting — select 1 / 2 / 3"),MX-135,MY+55,1.f,Muted);
}

void AContractHUD::NotifyHitBoxClick(FName Name){
    Super::NotifyHitBoxClick(Name);if(auto* PC=Cast<AContractController>(PlayerOwner))PC->AdjustSetting(Name);
}
void AContractHUD::DrawSettings(float W,float H){
    auto* PC=Cast<AContractController>(PlayerOwner);if(!PC)return;
    const FLinearColor Bg(.026f,.041f,.05f,.98f),Edge(.12f,.21f,.24f,1),Ice(.43f,.83f,.94f,1),Muted(.70f,.77f,.79f,1);
    Rect(0,0,W,H,FLinearColor(0,0,0,.58f));
    const float S=FMath::Min(1.f,FMath::Min(W/610.f,H/500.f));
    const float X=(W-580*S)/2,Y=(H-462*S)/2;
    auto R=[&](float A,float B,float C,float D,FLinearColor Color){Rect(X+A*S,Y+B*S,C*S,D*S,Color);};
    auto T=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Label(V,X+A*S,Y+B*S,Scale*S,Color);};
    auto Button=[&](const TCHAR* Name,const FString& Value,float A,float B,float Width){
        R(A,B,Width,32,Edge);T(Value,A+10,B+7,1.05f,Ice);
        AddHitBox(FVector2D(X+A*S,Y+B*S),FVector2D(Width*S,32*S),FName(Name),true);
    };
    R(0,0,580,462,Bg);R(0,0,580,3,Ice);T(TEXT("CONTRACT / SETTINGS"),24,19,1.55f,Ice);
    T(TEXT("Changes apply immediately and save locally. F10 to return."),24,49,.92f,Muted);
    struct Row{const TCHAR* Label;FString Value;const TCHAR* Less;const TCHAR* More;};
    const Row Rows[]={
        {TEXT("Mouse sensitivity"),FString::Printf(TEXT("%.2f"),PC->Sensitivity),TEXT("SensLess"),TEXT("SensMore")},
        {TEXT("Horizontal FOV"),FString::Printf(TEXT("%.0f"),PC->Fov),TEXT("FovLess"),TEXT("FovMore")},
        {TEXT("Game volume"),FString::Printf(TEXT("%.0f%%"),PC->Volume*100),TEXT("VolLess"),TEXT("VolMore")},
        {TEXT("Crosshair length"),FString::Printf(TEXT("%.0f"),PC->CrosshairSize),TEXT("SizeLess"),TEXT("SizeMore")},
        {TEXT("Crosshair gap"),FString::Printf(TEXT("%.0f"),PC->CrosshairGap),TEXT("GapLess"),TEXT("GapMore")}
    };
    for(int I=0;I<5;++I){const float B=83+I*40;T(Rows[I].Label,24,B+8,1.1f,Muted);Button(Rows[I].Less,TEXT("-"),340,B,38);T(Rows[I].Value,397,B+7,1.1f,Ice);Button(Rows[I].More,TEXT("+"),514,B,38);}
    T(TEXT("Invert vertical mouse"),24,293,1.1f,Muted);Button(TEXT("Invert"),PC->bInvertY?TEXT("ON"):TEXT("OFF"),423,283,129);
    T(TEXT("Dynamic crosshair"),24,333,1.1f,Muted);Button(TEXT("Dynamic"),PC->bDynamicCrosshair?TEXT("ON"):TEXT("OFF"),423,323,129);
    R(24,371,528,1,Edge);Button(TEXT("Reset"),TEXT("DEFAULTS"),24,390,138);Button(TEXT("Close"),TEXT("RETURN TO GAME"),360,390,192);
}
