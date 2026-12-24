// Spectating, and the scripted tour used by Tools/CheckMatch.ps1.
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Camera/CameraActor.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AOperatorController::Watch(){
    auto* Mine=Cast<AOperatorCharacter>(GetPawn());const float Now=GetWorld()->GetTimeSeconds();
    if(TourStep>=0)return;
    if(Mine&&Mine->IsAlive()){DiedAt=-1;if(GetViewTarget()!=Mine)SetViewTarget(Mine);return;}
    if(DiedAt<0)DiedAt=Now;
    if(Now-DiedAt<1.8f&&Mine)return;   // See what happened first.
    const auto* Seen=Cast<AOperatorCharacter>(GetViewTarget());
    if(!Seen||Seen==Mine||!Seen->IsAlive()||(Mine&&Seen->Team!=Mine->Team))WatchNext();
}
void AOperatorController::WatchNext(){
    const auto* Mine=Cast<AOperatorCharacter>(GetPawn());const auto* PS=GetPlayerState<AOperatorPlayer>();
    if(!PS||(Mine&&Mine->IsAlive())||!GetWorld()->GetGameState<AOperatorState>())return;
    TArray<AOperatorCharacter*> Mates;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team==PS->Team)Mates.Add(*It);
    if(Mates.IsEmpty())return;
    Mates.Sort([](const AOperatorCharacter& A,const AOperatorCharacter& B){return A.GetFName().LexicalLess(B.GetFName());});
    SetViewTarget(Mates[(Mates.Find(Cast<AOperatorCharacter>(GetViewTarget()))+1)%Mates.Num()]);
}
void AOperatorController::Tour(){
#if !UE_BUILD_SHIPPING
    // -OperatorTour=<folder> photographs the arena and one round, for review.
    if(TourStep==-2)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();
    if(CheckFolder.IsEmpty()&&!FParse::Value(FCommandLine::Get(),TEXT("OperatorTour="),CheckFolder)){TourStep=-2;return;}
    if(!GS||GS->Phase==EOperatorPhase::Waiting||Now<TourAt)return;
    static int32 Step=0;static TWeakObjectPtr<ACameraActor> Cam;static int32 Kills=0;
    if(APawn* P=GetPawn()){P->DisableInput(this);bShowMouseCursor=true;}
    auto Film=[&](const FVector& From,const FVector& At){
        if(!Cam.IsValid())Cam=GetWorld()->SpawnActor<ACameraActor>();
        TourStep=1;Cam->SetActorLocationAndRotation(From,(At-From).Rotation());SetViewTarget(Cam.Get());
    };
    static uint64 Frames=0;static double Since=0;
    auto Snap=[&](const TCHAR* Name,float Wait){
        if(Since>0)UE_LOG(LogTemp,Display,TEXT("OPERATOR_FPS %s %.0f"),Name,(GFrameCounter-Frames)/FMath::Max(.01,FPlatformTime::Seconds()-Since));
        Frames=GFrameCounter;Since=FPlatformTime::Seconds();Shoot(Name);++Step;TourAt=Now+Wait;};
    static int32 Bad=0,Good=0;
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Go=[&](float Wait){++Step;TourAt=Now+Wait;};
    switch(Step){
    case 0:Go(1.2f);break;
    case 1:Snap(TEXT("01-round-start"),.3f);break;
    case 2:if(GS->Phase==EOperatorPhase::Live)Go(.1f);break;
    case 3:Film(FVector(-3300,-100,5200),FVector(-150,0,0));Go(.4f);break;
    case 4:Snap(TEXT("02-overview"),.2f);break;
    case 5:Film(FVector(700,1500,210),FVector(1650,1800,90));Go(.4f);break;
    case 6:Snap(TEXT("03-site-a"),.2f);break;
    case 7:Film(FVector(-1500,-200,170),FVector(300,60,150));Go(.4f);break;
    case 8:Snap(TEXT("04-mid"),.2f);break;
    case 9:Film(FVector(700,-1500,210),FVector(1650,-1800,90));Go(.4f);break;
    case 10:Snap(TEXT("05-site-b"),.2f);break;
    case 11:TourStep=-1;bScoreboard=false;Kills=GS->Feed.Num();
        {AOperatorCharacter* Mate=nullptr;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==0&&It->IsAlive()&&*It!=GetPawn())Mate=*It;
        if(Mate){TourStep=1;SetViewTarget(Mate);}}Go(.6f);break;
    case 12:Snap(TEXT("06-teammate-view"),.5f);break;
    case 13:{const auto* V=Cast<AOperatorCharacter>(GetViewTarget());
        if(!V||!V->IsAlive()){for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&*It!=GetPawn()){SetViewTarget(*It);break;}}
        if(GS->Feed.Num()>Kills||GS->Phase!=EOperatorPhase::Live)Snap(TEXT("07-fight"),1.5f);break;}
    case 14:Snap(TEXT("08-fight-later"),.3f);break;
    case 15:bScoreboard=true;Go(.2f);break;
    case 16:Snap(TEXT("09-scoreboard"),.4f);break;
    case 17:bScoreboard=false;TourStep=-1;Go(2.2f);break;   // Longer than the pause after a death.
    case 18:{
        const auto* Mine=Cast<AOperatorCharacter>(GetPawn());const auto* Seen=Cast<AOperatorCharacter>(GetViewTarget());
        const auto* PS=GetPlayerState<AOperatorPlayer>();int32 Mates=0,Operators=0;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){++Operators;Mates+=PS&&It->Team==PS->Team&&It->IsAlive();}
        Check(TEXT("ten operators"),Operators==10);
        Check(TEXT("team known"),PS&&PS->Team>=0&&Mine&&Mine->Team==PS->Team);
        Check(TEXT("down in round one"),Mine&&!Mine->IsAlive());
        Check(TEXT("watching a living teammate"),Mates==0||(Seen&&Seen!=Mine&&Seen->IsAlive()&&PS&&Seen->Team==PS->Team));
        WatchNext();Check(TEXT("next teammate"),Mates<2||GetViewTarget()!=Seen);Go(.4f);break;}
    case 19:if(GS->Phase==EOperatorPhase::Over){Check(TEXT("round result shown"),!GS->Reason.IsEmpty()&&GS->Blue+GS->Orange==1);Snap(TEXT("10-round-end"),.6f);}break;
    case 20:if(GS->Round==2&&GS->Phase==EOperatorPhase::Ready)Go(1.f);break;
    case 21:{
        const auto* Mine=Cast<AOperatorCharacter>(GetPawn());
        Check(TEXT("back for round two"),Mine&&Mine->IsAlive()&&Mine->Health>=100&&GetViewTarget()==Mine&&Mine->Gun->Loaded()==Mine->Gun->Weapon()->Magazine);
        Check(TEXT("held before the round"),Mine&&Mine->bFrozen);Snap(TEXT("11-round-two"),.4f);break;}
    case 22:if(GS->Phase==EOperatorPhase::Live){const auto* Mine=Cast<AOperatorCharacter>(GetPawn());if(Mine&&Mine->bFrozen)break;Check(TEXT("released"),Mine&&Mine->CanAct());
        if(!HasAuthority()){Step=26;break;}   // The rest moves the player, which only the host may do.
        GetPawn()->SetCanBeDamaged(false);GetPawn()->TeleportTo(FVector(GS->SiteAt[0])+FVector(-260,-60,95),FRotator(0,0,0));SetControlRotation(FRotator(-4,25,0));Go(1.2f);}break;
    case 23:if(GS->Capture[0]>=22||GS->Phase!=EOperatorPhase::Live){Check(TEXT("takeover counts"),GS->Capture[0]>0&&GS->Taking[0]>0);Snap(TEXT("12-takeover"),.4f);}break;
    case 24:if(auto* Mine=Cast<AOperatorCharacter>(GetPawn())){Mine->SetCanBeDamaged(true);
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&!It->IsFriend(Mine)){Mine->TakeDamage(25,FDamageEvent(),It->GetController(),*It);break;}
        Mine->Gun->Press();}Go(.12f);break;
    case 25:Snap(TEXT("13-hurt-and-firing"),.3f);break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);TourStep=-2;ConsoleCommand(TEXT("quit"));
    }
#endif
}
