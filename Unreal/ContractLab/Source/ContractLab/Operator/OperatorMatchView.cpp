// Spectating, and the scripted tour used by Tools/CheckMatch.ps1.
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorItem.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorSentry.h"
#include "OperatorGrenade.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Camera/CameraActor.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AOperatorController::Watch(){
    auto* Mine=Cast<AOperatorCharacter>(GetPawn());const float Now=GetWorld()->GetTimeSeconds();
    if(TourStep>=0)return;
    if(Mine&&Mine->IsAlive()){DiedAt=-1;if(GetViewTarget()!=Mine)SetViewTarget(Mine);return;}
    if(DiedAt<0)DiedAt=Now;
    if(Now-DiedAt<2.5f&&Mine)return;   // See what happened first.
    const auto* Seen=Cast<AOperatorCharacter>(GetViewTarget());
    if(!Seen||Seen==Mine||!Seen->IsAlive()||(Mine&&Seen->Team!=Mine->Team))WatchNext();
}
void AOperatorController::WatchNext(){
    const auto* Mine=Cast<AOperatorCharacter>(GetPawn());const auto* PS=GetPlayerState<AOperatorPlayer>();
    if(!PS||(Mine&&Mine->IsAlive())||!GetWorld()->GetGameState<AOperatorState>())return;
    TArray<AOperatorCharacter*> Mates;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&PS->MayWatch(It->Team))Mates.Add(*It);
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
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorTour="),CheckFolder);if(!Wanted)return;
    if(!GS||GS->Phase==EOperatorPhase::Waiting||Now<TourAt)return;
    static int32 Step=0;static TWeakObjectPtr<ACameraActor> Cam;static int32 Kills=0;
    if(APawn* P=GetPawn())P->DisableInput(this);
    auto Film=[&](const FVector& From,const FVector& At){
        if(!Cam.IsValid())Cam=GetWorld()->SpawnActor<ACameraActor>();
        TourStep=1;Cam->SetActorLocationAndRotation(From,(At-From).Rotation());SetViewTarget(Cam.Get());
    };
    const bool Port=GetWorld()->GetMapName().Contains(TEXT("Cala"));const double Big=Port||GetWorld()->GetMapName().Contains(TEXT("Customs"))?1.4:1;
    static uint64 Frames=0;static double Since=0;
    auto Snap=[&](const TCHAR* Name,float Wait){
        if(Since>0)UE_LOG(LogTemp,Display,TEXT("OPERATOR_FPS %s %.0f"),Name,(GFrameCounter-Frames)/FMath::Max(.01,FPlatformTime::Seconds()-Since));
        Frames=GFrameCounter;Since=FPlatformTime::Seconds();Shoot(Name);++Step;TourAt=Now+Wait;};
    static int32 Bad=0,Good=0;
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Go=[&](float Wait){++Step;TourAt=Now+Wait;};
    switch(Step){
    case 0:{static int32 Page=0;   // The rules first, where they are on.
        if(GS->bBriefing){if(Page==0){Page=1;TourAt=Now+.8f;}else if(Page==1){Shoot(TEXT("00-rules"));Page=2;TourAt=Now+.4f;}else if(Page==2){Page=3;Check(TEXT("no vote during the rules"),!IsPlanning());ServerReady();}break;}
        if(HasAuthority())Check(TEXT("rules end when everyone has read them"),Page==3&&IsPlanning()&&GS->Left()>10);
        ServerVote(1);Go(1.2f);break;}
    case 1:{
        const auto* PS=GetPlayerState<AOperatorPlayer>();const auto& P=PS->Plan;static const float Until=Now+3;if(P.Mine!=1&&Now<Until)break;int32 Offers=0;for(int32 I=0;I<4;++I)Offers+=P.Offers[I]!=OperatorContracts::None&&OperatorContracts::Person(P.Offers[I])==I;
        Check(TEXT("one offer from each person"),Offers==4);Check(TEXT("cursor shown while voting"),bShowMouseCursor);Check(TEXT("vote counted"),P.Mine==1&&P.Votes[1]==1);
        ServerBuy(OperatorContracts::Jammer);Snap(TEXT("01-planning"),.6f);break;}
    case 2:{   // Buying: a vest for part of the share, a gun, and the gun back.
        static int32 Part=0,Banked=0,Had=0;static float At=0;auto* Me=Cast<AOperatorCharacter>(GetPawn());const auto& Mine=GetPlayerState<AOperatorPlayer>()->Plan;
        if(Part==0&&GS->bLocked&&GS->Phase==EOperatorPhase::Ready&&!Mine.Purse.IsEmpty()&&Me){Banked=Mine.Bank;Had=Mine.Wallet;int32 Sum=0;for(int32 P:Mine.Purse)Sum+=P;Check(TEXT("a fifth each"),Had==(4000-OperatorContracts::Service(OperatorContracts::Jammer).Price)/5&&FMath::Abs(Sum-Banked)<5);Check(TEXT("buy screen opens"),bShopOpen);ServerShop(OperatorArmory::P250);Part=1;At=Now+1;}
        else if(Part==1&&(Now>At+2||(Now>At&&Me->Gun->Held(1)==OperatorArmory::P250&&Mine.Wallet==Had-300&&GetPlayerState<AOperatorPlayer>()->Paid[1]==300))){UE_LOG(LogTemp,Display,TEXT("OPERATOR_BUY held=%d wallet=%d had=%d waited=%.2f"),Me->Gun->Held(1),Mine.Wallet,Had,Now-At+1);Check(TEXT("gun bought"),Me->Gun->Held(1)==OperatorArmory::P250&&Mine.Wallet==Had-300&&GetPlayerState<AOperatorPlayer>()->Paid[1]==300);Shoot(TEXT("01b-buying"));Part=2;At=Now+.3f;}
        else if(Part==2&&Now>At){ServerShop(OperatorArmory::P250);ServerShop(OperatorArmory::Ak);Part=3;At=Now+1;}
        else if(Part==3&&Now>At){Check(TEXT("cursor shown while buying"),bShowMouseCursor);Check(TEXT("gun handed back"),Me->Gun->Held(1)==OperatorArmory::Glock&&Mine.Wallet==Had&&GetPlayerState<AOperatorPlayer>()->Paid[1]==0);Check(TEXT("can't overspend"),Me->Gun->Held(0)==OperatorArmory::None);ServerGive(uint8((Me->Seat+1)%5));Part=4;At=Now+1;}
        else if(Part==4&&Now>At){Check(TEXT("money given"),Mine.Wallet==FMath::Max(0,Had-500));ServerPerk(false);ServerPerk(true);Part=5;}
        if(GS->Phase==EOperatorPhase::Live){const auto& P=GetPlayerState<AOperatorPlayer>()->Plan;
        Check(TEXT("bought from the bank"),Banked<=4000-OperatorContracts::Service(OperatorContracts::Jammer).Price&&P.Bought==4);
        Check(TEXT("perk on credit"),P.Deal==2);Check(TEXT("their contract hidden"),P.Job!=OperatorContracts::None&&P.Seen==OperatorContracts::None);
        Check(TEXT("sites built"),GS->Built[0]&&GS->Built[1]&&GS->Built[0]->Layout==GS->Layout[0]);Check(TEXT("buy screen closed"),!bShopOpen);Go(.1f);}break;}
    case 3:Film(FVector(-3300,-100,5200)*Big,FVector(-150,0,0));Go(.4f);break;
    case 4:Snap(TEXT("02-overview"),.2f);break;
    case 5:Film(FVector(GS->SiteAt[0])+FVector(-880,Port?390:-390,210),FVector(GS->SiteAt[0])+FVector(0,-90,90));Go(.4f);break;
    case 6:Snap(TEXT("03-site-a"),.2f);break;
    case 7:Film(Port?FVector(-1900,300,170):Big>1?FVector(-2200,300,170):FVector(-1500,-200,170),Big>1?FVector(650,120,150):FVector(300,60,150));Go(.4f);break;
    case 8:Snap(TEXT("04-mid"),.2f);break;
    case 9:Film(FVector(GS->SiteAt[1])+FVector(-880,Port?-390:390,210),FVector(GS->SiteAt[1])+FVector(0,90,90));Go(.4f);break;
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
    case 17:bScoreboard=false;TourStep=-1;Go(2.8f);break;   // Longer than the 2.5 s pause after a death, which only starts counting here.
    case 18:{
        const auto* Mine=Cast<AOperatorCharacter>(GetPawn());const auto* Seen=Cast<AOperatorCharacter>(GetViewTarget());
        const auto* PS=GetPlayerState<AOperatorPlayer>();int32 Mates=0,Operators=0;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){++Operators;Mates+=PS&&It->Team==PS->Team&&It->IsAlive();}
        Check(TEXT("ten operators"),Operators==10);
        Check(TEXT("team known"),PS&&PS->Team>=0&&Mine&&Mine->Team==PS->Team);
        Check(TEXT("down in round one"),Mine&&!Mine->IsAlive());
        Check(TEXT("told who did it and how close it was"),PS&&!PS->End.By.IsEmpty()&&PS->End.With!=OperatorArmory::None&&PS->End.Dealt==30&&PS->End.Took>=1&&PS->End.Left>0);
        Check(TEXT("watching a living teammate"),Mates==0||(Seen&&Seen!=Mine&&Seen->IsAlive()&&PS&&Seen->Team==PS->Team));
        WatchNext();Check(TEXT("next teammate"),Mates<2||GetViewTarget()!=Seen);Go(.4f);break;}
    case 19:if(GS->Phase==EOperatorPhase::Over&&(GetPlayerState<AOperatorPlayer>()->Plan.Collected||GS->Left()<3.5f)){Check(TEXT("round result shown"),!GS->Reason.IsEmpty()&&GS->Blue+GS->Orange==1);const auto* PS=GetPlayerState<AOperatorPlayer>();const auto& Perk=OperatorContracts::Broker(PS->Team==GS->Attack?0:1,OperatorContracts::Person(PS->Plan.Job)).Perk;Check(TEXT("credit collected"),PS->Plan.Collected==(GS->Winner==PS->Team?Perk.IfWon():Perk.IfLost()));Snap(TEXT("10-round-end"),.6f);}break;
    case 20:if(GS->Round==2&&GS->Phase==EOperatorPhase::Ready)Go(1.f);break;
    case 21:{
        static int32 Board=0;   // The scoreboard first, now that there is a round to show.
        if(Board==0){int32 Kills_=0,Deaths_=0,Hurt=0;for(const APlayerState* A:GS->PlayerArray)if(const auto* O=Cast<AOperatorPlayer>(A)){Kills_+=O->Kills;Deaths_+=O->Deaths;Hurt+=O->Damage;}
            Check(TEXT("round in the history"),GS->History.Num()==1&&(GS->History[0]&1)==(GS->Orange>0?1:0));Check(TEXT("loss bonus counts"),GS->LossRow[0]+GS->LossRow[1]==1);
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_BOARD kills=%d deaths=%d damage=%d"),Kills_,Deaths_,Hurt);Check(TEXT("damage adds up"),Kills_<=Deaths_&&(Kills_==0||(Hurt>=Kills_*40&&Hurt<=1000)));
            bScoreboard=true;Board=1;TourAt=Now+.4f;break;}
        if(Board<3){if(Board==1)Shoot(TEXT("10b-scoreboard"));else bScoreboard=false;++Board;TourAt=Now+.4f;break;}
        {const auto& P=GetPlayerState<AOperatorPlayer>()->Plan;int32 Resting=0;for(int32 I=0;I<4;++I)Resting+=P.Offers[I]==OperatorContracts::None;Check(TEXT("last round's person rests"),Resting==1);Check(TEXT("round paid"),P.Bank>2800-7500);ServerVote(0);}
        const auto* Mine=Cast<AOperatorCharacter>(GetPawn());
        Check(TEXT("cursor back for the next vote"),bShowMouseCursor);Check(TEXT("back for round two"),Mine&&Mine->IsAlive()&&Mine->Health>=100&&GetViewTarget()==Mine&&Mine->Gun->Loaded()==Mine->Gun->Weapon()->Magazine);
        Check(TEXT("held before the round"),Mine&&Mine->bFrozen);Snap(TEXT("11-round-two"),.4f);break;}
    case 22:if(GS->Phase==EOperatorPhase::Live){const auto* Mine=Cast<AOperatorCharacter>(GetPawn());if(Mine&&Mine->bFrozen)break;Check(TEXT("cursor hidden in play"),!bShowMouseCursor);Check(TEXT("released"),Mine&&Mine->CanAct());
        if(!HasAuthority()){Step=29;break;}   // The rest moves the player, which only the host may do.
        GetPawn()->SetCanBeDamaged(false);GetPawn()->TeleportTo(FVector(GS->SiteAt[0])+FVector(-105,0,95+OperatorContracts::Layouts()[GS->Layout[0]].Height),FRotator(0,0,0));SetControlRotation(FRotator(-14,0,0));Go(.6f);}break;
    case 23:{auto* Mine=Cast<AOperatorCharacter>(GetPawn());static bool Held=false;
        if(!Held){Held=true;Check(TEXT("trophy can be taken"),Mine->Prompt==EOperatorUse::TakeTrophy);Mine->SetUsing(true);TourAt=Now+.8f;break;}
        if(Mine->PromptPart>0){Snap(TEXT("12-taking-the-trophy"),1.2f);--Step;Shoot(TEXT("12-taking-the-trophy"));break;}
        Mine->SetUsing(false);Check(TEXT("trophy taken"),GS->Loose==0);Check(TEXT("trophy slows you"),Mine->bHauling&&Mine->GetCharacterMovement()->GetMaxSpeed()<400);
        Snap(TEXT("12b-trophy-carried"),.3f);break;}
    case 24:if(auto* Mine=Cast<AOperatorCharacter>(GetPawn())){Mine->SetCanBeDamaged(true);
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&!It->IsFriend(Mine)){Mine->TakeDamage(25,FDamageEvent(),It->GetController(),*It);break;}
        Mine->SetCanBeDamaged(false);Mine->Gun->Press();}Go(.12f);break;
    case 25:
        Snap(TEXT("13-hurt-and-firing"),.6f);
        if(auto* Mine=Cast<AOperatorCharacter>(GetPawn());Mine&&HasAuthority()){
            Mine->Gun->Release();Mine->Nades[1]=1;Mine->ReadyNade(1);
            SetControlRotation(FRotator(35,180,0));
        }
        break;
    case 26:if(auto* Mine=Cast<AOperatorCharacter>(GetPawn());Mine&&HasAuthority()&&!Mine->bUnarmed){
        Mine->ServerThrow(1,GetControlRotation().Vector(),false);
        {const auto* PS=GetPlayerState<AOperatorPlayer>();const FString Line=PS&&PS->Radio.Num()?PS->Radio.Last().Text:FString();Check(*FString::Printf(TEXT("team told of the grenade: %s"),*Line),Line.StartsWith(TEXT("Smoke ")));}
        Mine->ServerDrop();Check(TEXT("full speed without the gun"),Mine->bUnarmed&&Mine->GetCharacterMovement()->GetMaxSpeed()>500);TourAt=Now+.5f;break;}
        Shoot(TEXT("13b-gun-dropped"));Go(.3f);break;
    case 27:if(HasAuthority()){Cast<AOperatorCharacter>(GetPawn())->SetCanBeDamaged(false);GetPawn()->TeleportTo(FVector(GS->Exit)+FVector(0,0,95),FRotator(0,0,0));}Go(.8f);break;
    case 28:if(HasAuthority())Check(TEXT("trophy delivered"),GS->Phase!=EOperatorPhase::Live&&GS->Winner==GS->Attack&&GS->Reason==TEXT("Trophy delivered"));Snap(TEXT("14-delivered"),.4f);break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);TourStep=-2;ConsoleCommand(TEXT("quit"));
    }
#endif
}

void AOperatorController::OrgTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorOrgs=<folder> uses every Org Contract and a clause in one round, and photographs them.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorOrgs="),CheckFolder);if(!Wanted)return;
    static int32 Step=0,Good=0,Bad=0;static float At=0;const float Now=GetWorld()->GetTimeSeconds();
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    if(!GS||!M||!PS||!Me||Now<At)return;
    namespace OC=OperatorContracts;const auto& P=PS->Plan;Me->DisableInput(this);
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Everyone=[&](bool Hurt){for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)It->SetCanBeDamaged(Hurt);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};
    switch(Step){
    case 0:if(!IsPlanning())break;M->Grant(PS->Team,16000);Go(.3f);break;
    case 1:PlanKey(320);Check(TEXT("light kit booked"),P.Org==OC::Vanguard&&P.Kit==0&&P.Bank==13500);PlanKey(322);Check(TEXT("upgrade charges the difference"),P.Kit==2&&P.Bank==8500);
        PlanKey(324);Check(TEXT("only one at a time"),P.Org==OC::Grid&&P.Bank==13000);PlanKey(324);Check(TEXT("cancelled and refunded"),P.Org==OC::None&&P.Bank==16000);
        PlanKey(322);PlanKey(331);Check(TEXT("clause chosen"),P.Clause==1&&P.ClauseState==0);PlanKey(300);Go(.4f);break;
    case 2:Shoot(TEXT("20-planning"));Go(.3f);break;
    case 3:if(GS->Phase!=EOperatorPhase::Live)break;Check(TEXT("no change after the vote"),!M->TakeOrg(PS,OC::Spectre,0));Check(TEXT("clause running"),P.ClauseState==1);Everyone(false);Go(1);break;
    case 4:Shoot(TEXT("21-live"));Go(.3f);break;
    case 5:Me->SetCanBeDamaged(true);{AOperatorCharacter* Foe=nullptr;for(TActorIterator<AOperatorCharacter> F(GetWorld());F;++F)if(F->IsAlive()&&!F->IsFriend(Me))Foe=*F;Me->TakeDamage(500,FDamageEvent(),Foe?Foe->GetController():nullptr,Foe);Shoot(TEXT("70-killed"));}Check(TEXT("first to fall is called back"),!Me->IsAlive()&&P.OrgState==1);Go(2.5f);break;
    case 6:Shoot(TEXT("22-sixth-man-coming"));Go(4.2f);break;
    case 7:Me->SetCanBeDamaged(false);Check(TEXT("back in the round"),Me->IsAlive()&&Me->CanAct()&&GetViewTarget()==Me);
        Check(TEXT("full kit"),Me->Gun->Held(0)==(GS->Attack==PS->Team?OperatorArmory::Ak:OperatorArmory::M4)&&Me->Armor==100&&Me->bHelmet);Check(TEXT("once only"),P.OrgState==2);if(M->TheVip()==Me)Check(TEXT("still the VIP"),!M->IsVipDown());Go(.6f);break;
    case 8:Shoot(TEXT("23-sixth-man-back"));M->Rig(PS->Team,OC::Spectre,0);Check(TEXT("sweep fires"),M->FireOrg(PS->Team)&&!M->FireOrg(PS->Team));Go(2.6f);break;
    case 9:{int32 Count[2]={0,0};for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team==1-PS->Team)for(int32 I=0;I<2;++I)Count[I]+=FVector::Dist2D(It->GetActorLocation(),GS->SiteAt[I])<900;
        Check(TEXT("sweep counts both sites"),P.SweptAt>0&&FMath::Abs(Count[0]-P.Swept[0])<=1&&FMath::Abs(Count[1]-P.Swept[1])<=1);Shoot(TEXT("24-sweep"));Go(.3f);break;}
    case 10:M->Rig(PS->Team,OC::Grid,0);M->FireOrg(PS->Team);Check(TEXT("warning before the dark"),GS->Dark()==0&&GS->BlackAt>0);Go(4);break;
    case 11:Check(TEXT("dark"),GS->Dark()>.9f&&M->IsDark());Shoot(TEXT("25-blackout-ours"));Go(.3f);break;
    case 12:GS->BlackBy=int8(1-PS->Team);Go(.3f);break;
    case 13:Shoot(TEXT("26-blackout-theirs"));Go(7);break;
    case 14:Check(TEXT("light again"),GS->Dark()==0);Shoot(TEXT("27-after"));Go(.4f);break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);At=1e9f;ConsoleCommand(TEXT("quit"));
    }
#endif
}

void AOperatorController::GiftTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorGifts=<folder> with -OperatorJob and -OperatorSetup tries what the hired people bring, and the counted jobs.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorGifts="),CheckFolder);if(!Wanted)return;
    static int32 Step=0,Good=0,Bad=0,Part=0;static float At=0;const float Now=GetWorld()->GetTimeSeconds();static bool Heard=false;
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    if(!GS||!M||!PS||!Me)return;Heard|=!PS->Radio.IsEmpty();if(Now<At)return;
    namespace OC=OperatorContracts;const auto& P=PS->Plan;Me->DisableInput(this);const int32 Side=PS->Team==GS->Attack?0:1;
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};
    auto Freeze=[&]{for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){It->SetCanBeDamaged(false);if(*It!=Me){if(It->Controller)It->Controller->SetActorTickEnabled(false);It->GetCharacterMovement()->StopMovementImmediately();}}};
    auto Stand=[&](const FVector& Where,const FVector& Look){Me->TeleportTo(M->Grid.Snap(Where)+FVector(0,0,95),FRotator::ZeroRotator);SetControlRotation((Look-Me->Eye()).Rotation());};
    const uint8 Job=P.Job;const int32 Person=Job==OC::None?0:OC::Person(Job);
    auto* Post=M->TheSentry();
    auto FindSite=[&](EOperatorWork W){for(int32 I=0;I<2;++I)if(OC::GoalAt(0,Job,I).Work==W)return I;return -1;};
    switch(Step){
    case 0:if(!IsPlanning())break;Go(.6f);break;
    case 1:Shoot(TEXT("40-voting"));Go(.4f);break;
    case 2:if(GS->bLocked&&Job!=OC::None){At=Now+1.2f;++Step;}break;
    case 3:Shoot(TEXT("41-buying"));if(PS->Plan.Wallet>=300)ServerShop(OperatorArmory::P250);Go(.5f);break;
    case 4:{   // Drop it for the team, then take it back.
        if(Me->Gun->Held(1)!=OperatorArmory::P250){Go(0);++Step;break;}
        Me->ServerDrop();Check(TEXT("a gun dropped at spawn joins the pool"),PS->Own[1]!=OperatorArmory::P250);Go(.4f);break;}
    case 5:Check(TEXT("the pool shows it"),PoolShown.Num()==1);Shoot(TEXT("41b-pool"));Step=50;At=Now+.4f;break;
    case 50:if(PoolShown.Num())ServerPool(PoolShown[0].Get());Check(TEXT("and gives it back"),PS->Own[1]==OperatorArmory::P250&&PS->Paid[1]==0);Step=6;At=Now+.3f;break;
    case 6:if(GS->Phase!=EOperatorPhase::Live)break;Freeze();
        if(!Side){
            if(Person==OC::QuickFeet)Check(TEXT("the team runs faster"),Me->bQuick&&Me->GetCharacterMovement()->GetMaxSpeed()>Me->Gun->Weapon()->RunSpeed*1.05f);
            if(Person==OC::Fireworks)Check(TEXT("frag and fire for free"),Me->Nades[2]>0&&Me->Nades[3]>0);
            if(Person==OC::OpenDoors)Check(TEXT("smoke and flash for free"),Me->Nades[0]>0&&Me->Nades[1]>0);
            if(Person==OC::SuitedUp)Check(TEXT("the VIP is suited up"),M->TheVip()&&M->TheVip()->Armor==100&&M->TheVip()->bHelmet&&M->TheVip()->bKit);
        }else if(Person==OC::Plated)Check(TEXT("vest and helmet for free"),Me->Armor==100&&Me->bHelmet);
        Go(1.5f);break;
    case 7:Check(TEXT("the contract person speaks"),Heard);Shoot(TEXT("42-live"));if(Side){Step=20;At=Now+.3f;break;}Go(.3f);break;
    case 8:if(!Post){Step=11;break;}Check(TEXT("sentry stands"),Post->Works());Stand(Post->GetActorLocation()+Post->GetActorForwardVector()*430,Post->Core());Me->SetCanBeDamaged(true);Go(.5f);break;
    case 9:Shoot(TEXT("43-sentry"));Go(2.2f);break;
    case 10:{Check(TEXT("sentry hurts"),Me->Health<100);Me->SetCanBeDamaged(false);Post->TakeDamage(500,FDamageEvent(),this,Me);Check(TEXT("sentry can be destroyed"),!Post->Works());Go(.4f);break;}
    case 11:if(Post)Shoot(TEXT("44-sentry-down"));Go(.3f);break;
    case 12:{const int32 I=FindSite(EOperatorWork::Cut);if(I<0){Step=14;break;}   // Three boxes, one after the other.
        static TWeakObjectPtr<AOperatorItem> Box;
        if(Part%2==0){Box=nullptr;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::FuseBox&&It->Site==I&&It->bOpen)Box=*It;
            if(!Box.IsValid()){Check(TEXT("a box is left"),false);Step=14;break;}
            const FVector To=Box->Where(),Off=FRotator(0,Box->Facing,0).Vector();Stand(To+Off*88,To+FVector(0,0,110));Me->SetUsing(false);++Part;At=Now+.5f;break;}
        if(!Me->IsUsing()&&Box.IsValid()&&Box->bOpen&&GS->Phase==EOperatorPhase::Live){Check(TEXT("fuse box can be cut"),Me->Prompt==EOperatorUse::CutBox);if(Part==1)Shoot(TEXT("45-fuse-box"));Me->SetUsing(true);At=Now+.4f;break;}
        if(Box.IsValid()&&Box->bOpen&&GS->Phase==EOperatorPhase::Live){static float Until=0;static int32 For=-1;if(For!=Part){For=Part;Until=Now+12;}if(Now>Until){Check(TEXT("cut in time"),false);Step=14;}break;}
        Me->SetUsing(false);++Part;if(Part<6){if(Part==4)Shoot(TEXT("46-two-cut"));At=Now+.5f;break;}
        Check(TEXT("power cut wins the round"),GS->Phase==EOperatorPhase::Over&&GS->Winner==PS->Team&&GS->Reason.Contains(TEXT("Power cut")));Go(1.4f);break;}
    case 13:Shoot(TEXT("47-power-cut"));Step=30;At=Now+.5f;break;
    case 14:{const int32 I=FindSite(EOperatorWork::Hunt);if(I<0){Step=30;break;}   // Into the ring, then defenders fall there.
        Stand(M->Site(I)+FVector(-260,0,0),M->Site(I)+FVector(300,0,100));Go(1.3f);break;}
    case 15:{const int32 I=FindSite(EOperatorWork::Hunt);
        if(GS->Built[I]&&FParse::Param(FCommandLine::Get(),TEXT("OperatorTrap"))){bool Smoke=false;for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)Smoke|=It->Kind==AOperatorGrenade::Smoke&&It->Gone>0;Check(TEXT("smoke trap goes off"),Smoke);Shoot(TEXT("48-smoke-trap"));}
        Me->bKit=true;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team!=PS->Team){It->TeleportTo(M->Grid.Snap(M->Site(I)+FVector(200,200,0))+FVector(0,0,95),FRotator::ZeroRotator);break;}
        PS->Plan.Spotted.Reset();PS->Plan.SpottedAt=-100;Part=0;Step=60;At=Now+1.4f;break;}
    case 60:{const int32 I=FindSite(EOperatorWork::Hunt);Check(TEXT("a kit shows who is on the site"),P.Spotted.Num()>0);
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team!=PS->Team&&FVector::Dist2D(It->GetActorLocation(),M->Site(I))<600){It->bKit=true;It->SetCanBeDamaged(true);It->TakeDamage(500,FDamageEvent(),this,Me);break;}
        Step=61;At=Now+.4f;break;}
    case 61:Check(TEXT("a defender's kit spares the first"),GS->Capture[FindSite(EOperatorWork::Hunt)]==0);Step=16;At=Now+.1f;break;
    case 16:{const int32 I=FindSite(EOperatorWork::Hunt),Need=OC::GoalAt(0,Job,I).Need;
        if(Part<Need){for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team!=PS->Team){It->TeleportTo(M->Grid.Snap(M->Site(I)+FVector(200,120-Part*90,0))+FVector(0,0,95),FRotator::ZeroRotator);It->SetCanBeDamaged(true);It->TakeDamage(500,FDamageEvent(),this,Me);break;}
            ++Part;if(Part==Need-1){At=Now+.4f;break;}At=Now+.3f;if(Part==Need)At=Now+.6f;break;}
        Check(TEXT("a cleared site wins the round"),GS->Phase==EOperatorPhase::Over&&GS->Winner==PS->Team&&GS->Reason.Contains(TEXT("cleared")));Shoot(TEXT("49-cleared"));Step=30;At=Now+.5f;break;}
    // Defending: the spotter, and money for keeping them out.
    case 20:if(Person!=OC::Spotter){Step=30;break;}if(P.SpottedAt<0){if(GS->Left()<20){Check(TEXT("spotter calls out"),false);Step=30;}break;}Check(TEXT("spotter calls out"),P.Spotted.Num()>0);Shoot(TEXT("50-spotter"));Step=30;At=Now+.5f;break;
    case 30:Step=31;At=Now+.3f;break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);At=1e9f;ConsoleCommand(TEXT("quit"));
    }
#endif
}

void AOperatorController::LootTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorLoot=<folder> uses the knife on someone, then takes the gun they leave behind.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorLoot="),CheckFolder);if(!Wanted)return;
    static int32 Step=0,Good=0,Bad=0;static float At=0;const float Now=GetWorld()->GetTimeSeconds();static TWeakObjectPtr<AOperatorCharacter> Foe;static FVector Home;static FIntPoint Mine,Side;
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    if(!GS||!M||!PS||!Me||Now<At)return;
    using namespace OperatorArmory;auto* G=Me->Gun.Get();Me->DisableInput(this);
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};
    auto Stand=[&](float Yaw){if(Foe.IsValid())Foe->TeleportTo(Home+FVector(105,0,0),FRotator(0,Yaw,0),false,true);Me->TeleportTo(Home,FRotator::ZeroRotator,false,true);SetControlRotation(FRotator(-8,0,0));};
    auto OnGround=[&](uint8 Item){int32 N=0;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)N+=It->Kind==AOperatorItem::Gun&&It->Site==Item;return N;};
    auto Stab=[&]{FVector2D Kick;G->BotShoot(FRotator(-8,0,0).Vector(),Kick);};   // Its result only means something for bots.
    switch(Step){
    case 0:if(!IsPlanning())break;PlanKey(300);Go(.3f);break;
    case 1:if(GS->Phase!=EOperatorPhase::Live)break;Home=Me->GetActorLocation();
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){if(*It!=Me){if(It->Controller)It->Controller->SetActorTickEnabled(false);It->GetCharacterMovement()->DisableMovement();}It->Armor=0;if(!Foe.IsValid()&&It->Team==1-PS->Team&&It->IsAlive())Foe=*It;}
        if(!Foe.IsValid()){Check(TEXT("someone to stab"),false);Step=99;break;}
        G->Give(M4,P250);PS->Own[0]=M4;PS->Own[1]=P250;Foe->Gun->Give(Ak,Free(GS->Attack!=PS->Team));G->Swap(2);Stand(180);Go(.6f);break;
    case 2:Check(TEXT("knife in hand"),G->InHand()==2&&G->IsBlade());Check(TEXT("knife is the fastest"),G->Weapon()->RunSpeed>Gun(Glock)->RunSpeed&&G->Weapon()->RunSpeed>Gun(Scout)->RunSpeed);Shoot(TEXT("30-knife"));Go(.3f);break;
    case 3:{const float Was=Foe->Health;Check(TEXT("a stab lands"),(Stab(),Foe->IsAlive()&&FMath::IsNearlyEqual(Was-Foe->Health,45,1)));Go(.12f);break;}
    case 4:Shoot(TEXT("31-stab"));Go(1);break;
    case 5:if(Foe.IsValid())Foe->TeleportTo(Home+FVector(400,0,0),FRotator(0,180,0),false,true);{const float Was=Foe->Health;Stab();Check(TEXT("out of reach"),Foe->Health==Was);}Go(1);break;
    case 6:Stand(0);Foe->Health=100;Go(.3f);break;
    case 7:Check(TEXT("in the back kills"),(Stab(),!Foe->IsAlive()));Check(TEXT("they leave their rifle, not the free pistol"),OnGround(Ak)==1&&OnGround(Glock)+OnGround(Usp)==0);Go(1);break;
    case 8:Me->TeleportTo(Home+FVector(110,0,0),FRotator::ZeroRotator,false,true);SetControlRotation(FRotator(-50,0,0));Go(.4f);break;
    case 9:Check(TEXT("offered"),M->GunFor(Me)&&M->GunFor(Me)->Site==Ak);Check(TEXT("prompt"),Me->Prompt==EOperatorUse::TakeGun);Shoot(TEXT("32-gun-on-the-ground"));Go(.3f);break;
    case 10:Mine=G->AmmoIn(0);Side=G->AmmoIn(1);if(auto* Item=M->GunFor(Me))Item->Rounds=FIntPoint(7,31);Me->SetUsing(true);Go(1.2f);break;
    case 11:{Me->SetUsing(false);Check(TEXT("taken with the rounds left in it"),G->Held(0)==Ak&&G->InHand()==0&&G->AmmoIn(0)==FIntPoint(7,31)&&PS->Own[0]==Ak);Check(TEXT("pistol untouched"),G->Held(1)==P250&&G->AmmoIn(1)==Side);
        bool Kept=false;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)Kept|=It->Kind==AOperatorItem::Gun&&It->Site==M4&&It->Rounds==Mine;Check(TEXT("own rifle left in its place"),Kept&&OnGround(Ak)==0);Go(.6f);break;}
    case 12:Shoot(TEXT("33-swapped"));Go(.3f);break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);At=1e9f;ConsoleCommand(TEXT("quit"));
    }
#endif
}

/** For Tools/CheckLobby.ps1: one of several people on a server. It gets ready, asks for something from the bank, and may walk out of the round. */
void AOperatorController::GuestTour(){
#if !UE_BUILD_SHIPPING
    static FString Does;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorGuest="),Does);if(!Wanted)return;
    static int32 Asked=0,Answered=0;static float LiveAt=-1;const float Now=GetWorld()->GetTimeSeconds();
    auto* GS=GetWorld()->GetGameState<AOperatorState>();const auto* PS=GetPlayerState<AOperatorPlayer>();if(!GS||!PS)return;
    // With -OperatorShots=<folder> this one has a window, and photographs what only happens in company.
    static const bool Looks=FParse::Value(FCommandLine::Get(),TEXT("OperatorShots="),CheckFolder);static int32 Seen=0;static float Since=-1;
    if(Looks){
        const int32 Here=GS->Phase==EOperatorPhase::Waiting&&GS->PlayerArray.Num()>2?1:IsPlanning()&&PS->Plan.RequestId>0?2:GS->bLocked&&bShopOpen?4:0;
        if(!Here||(Seen&Here))Since=-1;else if(Since<0)Since=Now;else if(Now-Since>1){Seen|=Here;Shoot(Here==1?TEXT("lobby"):Here==2?TEXT("asked"):TEXT("shop"));}
    }
    if(GS->Phase==EOperatorPhase::Waiting&&GS->bLobby&&!PS->bReady&&Does.Contains(TEXT("ready"))){ServerReady();return;}
    if(Does.Contains(TEXT("ask"))&&IsPlanning()&&GS->Left()<13&&!(PS->Plan.Bought&(1<<OperatorContracts::Wiretap))){
        // Whoever asks first owns the request. The other one answers it, once.
        if(!PS->Plan.RequestId){if(Asked!=GS->Round){Asked=GS->Round;ServerBuy(OperatorContracts::Wiretap);}}
        else if(PS->Plan.RequestId!=Answered&&PS->Plan.RequestText.Contains(TEXT("Approve"))){Answered=PS->Plan.RequestId;ServerRespond(Answered);}
    }
    if(GS->Phase!=EOperatorPhase::Live)LiveAt=-1;else if(LiveAt<0)LiveAt=Now;
    if(Does.Contains(TEXT("flag"))){   // For Tools/CheckFlag.ps1: everything about the two devices that reached this machine, each time it changes.
        FString Line=FString::Printf(TEXT("attacker=%d phase=%d told=%d fuse=%d,%d signals=%d,%d gone=%d last=%d devices="),PS->Team==GS->Attack,int32(GS->Phase),PS->Plan.DecoyDevice!=nullptr,int32(GS->FuseSite),GS->FuseEnds>0,GS->SignalUntil[0]>0,GS->SignalUntil[1]>0,GS->bDecoyGone,GS->bLastPush);
        TArray<FString> Each;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Bomb)Each.Add(FString::Printf(TEXT("[carried=%d planted=%d site=%d down=%d home=%d open=%d pool=%d facing=%.0f children=%d]"),
            It->Carrier!=nullptr,It->bPlanted,It->bPlanted?int32(It->Site):-1,!It->Carrier&&It->At.Z>-500,It->bHome,It->bOpen,int32(It->Pool),It->Facing,It->GetComponents().Num()));
        Each.Sort();Line+=FString::Join(Each,TEXT(""));   // Sorted, so that only a difference between them shows, not which came first.
        static FString Last;static int32 Shots=0;static float ShootAt=-1;static bool Working=false;const auto* C=Cast<AOperatorCharacter>(GetPawn());
        if(Line!=Last){Last=Line;UE_LOG(LogTemp,Display,TEXT("OPERATOR_FLAGVIEW %s"),*Line);ShootAt=Now+1;}
        const bool Busy=C&&(C->Prompt==EOperatorUse::PlantBomb||C->Prompt==EOperatorUse::Defuse)&&C->PromptPart>=20;
        if(Looks&&((ShootAt>0&&Now>=ShootAt)||(Busy&&!Working))){ShootAt=-1;Shoot(*FString::Printf(TEXT("%02d-%s-phase%d%s"),Shots++,PS->Team==GS->Attack?TEXT("attack"):TEXT("defend"),int32(GS->Phase),Busy?TEXT("-working"):TEXT("")));}
        Working=Busy;
    }
    if(Does.Contains(TEXT("relay"))){   // For Tools/CheckRelay.ps1: what this machine is told, and as a defender the keys that go with each hold.
        auto* C=Cast<AOperatorCharacter>(GetPawn());const bool Att=PS->Team==GS->Attack;
        const FString Line=FString::Printf(TEXT("attacker=%d phase=%d fuse=%d,%.3f relay=%d,%.3f"),Att,int32(GS->Phase),int32(GS->FuseSite),GS->FuseEnds,int32(GS->RelaySite),GS->RelayEnds);
        // The server's clock as this machine has it, against the one clock they share.
        static FString Last;if(Line!=Last){Last=Line;UE_LOG(LogTemp,Display,TEXT("OPERATOR_RELAYVIEW %s clock=%.3f"),*Line,GS->GetServerWorldTimeSeconds()-FPlatformTime::Seconds());}
        static int32 Shots=0,Try=0,Runs=0;static float Offered=-1,HeldAt=-1,RunAt=-1;static bool Shot=false,Idle=false,Pressed=false;
        auto Snap=[&](const TCHAR* What){if(Looks)Shoot(*FString::Printf(TEXT("%02d-%s-%s"),Shots++,Att?TEXT("attack"):TEXT("defend"),What));};
        if(GS->RelayEnds>0){if(RunAt<0){RunAt=Now;Shot=false;++Runs;}if(Runs==2)bScoreboard=Now-RunAt>1.5f&&Now-RunAt<1.9f;
            if(!Shot&&Now-RunAt>1.2f){Shot=true;Snap(*FString::Printf(TEXT("hold%d"),Runs));}
            static bool Dusk=false;if(!Dusk&&GS->Dark()>.95f&&Now-RunAt>.5f){Dusk=true;Snap(TEXT("blackout"));}
            static bool Board=false;if(Runs==2&&!Board&&Now-RunAt>1.7f){Board=true;Snap(TEXT("scoreboard"));}
        }else{RunAt=-1;bScoreboard=false;if(GS->RelaySite>=0&&!Idle&&Now-LiveAt>1){static float From=Now;if(Now-From>.8f){Idle=true;Snap(TEXT("idle"));}}}
        if(!Att&&C){
            const bool Offer=C->IsAlive()&&C->Prompt==EOperatorUse::RemoteDefuse;
            if(HeldAt<0){
                if(!Offer)Offered=-1;else if(Offered<0)Offered=Now;
                else if(Now-Offered>1.2f){++Try;HeldAt=Now;Pressed=false;C->SetUsing(false);C->SetUsing(true);}
            }else{
                const float Held=Now-HeldAt;bool End=!C->IsAlive();
                if(Try==1&&Held>2){if(!Pressed){Pressed=true;C->Gun->Press();}else{C->Gun->Release();End=Held>2.4f;}}
                if(Try==2&&Held>2){C->SetUsing(false);End=true;}
                if(Try==3&&Held>2.5f){C->AddMovementInput((C->GetActorLocation()-FVector(GS->SiteAt[GS->RelaySite>0])).GetSafeNormal2D(),1,true);End=Held>3.5f;}
                if(Try==5&&Held>5&&Does.Contains(TEXT("quit"))){ConsoleCommand(TEXT("quit"));return;}
                if(End){HeldAt=Offered=-1;C->SetUsing(false);}
            }
        }
    }
    if(Does.Contains(TEXT("bearer"))&&GS->Phase==EOperatorPhase::Live&&Now-LiveAt>4)   // Only whoever carries the bomb walks out.
        for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Bomb&&It->Carrier&&It->Carrier==GetPawn())ConsoleCommand(TEXT("quit"));
    if(Does.Contains(TEXT("vip"))&&GS->Phase==EOperatorPhase::Live&&GS->Round==1&&Now-LiveAt>4&&GetPawn()&&PS->Plan.Vip==GetPawn())ConsoleCommand(TEXT("quit"));   // Or the VIP.
#endif
}
void AOperatorController::RuleTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorRules=<folder> tries the rules people argue about. -OperatorJob=8: hands, walls, the clock, the fuse and late damage on a bomb.
    // 0: a trophy carrier's guns. 9, and 41 with the sites the other way round: finishing one job with the other site's bomb ticking.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorRules="),CheckFolder);if(!Wanted)return;
    static int32 Step=0,Good=0,Bad=0,Had=0,Cuts=0;static float At=0,From=0;const float Now=GetWorld()->GetTimeSeconds();static TWeakObjectPtr<AOperatorCharacter> Foe;static TWeakObjectPtr<AOperatorItem> At_;static FVector In,Out;static FIntPoint Mine;
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    if(!GS||!M||!PS||!Me||Now<At)return;
    using namespace OperatorArmory;namespace OC=OperatorContracts;Me->DisableInput(this);auto* G=Me->Gun.Get();
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};auto Jump=[&](int32 To,float Wait){Step=To;At=Now+Wait;};
    auto Put=[&](AOperatorCharacter* C,const FVector& Feet){C->TeleportTo(Feet+FVector(0,0,95),FRotator::ZeroRotator,false,true);C->GetCharacterMovement()->StopMovementImmediately();};
    auto Thing=[&](uint8 Kind,int32 Site){AOperatorItem* K=nullptr;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==Kind&&(Site<0||It->Site==Site)&&!It->IsActorBeingDestroyed())K=*It;return K;};
    auto Lying=[&](uint8 Item){int32 N=0;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)N+=It->Kind==AOperatorItem::Gun&&It->Site==Item&&!It->IsActorBeingDestroyed();return N;};
    auto Again=[&]{Me->SetUsing(false);Me->SetUsing(true);};
    // In the ring, wherever this round's setup leaves room. Tall stacks have a crate right beside the middle.
    auto Stand=[&](int32 I){const FVector C=M->Site(I);for(int32 K=0;K<16;++K){const FVector P=C+FRotator(0,180+K*22.5f,0).RotateVector(FVector(140,0,0));if(M->Grid.Free(P))return M->Grid.Snap(P);}return C;};
    auto Work=[&](int32 I){return OC::GoalAt(0,PS->Plan.Job,I).Work;};
    const FVector Away(M->Grid.Snap(FVector(GS->SiteAt[0])*FVector(.2f,.2f,0)));const int32 CutSite=Work(1)==EOperatorWork::Cut?1:0;
    switch(Step){
    case 0:if(!IsPlanning())break;M->Grant(PS->Team,20000);PlanKey(300);Go(.3f);break;
    case 1:if(!GS->bLocked)break;M->Purchase(PS,Ak);M->Purchase(PS,Flash);Go(0);break;
    case 2:if(GS->Phase!=EOperatorPhase::Live)break;GS->EndsAt+=200;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){It->bKit=false;if(*It==Me)continue;if(It->Controller)It->Controller->SetActorTickEnabled(false);It->GetCharacterMovement()->StopMovementImmediately();It->SetUsing(false);if(It->Team==1-PS->Team)Foe=*It;}
        Me->SetCanBeDamaged(false);Foe->SetCanBeDamaged(false);   // Some setups bring a sentry gun or a trap.
        Check(TEXT("rifle in hand"),G->Held(0)==Ak);
        if(Work(0)==EOperatorWork::Carry){Put(Me,FVector(Thing(AOperatorItem::Trophy,0)->At)-FVector(80,0,0));Jump(40,.6f);break;}
        if(Work(0)!=Work(1)){Put(Me,Stand(1-CutSite));Jump(60,.6f);break;}
        Put(Me,Stand(0));Go(.6f);break;
    // Hands: each of these has to start the plant over.
    case 3:Me->SetUsing(true);Go(1.2f);break;
    case 4:{Check(FString::Printf(TEXT("planting, %d %%"),Me->PromptPart),Me->Prompt==EOperatorUse::PlantBomb&&Me->PromptPart>=20);FVector2D Kick;G->BotShoot(FVector(1,0,.2f).GetSafeNormal(),Kick);Go(.12f);break;}
    case 5:Check(FString::Printf(TEXT("a shot starts it over, %d %%"),Me->PromptPart),Me->PromptPart<8&&!Me->IsUsing());Again();Go(1.3f);break;
    case 6:Check(TEXT("planting again"),Me->PromptPart>=20);G->Reload();Go(.4f);break;
    case 7:Check(FString::Printf(TEXT("so does reloading, %d %%"),Me->PromptPart),G->IsReloading()&&Me->PromptPart<8&&!Me->IsUsing());Go(4);break;
    case 8:{static bool Pressed=false;if(!Pressed){Pressed=true;Check(TEXT("nothing resumes without a new press"),Me->PromptPart<8);Again();At=Now+1.2f;break;}
        Check(TEXT("planting again after the reload"),Me->PromptPart>=20&&GS->FuseSite<0);Again();Go(.12f);break;}
    case 9:Check(FString::Printf(TEXT("so does letting go for a moment, %d %%"),Me->PromptPart),Me->PromptPart<12&&GS->FuseSite<0);Go(1.2f);break;
    case 10:Me->ReadyNade(0);Go(.3f);break;
    case 11:Check(FString::Printf(TEXT("so does a grenade in hand, %d %%"),Me->PromptPart),Me->NadeAim>=0&&Me->PromptPart<8);Me->PutNadeAway();Me->SetUsing(false);Go(.6f);break;
    // A gun on the other side of a thin wall, then the same gun at the same distance in the open.
    case 12:{bool Found=false;const FVector Mid=FVector(GS->SiteAt[0])*.5f+FVector(GS->SiteAt[1])*.5f;const float Far=FVector::Dist2D(FVector(GS->SiteAt[0]),FVector(GS->SiteAt[1]))/2+1500;
        for(float X=-Far;X<Far&&!Found;X+=50)for(float Y=-Far;Y<Far&&!Found;Y+=50)for(const FVector& Way:{FVector(118,0,0),FVector(0,118,0)}){
            const FVector P(Mid.X+X,Mid.Y+Y,0),Q=P+Way,R=P-Way;if(!M->Grid.Free(P)||!M->Grid.Free(Q)||!M->Grid.Free(R))continue;
            const FVector A=M->Grid.Snap(P),B=M->Grid.Snap(Q),C=M->Grid.Snap(R);if(FVector::Dist2D(A,B)>126||FVector::Dist2D(A,C)>126||FMath::Abs(A.Z-B.Z)>5||FMath::Abs(A.Z-C.Z)>5)continue;
            auto Shut=[&](const FVector& To){int32 N=0;for(float Z:{25.f,70.f,115.f}){FHitResult H;N+=GetWorld()->LineTraceSingleByObjectType(H,To+FVector(0,0,Me->StandingEye),A+FVector(0,0,Z),FCollisionObjectQueryParams(ECC_WorldStatic));}return N;};
            if(Shut(B)==3&&Shut(C)==0){In=A;Out=B;From=0;Found=true;break;}}
        Check(TEXT("a thin wall to try"),Found);if(!Found){Jump(16,0);break;}
        Put(Foe.Get(),In);Go(.3f);break;}
    case 13:{G->Halt();for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Gun)Had=1;
        Foe->Gun->Put(0,M4,FIntPoint(30,90));Foe->SetActorRotation(FRotator::ZeroRotator);M->DropKey(Foe.Get());auto* Gun=Thing(AOperatorItem::Gun,M4);if(Gun)Gun->At=In;Put(Foe.Get(),Away);Put(Me,Out);Go(1.4f);break;}
    case 14:Check(TEXT("nothing to take through the wall"),Thing(AOperatorItem::Gun,M4)&&!M->GunFor(Me)&&Me->Prompt!=EOperatorUse::TakeGun);Put(Me,In+(In-Out));Go(.4f);break;
    case 15:Check(TEXT("the same gun, as far away, in the open"),M->GunFor(Me)&&M->GunFor(Me)->Site==M4&&Me->Prompt==EOperatorUse::TakeGun);Go(0);break;
    // The clock runs out in the middle of a plant.
    case 16:Put(Me,Stand(0));Go(.5f);break;
    case 17:Me->SetUsing(true);Go(1.2f);break;
    case 18:GS->EndsAt=float(GS->GetServerWorldTimeSeconds())+.2f;Go(1);break;
    case 19:Check(FString::Printf(TEXT("a plant under way outlives the clock, %d %%"),Me->PromptPart),GS->Phase==EOperatorPhase::Live&&GS->bLastPush);From=Now;Go(0);break;
    case 20:if(GS->FuseSite<0){if(Now-From>5){Check(TEXT("planted in the last push"),false);Step=99;}break;}
        Check(TEXT("planted in the last push"),GS->Phase==EOperatorPhase::Live);Me->SetUsing(false);Put(Me,Away);if(auto* B=Thing(AOperatorItem::Bomb,-1))Put(Foe.Get(),FVector(B->At)-FVector(70,0,0));Go(.5f);break;
    // Ten seconds of work with 9.95 on the fuse.
    case 21:Foe->SetUsing(true);GS->FuseEnds=float(GS->GetServerWorldTimeSeconds())+OC::DefuseBare-.05f;Had=Me->Armor;Go(1);break;
    case 22:if(GS->Phase==EOperatorPhase::Live){if(GS->Left()<=0&&GS->GetServerWorldTimeSeconds()>GS->FuseEnds+2){Check(TEXT("the round ended"),false);Step=99;}break;}
        Check(FString::Printf(TEXT("a defuse 0.05 s too late loses: %s"),*GS->Reason),GS->Winner==GS->Attack&&GS->Reason.Contains(TEXT("blown up")));Me->SetCanBeDamaged(true);{const float Was=Me->Health;
        Check(TEXT("nobody is hurt once it is decided"),Me->IsAlive()&&Me->CanBeDamaged()&&Me->TakeDamage(500,FDamageEvent(),Foe.IsValid()?Foe->GetController():nullptr,Foe.Get())==0&&Me->Health==Was&&G->Held(0)==Ak);}Step=99;break;
    // A trophy carrier's guns: the rifle is kept on the ground, a pistol comes along, and nothing doubles or vanishes.
    case 40:Me->SetUsing(true);Go(2.6f);break;
    case 41:Me->SetUsing(false);Check(TEXT("trophy lifted"),Me->bHauling);Mine=G->AmmoIn(0);M->DropKey(Me);Go(.3f);break;
    case 42:Check(TEXT("rifle laid down"),Me->bUnarmed&&Lying(Ak)==1);
        Foe->Gun->Put(0,None,FIntPoint::ZeroValue);Foe->Gun->Put(1,P250,FIntPoint(7,11));Put(Foe.Get(),M->Grid.Snap(M->Feet(Me)-FVector(260,0,0)));M->DropKey(Foe.Get());Go(1.4f);break;
    case 43:{auto* Gun=Thing(AOperatorItem::Gun,P250);Check(TEXT("a pistol on the ground"),Gun!=nullptr);Put(Foe.Get(),Away);if(!Gun){Step=99;break;}Put(Me,FVector(Gun->At)-FVector(15,0,0));Go(.4f);break;}
    case 44:Me->SetUsing(true);Go(.8f);break;
    case 45:Me->SetUsing(false);Check(TEXT("pistol taken, with its rounds"),!Me->bUnarmed&&G->Held(1)==P250&&G->AmmoIn(1)==FIntPoint(7,11)&&Lying(P250)==0);
        Check(TEXT("one rifle, and it is on the ground"),!G->HasMain()&&Lying(Ak)==1&&Thing(AOperatorItem::Gun,Ak)->Rounds==Mine);
        M->DropKey(Me);M->DropKey(Me);Go(.4f);break;   // The pistol down, then the trophy.
    case 46:Check(TEXT("trophy put down"),!Me->bHauling);if(auto* Gun=Thing(AOperatorItem::Gun,Ak))Put(Me,FVector(Gun->At)-FVector(15,0,0));if(auto* T=Thing(AOperatorItem::Trophy,GS->Loose))Put(Foe.Get(),FVector(T->At));Go(.4f);break;
    case 47:Me->SetUsing(true);Go(.8f);break;
    case 48:Me->SetUsing(false);Check(TEXT("rifle back, with its rounds"),G->Held(0)==Ak&&G->AmmoIn(0)==Mine&&Lying(Ak)==0);
        Check(TEXT("one pistol, one place"),(G->Held(1)==P250)+Lying(P250)==1);Go(1);break;
    // The clock again, this time letting go.
    case 49:Check(TEXT("a defender brings the trophy back"),GS->Loose<0);Put(Foe.Get(),Away);if(auto* T=Thing(AOperatorItem::Trophy,0))Put(Me,FVector(T->At)-FVector(80,0,0));Go(.6f);break;
    case 50:Me->SetUsing(true);GS->EndsAt=float(GS->GetServerWorldTimeSeconds())+.3f;Go(.7f);break;
    case 51:Check(TEXT("lifting outlives the clock"),GS->Phase==EOperatorPhase::Live&&GS->bLastPush);Me->SetUsing(false);Go(.3f);break;
    case 52:Check(FString::Printf(TEXT("letting go ends it: %s"),*GS->Reason),GS->Phase!=EOperatorPhase::Live&&GS->Winner!=GS->Attack&&GS->Reason==TEXT("Last push stopped"));Step=99;break;
    // Bomb at one site, power at the other.
    case 60:Me->SetUsing(true);From=Now;Go(0);break;
    case 61:if(GS->FuseSite<0){if(Now-From>10){Check(TEXT("planted"),false);Step=99;}break;}Me->SetUsing(false);Check(TEXT("bomb ticking at the other site"),GS->FuseSite==1-CutSite);Had=PS->Plan.Bank;Cuts=0;Go(.2f);break;
    case 62:{AOperatorItem* Box=nullptr;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::FuseBox&&It->Site==CutSite&&It->bOpen)Box=*It;
        if(!Box||Cuts>=3){Check(FString::Printf(TEXT("three boxes to cut, %d done"),Cuts),false);Step=99;break;}
        bool Stood=false;for(int32 I=0;I<8&&!Stood;++I){const FVector P=FVector(Box->At)+FRotator(0,I*45.f,0).RotateVector(FVector(95,0,0));FHitResult H;
            if(M->Grid.Free(P)&&!GetWorld()->LineTraceSingleByObjectType(H,M->Grid.Snap(P)+FVector(0,0,Me->StandingEye),FVector(Box->At)+FVector(0,0,115),FCollisionObjectQueryParams(ECC_WorldStatic))){Put(Me,M->Grid.Snap(P));Stood=true;}}
        At_=Box;Check(TEXT("a fuse box somebody can stand at"),Stood);Go(.4f);break;}
    case 63:Me->SetUsing(true);From=Now;Go(0);break;
    case 64:{const float Arm=OC::GoalAt(0,PS->Plan.Job,CutSite).Arm*M->Drag();if(GS->Phase==EOperatorPhase::Live&&At_.IsValid()&&At_->bOpen&&Now-From<Arm+1.5f)break;
        Check(FString::Printf(TEXT("cut in %.2f, expected %.2f (prompt %d, %d %%, %.0f cm off, %.0f up)"),Now-From,Arm,int32(Me->Prompt),Me->PromptPart,At_.IsValid()?FVector::Dist2D(At_->At,M->Feet(Me)):-1,At_.IsValid()?M->Feet(Me).Z-At_->At.Z:0),FMath::Abs(Now-From-Arm)<.35f);}
        Me->SetUsing(false);++Cuts;if(GS->Phase==EOperatorPhase::Live){Jump(62,.2f);break;}
        {const int32 Want=FMath::Min(40000,Had+OC::GoalAt(0,PS->Plan.Job,CutSite).Pay);
        Check(FString::Printf(TEXT("%s: bank %d, expected %d"),*GS->Reason,PS->Plan.Bank,Want),GS->Winner==GS->Attack&&GS->Reason.Contains(TEXT("Power cut"))&&PS->Plan.Bank==Want);}Step=99;break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);At=1e9f;ConsoleCommand(TEXT("quit"));
    }
#endif
}
void AOperatorController::KitTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorKit=<folder> measures what a kit does. With -OperatorJob=8 on the bomb, with 24 on a hold.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorKit="),CheckFolder);if(!Wanted)return;
    static int32 Step=0,Good=0,Bad=0;static float At=0,From=0,Was=0,Bare=0;const float Now=GetWorld()->GetTimeSeconds();static TWeakObjectPtr<AOperatorCharacter> Foe;
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    if(!GS||!M||!PS||!Me||Now<At)return;
    using namespace OperatorArmory;namespace OC=OperatorContracts;Me->DisableInput(this);
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    auto Near=[&](const TCHAR* What,float Got,float Want,float Off){Check(FString::Printf(TEXT("%s: %.2f, expected %.2f"),What,Got,Want),FMath::Abs(Got-Want)<=Off);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};
    auto Put=[&](AOperatorCharacter* C,const FVector& Feet){C->TeleportTo(Feet+FVector(0,0,95),FRotator::ZeroRotator,false,true);C->GetCharacterMovement()->StopMovementImmediately();};
    auto Bag=[&]{AOperatorItem* K=nullptr;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Kit&&!It->IsActorBeingDestroyed())K=*It;return K;};
    const FVector Ring=M->Site(0)+FVector(-150,0,0),Away(M->Grid.Snap(FVector(GS->SiteAt[0])*FVector(.2f,.2f,0)));
    switch(Step){
    case 0:if(!IsPlanning())break;M->Grant(PS->Team,20000);PlanKey(300);Go(.3f);break;
    case 1:{if(!GS->bLocked)break;const int32 Had=PS->Plan.Wallet;
        Check(TEXT("kit bought"),M->Purchase(PS,Toolkit)&&Me->bKit&&PS->Plan.Wallet==Had-KitPrice);Check(TEXT("kit handed back"),M->Purchase(PS,Toolkit)&&!Me->bKit&&PS->Plan.Wallet==Had);
        M->Purchase(PS,Toolkit);Go(.4f);break;}
    case 2:Shoot(TEXT("60-shop"));Go(.3f);break;
    case 3:if(GS->Phase!=EOperatorPhase::Live)break;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){It->bKit=false;if(*It==Me)continue;if(It->Controller)It->Controller->SetActorTickEnabled(false);It->GetCharacterMovement()->StopMovementImmediately();It->SetUsing(false);if(It->Team==1-PS->Team)Foe=*It;}
        // Someone with a kit falls, and I walk over what they leave.
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==1-PS->Team&&*It!=Foe.Get()&&It->IsAlive()){It->bKit=true;It->TakeDamage(500,FDamageEvent(),nullptr,nullptr);Check(TEXT("the fallen lose their kit"),!It->bKit);break;}
        Check(TEXT("and leave it on the ground"),Bag()!=nullptr);
        if(auto* K=Bag()){const FVector P(K->At);Put(Me,P-FVector(190,0,0));SetControlRotation(FRotator(-38,0,0));}Go(.8f);break;
    case 4:Shoot(TEXT("61-kit-on-the-ground"));Go(.3f);break;
    case 5:Check(TEXT("not from two metres off"),!Me->bKit);if(auto* K=Bag())Put(Me,FVector(K->At));Go(.4f);break;
    case 6:Check(TEXT("walking over it takes it"),Me->bKit&&!Bag());Me->bKit=false;Put(Me,Ring);Go(.5f);if(OC::GoalAt(0,PS->Plan.Job,0).Work!=EOperatorWork::Plant){Step=21;break;}Me->SetUsing(true);From=Now;break;
    case 7:if(Me->Prompt==EOperatorUse::PlantBomb&&Me->PromptPart>=50){Near(TEXT("half a plant, no kit"),Now-From,OC::GoalAt(0,PS->Plan.Job,0).Arm/2,.35f);Me->SetUsing(false);Me->bKit=true;Go(.3f);}break;
    case 8:Me->SetUsing(true);From=Now;Go(0);break;
    case 9:if(GS->FuseSite>=0){Near(TEXT("plant with a kit"),Now-From,OC::GoalAt(0,PS->Plan.Job,0).Arm*.6f,.35f);Near(TEXT("fuse"),GS->FuseEnds-float(GS->GetServerWorldTimeSeconds()),OC::Fuse,.3f);Me->SetUsing(false);Put(Me,Away);Go(.2f);}else if(Now-From>12){Check(TEXT("planted"),false);Step=99;}break;
    case 10:for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Bomb&&Foe.IsValid())Put(Foe.Get(),FVector(It->At)-FVector(70,0,0));Go(.5f);break;
    case 11:Foe->SetUsing(true);From=Now;SetViewTarget(Foe.Get());TourStep=1;Go(5.6f);break;
    case 12:Check(TEXT("no kit: not done after 5.6 s"),GS->Phase==EOperatorPhase::Live&&GS->FuseSite>=0);Near(TEXT("part of a bare defuse"),Foe->PromptPart/100.f,5.5f/OC::DefuseBare,.06f);Shoot(TEXT("62-defuse-bare"));Go(.3f);break;
    case 13:Foe->SetUsing(false);Foe->bKit=true;Go(.4f);break;
    case 14:Foe->SetUsing(true);From=Now;Go(2);break;
    case 15:Shoot(TEXT("63-defuse-kit"));Go(.1f);break;
    case 16:if(GS->Phase!=EOperatorPhase::Live){Near(TEXT("defuse with a kit"),Now-From,OC::DefuseKit,.35f);Check(TEXT("defenders win"),GS->Reason==TEXT("Bomb defused")&&GS->Winner!=GS->Attack);Step=99;}else if(Now-From>7){Check(TEXT("defused"),false);Step=99;}break;
    // A plain hold: how fast it fills and drains, with and without.
    case 21:Was=GS->Capture[0];Go(3);break;
    case 22:Bare=GS->Capture[0]-Was;Me->bKit=true;Was=GS->Capture[0];Go(3);break;
    case 23:Near(TEXT("a hold fills faster"),(GS->Capture[0]-Was)/FMath::Max(1.f,Bare),1.25f,.12f);Shoot(TEXT("64-hold"));Put(Me,Away);Put(Foe.Get(),Ring);Go(.3f);break;
    case 24:Was=GS->Capture[0];Go(1);break;
    case 25:Bare=Was-GS->Capture[0];Foe->bKit=true;Was=GS->Capture[0];Go(1);break;
    case 26:Near(TEXT("defenders take it back faster"),(Was-GS->Capture[0])/FMath::Max(1.f,Bare),2,.35f);Step=99;break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);At=1e9f;ConsoleCommand(TEXT("quit"));
    }
#endif
}


void AOperatorController::MidTour(){
#if !UE_BUILD_SHIPPING
    // -OperatorMid=<folder> photographs mid from every way in, and all of Customs.
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorMid="),CheckFolder);if(!Wanted)return;
    static int32 Step=0;static float At=2;static TWeakObjectPtr<ACameraActor> Cam;const float Now=GetWorld()->GetTimeSeconds();
    if(Now<At||!GetPawn())return;
    struct FView{const TCHAR* Name;FVector From,To;};
    static const FView Small[]={
        {TEXT("40-west-gate"),{-1840,-330,164},{0,-200,120}},{TEXT("41-inside-the-gate"),{-1080,-300,164},{100,-250,130}},{TEXT("42-ramp"),{-1150,390,164},{-300,390,200}},{TEXT("43-on-the-walkway"),{-700,460,304},{300,440,120}},
        {TEXT("44-room"),{-340,160,164},{200,-60,130}},{TEXT("45-window"),{-60,-60,164},{-400,-500,90}},{TEXT("46-east-gate"),{1040,330,164},{0,150,120}},{TEXT("47-east-half"),{880,400,164},{100,-150,120}},{TEXT("48-from-the-a-link"),{285,900,164},{200,0,120}},{TEXT("49-from-the-b-link"),{-150,-950,164},{-60,0,140}},{TEXT("50-above"),{-1300,-1000,1500},{-150,0,0}}};
    static const FView Large[]={   // Customs, lane by lane, the way each side walks it.
        {TEXT("40-attack-start"),{-4500,0,164},{-3000,0,140}},{TEXT("41-street-to-a"),{-3800,700,164},{-3850,2400,130}},{TEXT("42-a-main"),{-3350,3250,164},{-1900,3300,140}},{TEXT("43-a-main-end"),{-1500,3350,164},{100,3250,140}},
        {TEXT("44-gallery-ramp"),{-1530,2750,164},{-1000,2430,200}},{TEXT("45-gallery"),{-880,2420,364},{300,2500,250}},{TEXT("46-gallery-over-a"),{40,2480,364},{1500,2950,60}},{TEXT("47-mid-gate"),{-2700,250,164},{-1000,100,130}},
        {TEXT("48-mid"),{-1650,-100,164},{600,100,140}},{TEXT("49-mid-deck"),{-1250,790,304},{650,120,150}},{TEXT("49b-mid-from-a"),{300,1400,164},{-600,-300,120}},{TEXT("49c-mid-above"),{-2100,-700,1500},{-100,150,0}},{TEXT("50-window"),{780,190,164},{-900,100,130}},{TEXT("51-office"),{1200,480,164},{700,60,130}},{TEXT("52-pass"),{1580,-230,164},{300,-400,120}},
        {TEXT("53-connector-a"),{-200,620,164},{-150,1600,140}},{TEXT("54-connector-a-door"),{1000,1470,164},{1150,2400,140}},{TEXT("55-connector-b"),{525,-650,164},{560,-1600,130}},{TEXT("56-alley"),{-1520,-650,164},{-1520,-2300,130}},{TEXT("57-alley-end"),{-1200,-2450,164},{400,-2450,130}},
        {TEXT("58-street-to-b"),{-3700,-900,164},{-3850,-2600,130}},{TEXT("59-b-lane"),{-3400,-2650,164},{-1900,-2650,130}},{TEXT("60-hall"),{-2000,-3300,164},{-300,-3400,130}},{TEXT("61-b-from-hall"),{100,-3350,164},{1500,-2900,130}},
        {TEXT("62-court"),{3100,0,164},{2300,300,140}},{TEXT("63-court-to-a"),{2300,800,164},{2500,2300,140}},{TEXT("64-court-to-b"),{2250,-800,164},{2500,-2300,140}},{TEXT("65-a-from-defenders"),{2700,2500,164},{1400,2700,120}},{TEXT("66-b-from-defenders"),{2700,-2500,164},{1400,-2700,120}},{TEXT("67-above"),{-5600,-600,5200},{-300,0,0}}};
    static const FView Town[]={   // Cala.
        {TEXT("40-attack-start"),{-4650,0,164},{-2800,0,160}},{TEXT("41-long"),{-3800,-1900,164},{-2800,-2700,160}},{TEXT("42-long-arch"),{-3150,-2640,164},{-1500,-2700,160}},{TEXT("43-long-end"),{-1700,-3000,164},{1000,-2900,150}},{TEXT("44-a"),{700,-2850,164},{1900,-2700,110}},
        {TEXT("45-mid"),{-1800,0,170},{600,-100,260}},{TEXT("46-mid-east"),{-500,-350,164},{1500,-350,300}},{TEXT("47-short"),{700,-900,164},{665,-2300,150}},{TEXT("48-cafe-arch"),{860,900,164},{900,2200,150}},{TEXT("49-choir"),{-1880,900,230},{-1880,2200,250}},
        {TEXT("50-b-street"),{-3750,1500,164},{-2700,2500,150}},{TEXT("51-bakery"),{-1550,2800,164},{600,2750,150}},{TEXT("52-b"),{900,2750,164},{2200,2550,110}},{TEXT("53-lookout"),{1900,530,182},{-400,0,120}},{TEXT("54-exchange"),{3200,50,164},{1500,0,150}},
        {TEXT("55-fort"),{4500,0,164},{3000,0,160}},{TEXT("56-fort-to-a"),{3050,-1500,164},{2700,-3000,120}},{TEXT("57-fort-to-b"),{3150,1300,164},{2500,1900,130}},{TEXT("58-above"),{-6200,-600,5600},{-300,0,0}}};
    const bool Cala=GetWorld()->GetMapName().Contains(TEXT("Cala")),Big=GetWorld()->GetMapName().Contains(TEXT("Customs"));const TArrayView<const FView> Views=Cala?TArrayView<const FView>(Town):Big?TArrayView<const FView>(Large):TArrayView<const FView>(Small);
    if(!Cam.IsValid()){Cam=GetWorld()->SpawnActor<ACameraActor>();if(GetHUD())GetHUD()->bShowHUD=false;}
    if(Step/2>=Views.Num()){UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=0 fail=0"));At=1e9f;ConsoleCommand(TEXT("quit"));return;}
    FView V=Views[Step/2];TourStep=1;bShopOpen=false;
    if(const auto* GS=GetWorld()->GetGameState<AOperatorState>();Big&&GS)for(FVector* P:{&V.From,&V.To})if(FMath::Abs(P->Y)>1850)P->Y-=FMath::Sign(P->Y)*(2900-GS->SiteAt[0].Y);   // The plan was drawn with the sites further out.
    SetViewTarget(Cam.Get());
    if(Step%2==0){Cam->SetActorLocationAndRotation(V.From,(V.To-V.From).Rotation());At=Now+.5f;}else{Shoot(V.Name);At=Now+.25f;}
    ++Step;
#endif
}

void AOperatorController::Album(){
#if !UE_BUILD_SHIPPING
    // -OperatorAlbum=<folder> photographs every site layout from both teams' side.
    static int32 Step=0;static TWeakObjectPtr<ACameraActor> Cam;auto* GS=GetWorld()->GetGameState<AOperatorState>();const float Now=GetWorld()->GetTimeSeconds();
    if(!HasAuthority()||!GS||GS->Phase==EOperatorPhase::Waiting||Now<TourAt)return;
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorAlbum="),CheckFolder);if(!Wanted)return;
    // First the defenders' own screens.
    static int32 Page=0;
    if(Page==0){++Page;TourAt=Now+.8f;return;}
    if(Page==1){ServerVote(0);++Page;TourAt=Now+.5f;return;}
    if(Page==2){Shoot(TEXT("90-defend-planning"));++Page;return;}
    if(Page==3){if(GS->bLocked){TourStep=-1;++Page;TourAt=Now+1;}return;}
    if(Page==4){Shoot(TEXT("91-defend-contract"));++Page;return;}
    if(Page==5){if(GS->Phase==EOperatorPhase::Live){GetPawn()->SetCanBeDamaged(false);++Page;TourAt=Now+13;}return;}
    if(Page==6){Shoot(TEXT("92-defend-live"));++Page;TourAt=Now+.3f;return;}
    if(!Cam.IsValid()){Cam=GetWorld()->SpawnActor<ACameraActor>();if(GetHUD())GetHUD()->bShowHUD=false;}
    const int32 L=Step/4,I=Step/2%2;TourStep=1;SetViewTarget(Cam.Get());
    if(L>=OperatorContracts::Layouts().Num()){TourAt=1e9f;ConsoleCommand(TEXT("quit"));return;}
    if(Step%2==0){
        GS->SetLayout(L,L);const FVector At(GS->SiteAt[I]);const FVector From=At+(I?FVector(-880,560,190):FVector(-1150,-560,760));
        Cam->SetActorLocationAndRotation(From,(At+FVector(0,0,60)-From).Rotation());TourAt=Now+.35f;
    }else{Shoot(*FString::Printf(TEXT("%02d-%s-%s"),L,OperatorContracts::Layouts()[L].Name,I?TEXT("B"):TEXT("A")));TourAt=Now+.25f;}
    ++Step;
#endif
}
