#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/** Runs, stops and presses K, L and N like a person would, in the range, and times every start. -OperatorTrialCheck=<folder>, see Tools/CheckTrial.ps1.
 *  Alone with -OperatorStartTrial it plays the whole trial. Anywhere else it proves that nothing of it is there. */
void AOperatorController::TrialTour(){
#if !UE_BUILD_SHIPPING
    static FString Folder;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorTrialCheck="),Folder);if(!Wanted)return;
    using namespace ContractStartTrial;
    auto* C=Cast<AOperatorCharacter>(GetPawn());const double Now=GetWorld()->GetTimeSeconds();
    if(!C||!C->IsAlive()||!C->Gun||!C->Gun->Weapon())return;
    auto* Move=CastChecked<UOperatorMovement>(C->GetCharacterMovement());auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>();
    static double From=0,Began=0;static int32 Stage=0,Runs=0,Votes=0,Seen=0,Held=0;static float Way=1;static bool bRunning=false,bDone=false,bTried=false;
    static TArray<float> Times[2],After,Plain;   // Normal and faster starts in the trial, starts after it, starts without it.
    if(bDone)return;
    CheckFolder=Folder;C->DisableInput(this);
    if(!From){From=Now+2;bHelp=true;SetControlRotation(FRotator(0,90,0));
        if(GetNetMode()==NM_ListenServer)C->TeleportTo(FVector(-2400,0,95),FRotator(0,90,0),false,true);   // Out of the client's way.
        return;}
    if(Now<From)return;
    const bool Trial=GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("OperatorStartTrial"));
    auto Tap=[&](FKey Key){for(const EInputEvent Event:{IE_Pressed,IE_Released})InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Pressed?1.f:0.f));};
    auto Mean=[](const TArray<float>& A){float Sum=0;for(const float X:A)Sum+=X;return A.Num()?Sum/A.Num():0;};
    auto Finish=[&]{bDone=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),CheckPass,CheckFail);
        if(GetNetMode()==NM_ListenServer)return;   // The client still needs it.
        FTimerHandle H;GetWorld()->GetTimerManager().SetTimer(H,FTimerDelegate::CreateWeakLambda(this,[this]{ConsoleCommand(TEXT("quit"));}),1,false);};
    const float Speed=float(C->GetVelocity().Size2D()),Top=Move->GetMaxSpeed();
    // One start: full input from rest, to 99% of the top speed. Then hands off until it stands. True when it has stopped again.
    auto Start=[&](TArray<float>& Into){
        if(!Began){if(Speed>=1)return false;Began=Now;bRunning=true;Way=C->GetActorLocation().Y>0?-1:1;}
        if(bRunning){
            if(Speed>=.99f*Top){Into.Add(float(Now-Began)*1000);bRunning=false;}
            else if(Now-Began>1.5){Expect(false,TEXT("a start reaches full speed"));bRunning=false;}
            else{C->AddMovementInput(FVector::YAxisVector,Way);return false;}
        }
        if(Speed>=1)return false;
        Began=0;From=Now+.05;return true;};   // A moment at rest, so that the range sees it.
    if(!Trial){   // The switch is missing, or this is no solo game.
        if(Stage<6){
            if(!Stage&&!bTried){bTried=true;for(const FKey Key:{EKeys::K,EKeys::L,EKeys::N,EKeys::F6})Tap(Key);return;}
            if(Start(Plain))++Stage;return;
        }
        if(Stage==6){Expect(!Range||!Range->StartTrial.enabled,TEXT("no trial here, also after K, L and N"));Expect(!Move->bTrialFastStart&&!Move->TrialLaunch.active,TEXT("the faster start is off"));Expect(bCombat&&C->Gun->IsNoting(),TEXT("F6 shows the combat overlay"));
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_TRIAL mode=%d plain=%.1f runs=%d"),int32(GetNetMode()),Mean(Plain),Plain.Num());if(GetNetMode()==NM_Standalone)Shoot(TEXT("no-trial"));++Stage;From=Now+.5;return;}
        Finish();return;
    }
    auto& T=Range->StartTrial;
    switch(Stage){
    case 0:Expect(T.enabled&&!T.Done()&&T.pair==0&&T.side==0,TEXT("the trial starts at pair 1, side A"));Shoot(TEXT("1-start"));Seen=0;++Stage;From=Now+.3;break;
    case 1:{   // Three starts on this side. The keys must do nothing too early or on the move.
        const bool Fast=T.Fast();const int32 Side=Held,Pair=T.pair;
        if(bRunning&&Speed>.5f*Top&&!bTried){bTried=true;Tap(EKeys::K);}
        if(!Start(Times[Fast?1:0]))break;
        if(!Runs&&!Pair)Expect(bTried&&T.side==Side,TEXT("K does nothing on the move"));
        ++Runs;Expect(T.starts[Side]==Runs,FString::Printf(TEXT("pair %d side %s: start %d counted"),Pair+1,Side?TEXT("B"):TEXT("A"),Runs));
        if(Runs<Session::Required)break;
        Runs=0;bTried=false;Stage=Side==0?2:4;break;}
    case 2:Seen=T.pair;Tap(EKeys::L);Tap(EKeys::N);++Stage;From=Now+.1;break;   // One side only: no vote yet.
    case 3:if(!bTried){Expect(T.pair==Seen&&T.faster+T.baseline+T.ties==Votes,TEXT("L and N wait until both sides are full"));Votes=T.faster+T.baseline+T.ties;Seen=T.Fast();Tap(EKeys::K);bTried=true;From=Now+.1;break;}
        bTried=false;Expect(T.side==1&&T.Fast()!=(Seen!=0),TEXT("K switches to side B and to the other start"));Held=1;Stage=1;break;
    case 4:{   // Votes: a tie, then the faster one, the normal one, and the faster one.
        if(T.pair==0)Shoot(TEXT("2-ready"));
        const bool Want=T.pair!=2;if(T.pair>0&&T.Fast()!=Want){Tap(EKeys::K);From=Now+.1;break;}
        Seen=T.pair;Tap(T.pair==0?EKeys::N:EKeys::L);++Stage;From=Now+.1;break;}
    case 5:{const int32 F[]={0,1,1,2},B[]={0,0,1,1};++Votes;
        Expect(T.pair==Seen+1&&T.ties==1&&T.faster==F[Seen]&&T.baseline==B[Seen],FString::Printf(TEXT("vote %d counted: normal %d, faster %d, tied %d"),Seen+1,T.baseline,T.faster,T.ties));
        Held=0;Stage=T.Done()?6:1;break;}
    case 6:Expect(T.Done()&&!T.Fast()&&!Move->bTrialFastStart,TEXT("after four pairs the normal start is back"));Shoot(TEXT("3-results"));++Stage;From=Now+.4;break;
    case 7:if(Start(After)&&After.Num()>=4){Tap(EKeys::L);Tap(EKeys::N);++Stage;From=Now+.1;}break;
    case 8:{Expect(T.Done()&&T.faster==2&&T.baseline==1&&T.ties==1,TEXT("L and N change nothing after the end"));
        const float N=Mean(Times[0]),Q=Mean(Times[1]),A=Mean(After);UE_LOG(LogTemp,Display,TEXT("OPERATOR_TRIAL mode=0 normal=%.1f faster=%.1f after=%.1f runs=%d,%d,%d"),N,Q,A,Times[0].Num(),Times[1].Num(),After.Num());
        Expect(Times[0].Num()==12&&Times[1].Num()==12,TEXT("each start was tried twelve times"));
        Expect(Q<N-30,FString::Printf(TEXT("to full speed: normal %.0f ms, faster %.0f ms"),N,Q));Expect(FMath::Abs(A-N)<4,FString::Printf(TEXT("after the trial %.0f ms, as before"),A));
        Tap(EKeys::K);++Stage;From=Now+.1;break;}
    case 9:Expect(!T.Done()&&T.pair==0&&T.side==0&&T.faster+T.baseline+T.ties==0,TEXT("K starts another trial"));Finish();break;
    }
#endif
}
