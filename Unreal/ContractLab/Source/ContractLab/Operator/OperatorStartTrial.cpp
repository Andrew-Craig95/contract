#include "OperatorRange.h"

#if !UE_BUILD_SHIPPING
#include "OperatorCharacter.h"
#include "OperatorPen.h"
#include "Engine/World.h"

void AOperatorRange::UpdateTrial(AOperatorController* PC){
    auto* C=PC?Cast<AOperatorCharacter>(PC->GetPawn()):nullptr;
    auto* Move=C?Cast<UOperatorMovement>(C->GetCharacterMovement()):nullptr;
    if(!Move)return;
    const bool Eligible=PC->IsLocalController() && !PC->bSettingsOpen && !PC->bShopOpen &&
        C->CanAct() && Move->IsMovingOnGround() && !Move->bWalkRequested && !C->bIsCrouched;
    Move->bTrialFastStart=StartTrial.Fast() && Eligible;
    StartTrial.Observe(float(C->GetVelocity().Size2D()),Move->GetMaxSpeed(),Eligible);
}

void AOperatorRange::TrialKey(AOperatorController* PC,ContractStartTrial::Action Action){
    if(!StartTrial.enabled || GetNetMode()!=NM_Standalone || PC!=GetWorld()->GetFirstPlayerController()
        || PC->bSettingsOpen || PC->bShopOpen)return;
    auto* C=Cast<AOperatorCharacter>(PC->GetPawn());
    if(!C || !C->CanAct() || !C->GetCharacterMovement()->IsMovingOnGround() ||
        C->GetVelocity().Size2D()>=1.f)return;
    if(StartTrial.Done()){
        if(Action!=ContractStartTrial::Action::Switch)return;
        StartTrial.Begin(FMath::RandRange(0,5));
    }else{
        const bool Fast=StartTrial.Fast();
        const int32 Side=StartTrial.side;
        if(!StartTrial.Press(Action,true))return;
        if(Action!=ContractStartTrial::Action::Switch){
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_START v=1 pair=%d active=%s choice=%s"),
                StartTrial.pair,Side?TEXT("B"):TEXT("A"),
                Action==ContractStartTrial::Action::Tie?TEXT("tie"):(Fast?TEXT("launch"):TEXT("baseline")));
        }
    }
    UpdateTrial(PC);
}

void AOperatorRange::DrawTrial(const FOperatorPen& Pen) const{
    const auto& Trial=StartTrial;
    const float X=Pen.W*.5f;
    const auto Accent=FLinearColor(.30f,.94f,.74f);
    Pen.Box(X-348,30,696,120,FOperatorPen::Plate(.91f));
    Pen.Box(X-348,30,4,120,Accent);
    if(Trial.Done()){
        Pen.Text(TEXT("YOUR PICKS   /   NORMAL MOVEMENT RESTORED"),X,43,19,Accent,.5f);
        Pen.Text(FString::Printf(TEXT("Original   %d       Faster start   %d       Tied   %d"),
            Trial.baseline,Trial.faster,Trial.ties),X,75,26,FOperatorPen::Ink(),.5f);
        Pen.Text(TEXT("K   Start another blind trial"),X,116,18,FOperatorPen::Soft(),.5f);
        return;
    }
    Pen.Text(FString::Printf(TEXT("START TEST     %d / %d      |      ACTIVE   %s"),
        Trial.pair+1,Trial.Pairs,Trial.side?TEXT("B"):TEXT("A")),X,42,19,Accent,.5f);
    for(int32 I=0;I<2;++I){
        const float Left=X-197+I*224;
        Pen.Text(I?TEXT("B"):TEXT("A"),Left,75,21,I==Trial.side?Accent:FOperatorPen::Soft());
        for(int32 J=0;J<Trial.Required;++J)
            Pen.Box(Left+32+J*47,83,40,9,J<Trial.starts[I]?Accent:FLinearColor(.16f,.21f,.24f));
    }
    const TCHAR* Prompt=Trial.Ready()?TEXT("At rest    K  Switch      L  Pick active      N  No preference"):
        Trial.starts[Trial.side]>=Trial.Required?TEXT("Stop fully and press K to try the other start"):
        TEXT("From rest, strafe to running speed and stop. Repeat to fill the bars.");
    Pen.Text(Prompt,X,114,FMath::Min(18.f,646.f*18.f/FMath::Max(1.f,Pen.Measure(Prompt,18))),FOperatorPen::Ink(),.5f);
}
#endif
