#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/** The same starts, stops, turns and jumps every time, on the range, alone or as a client. -OperatorMove, see Tools/TraceMovement.ps1. */
void AOperatorController::MoveTour(){
#if !UE_BUILD_SHIPPING
    static const bool Wanted=FParse::Param(FCommandLine::Get(),TEXT("OperatorMove"));if(!Wanted)return;
    enum EPhase{Brake,Coast,Jump,Turn,Walk,Crouch,Phases};
    static const TCHAR* Names[]={TEXT("brake"),TEXT("coast"),TEXT("jump"),TEXT("turn"),TEXT("walk"),TEXT("crouch")};
    static int32 Slot=-1,Phase=Phases,Good=0,Bad=0;static double From=0;static float Way=1,Top=0;static bool bLeft=false,bDone=false,bCrossed=false;
    auto* C=Cast<AOperatorCharacter>(GetPawn());const double Now=GetWorld()->GetTimeSeconds();
    if(!C||!C->IsAlive()||!C->Gun||!C->Gun->Weapon()||bDone)return;
    if(!From){From=Now+2;C->DisableInput(this);SetControlRotation(FRotator(0,90,0));}
    if(Now<From)return;
    auto Check=[&](const FString& What,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*What);};
    auto* Move=C->GetCharacterMovement();const float T=float(Now-From),Along=C->GetVelocity().Y*Way,Run=C->Gun->Weapon()->RunSpeed;
    auto Push=[&](float Sign){C->AddMovementInput(FVector::YAxisVector,Way*Sign);};
    auto Say=[&](const TCHAR* Name){UE_LOG(LogTemp,Display,TEXT("OPERATOR_MOVE v=1 event=phase player=%d time=%.4f name=%s weapon=%s way=%.0f"),UOperatorGun::TraceId(C),Now,Name,*C->Gun->TraceName(),Way);};
    constexpr float RunFor=1.1f;bool bOver=false;
    const bool bMoving=Phase>=0&&Phase<Phases;if(bMoving)Top=FMath::Max(Top,float(C->GetVelocity().Size2D()));
    switch(Phase){
    case Brake:   // The other key until the speed has turned round, then nothing.
        if(T<RunFor)Push(1);else{if(Along<=0)bCrossed=true;if(!bCrossed)Push(-1);}
        bOver=T>RunFor+.8f;break;
    case Coast:if(T<RunFor)Push(1);bOver=T>RunFor+1.f;break;
    case Jump:
        if(T<1.5f)Push(1);if(T>.6f&&!bLeft&&Move->IsMovingOnGround())C->DoJump();if(Move->IsFalling())bLeft=true;
        bOver=T>2.3f;break;
    case Turn:if(T<1.2f)Push(T<.6f?1:-1);bOver=T>2;break;
    case Walk:C->DoWalk(T<RunFor+.4f);if(T<RunFor)Push(1);bOver=T>RunFor+.5f;break;
    case Crouch:if(T<RunFor+.4f)C->Crouch();else C->UnCrouch();if(T<RunFor)Push(1);bOver=T>RunFor+.7f;break;
    default:bOver=true;
    }
    if(!bOver)return;
    if(bMoving){
        const auto* Legs=CastChecked<UOperatorMovement>(Move);const float Want=(Phase==Walk?Legs->WalkSpeed:Phase==Crouch?Legs->MaxWalkSpeedCrouched:550)*Run/550;
        Check(FString::Printf(TEXT("%s %s: top speed %.0f of %.0f, stands still after"),*C->Gun->TraceName(),Names[Phase],Top,Want),
            (Phase==Jump?Top>Want*.97f:FMath::Abs(Top-Want)<Want*.03f)&&C->GetVelocity().Size2D()<5&&(Phase!=Jump||bLeft));
    }
    if(++Phase>=Phases){
        if(++Slot>2){bDone=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);ConsoleCommand(TEXT("quit"));return;}
        Phase=-1;C->Gun->Swap(Slot);From=Now+1.2;Top=0;return;
    }
    // Always towards the middle of the open ground.
    Way=C->GetActorLocation().Y>0?-1:1;From=Now;Top=0;bLeft=bCrossed=false;Say(Names[Phase]);
#endif
}
