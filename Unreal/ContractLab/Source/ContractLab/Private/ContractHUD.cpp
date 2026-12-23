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
    const float Gap=FMath::Clamp(P->CurrentSpread()*4.5f+4.f,5.f,35.f);
    const FLinearColor Cross=FLinearColor(.87f,.94f,.94f);
    Rect(MX-Gap-8,MY-1,8,2,Cross);Rect(MX+Gap,MY-1,8,2,Cross);
    Rect(MX-1,MY-Gap-8,2,8,Cross);Rect(MX-1,MY+Gap,2,8,Cross);Rect(MX-1,MY-1,2,2,Cross);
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
