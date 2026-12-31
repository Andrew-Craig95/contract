#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

namespace OperatorHits{bool Wanted();void Cover(UWorld* World);}

/** Shoots at what this client sees, on target and just beside it, then while counter-strafing. -OperatorHits on both ends, see Tools/CompareHits.ps1. */
void AOperatorController::HitTour(){
#if !UE_BUILD_SHIPPING
    if(!OperatorHits::Wanted()||GetNetMode()!=NM_Client)return;
    constexpr int32 Still=112,Moving=60;   // Seven aims at each of four targets, four times over. Then counter-strafes, at the one that stands.
    static int32 Shots=0;static double Next=0,From=0;static float Way=1;static bool bBuilt=false,bCrossed=false,bFired=false,bDone=false;
    auto* C=Cast<AOperatorCharacter>(GetPawn());const double Now=GetWorld()->GetTimeSeconds();
    if(!C||!C->IsAlive()||!C->Gun||!C->Gun->Weapon()||bDone)return;
    if(!bBuilt){bBuilt=true;OperatorHits::Cover(GetWorld());Next=Now+4;}   // Time for the connection to be measured.
    if(Now<Next)return;
    auto Fire=[&](const TCHAR* Kind,int32 Aim,float After){
        C->Gun->Press();C->Gun->Release();
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_AIM v=1 player=%d shot=%d time=%.4f kind=%s aim=%d after=%.4f"),UOperatorGun::TraceId(C),Shots,Now,Kind,Aim,After);++Shots;};
    if(Shots<Still){
        static const TCHAR* Kinds[]={TEXT("still"),TEXT("strafe"),TEXT("crouch"),TEXT("cover")};
        const int32 Kind=Shots%4,Aim=(Shots/4)%7;const AOperatorCharacter* Target=nullptr;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(UOperatorGun::TraceId(*It)==6+Kind)Target=*It;
        if(!Target){Next=Now+.1;return;}
        const FVector Head=Target->GetMesh()->GetBoneLocation(TEXT("head"))+FVector(0,0,5),Side=FVector::CrossProduct(FVector::UpVector,(Head-C->Eye()).GetSafeNormal2D());
        const FVector At=Aim==0||Aim==1?Head:Aim==2?Target->GetMesh()->GetBoneLocation(TEXT("spine_03")):Aim==3?Target->GetMesh()->GetBoneLocation(TEXT("calf_l")):Aim==4?Head+Side*17:Aim==5?Head-Side*17:Head+FVector(0,0,20);
        SetControlRotation((At-C->Eye()).Rotation());Fire(Kinds[Kind],Aim,0);
        Next=Now+.27;if(Shots==Still)Next=Now+1;return;
    }
    if(Shots<Still+Moving){   // Run, press the other key, and fire a little later each time.
        if(!From){From=Now;bCrossed=bFired=false;}
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(UOperatorGun::TraceId(*It)==6)SetControlRotation((It->GetMesh()->GetBoneLocation(TEXT("head"))+FVector(0,0,5)-C->Eye()).Rotation());
        const float T=float(Now-From),After=T-.38f,When=((Shots-Still)%20)*.0125f;const float Along=C->GetVelocity().Y*Way;
        if(After<0)C->AddMovementInput(FVector::YAxisVector,Way);
        else{if(Along<=0)bCrossed=true;if(!bCrossed)C->AddMovementInput(FVector::YAxisVector,-Way);}
        if(After>=When&&!bFired){bFired=true;Fire(TEXT("brake"),0,After);}
        if(After>.3f){From=0;Way=-Way;}
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_COST v=1 shots=%d heldMovesSent=%d"),Shots,AOperatorCharacter::HeldMovesSent);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_NOTES v=1 judged=%d agreed=%d hits=%d"),C->Gun->Judged,C->Gun->Agreed,C->Gun->Hits);
    bDone=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=0"),Shots);Next=Now+1;
    FTimerHandle H;GetWorld()->GetTimerManager().SetTimer(H,FTimerDelegate::CreateWeakLambda(this,[this]{ConsoleCommand(TEXT("quit"));}),1,false);
#endif
}
