// What a player sees of a match: score, feed, teammates, spectating.
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Camera/CameraActor.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace {
const FLinearColor BlueInk(.42f,.70f,1.f),OrangeInk(1.f,.60f,.26f),Ink(.95f,.97f,.97f),Dim(.75f,.8f,.82f,.85f);
FLinearColor TeamInk(int32 T){return T==0?BlueInk:T==1?OrangeInk:Ink;}
}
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
void AOperatorHUD::DrawMatch(AOperatorController* PC,const AOperatorState* GS,const TFunctionRef<void(const FString&,float,float,float,FLinearColor,float)>& Text){
    const float W=Canvas->ClipX,H=Canvas->ClipY,S=H/1080.f,X=W/2,Now=GetWorld()->GetTimeSeconds();
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Team=PS?PS->Team:-1;
    const auto* Watched=Cast<AOperatorCharacter>(PC->GetViewTarget());
    int32 Up[2]={0,0},All[2]={0,0};
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        if(It->Team<0)continue;
        ++All[It->Team];Up[It->Team]+=It->IsAlive();
        if(It->Team!=Team||!It->IsAlive()||*It==Watched)continue;
        // A small marker over teammates. Names appear near the crosshair or up close.
        const FVector P=Project(It->Eye()+FVector(0,0,24));if(P.Z<=0)continue;
        const float D=FVector::Dist(It->Eye(),PC->PlayerCameraManager->GetCameraLocation());
        for(int32 I=0;I<4;++I)DrawRect(TeamInk(Team),P.X-(4-I)*S,P.Y+I*1.6f*S,(4-I)*2*S,2*S);
        if(D<700||FVector2D::Distance(FVector2D(P.X,P.Y),FVector2D(X,H/2))<130*S)if(const auto* Who=It->GetPlayerState())Text(Who->GetPlayerName(),P.X,P.Y-22*S,.95f,Ink,.5f);
    }
    DrawRect(FLinearColor(.01f,.015f,.02f,.55f),X-150*S,18*S,300*S,50*S);
    const int32 Left=FMath::CeilToInt(GS->Left());
    Text(GS->Phase==EOperatorPhase::Waiting?FString(TEXT("--")):FString::Printf(TEXT("%d:%02d"),Left/60,Left%60),X,26*S,1.7f,GS->Phase==EOperatorPhase::Live&&Left<=15?FLinearColor(1,.35f,.28f):Ink,.5f);
    Text(FString::FromInt(GS->Blue),X-118*S,24*S,2.f,BlueInk,.5f);Text(FString::FromInt(GS->Orange),X+118*S,24*S,2.f,OrangeInk,.5f);
    for(int32 T=0;T<2;++T)for(int32 I=0;I<All[T];++I){
        FLinearColor C=TeamInk(T);C.A=I<Up[T]?1:.18f;const float Go=(170+I*17)*S;
        DrawRect(C,T?X+Go:X-Go-11*S,30*S,11*S,24*S);
    }
    for(int32 I=0;I<2;++I){
        const TCHAR* Letter=I?TEXT("B"):TEXT("A");const float Part=GS->Capture[I]/100.f;const bool Hot=GS->Taking[I]==1||GS->Taking[I]==2;
        const FLinearColor Site=GS->Taking[I]==2?FLinearColor(1,.85f,.3f):Hot?TeamInk(GS->Attack):Dim;
        FVector P=Project(FVector(GS->SiteAt[I])+FVector(0,0,150));
        if(P.Z>0){Text(Letter,P.X,P.Y-14*S,1.5f,Site,.5f);if(Part>0){DrawRect(FLinearColor(0,0,0,.6f),P.X-31*S,P.Y+21*S,62*S,8*S);DrawRect(Site,P.X-30*S,P.Y+22*S,60*Part*S,6*S);}}
        if(!Hot||Part<=0)continue;
        const float Y=(92+I*46)*S;DrawRect(FLinearColor(.01f,.015f,.02f,.6f),X-150*S,Y,300*S,38*S);DrawRect(FLinearColor(Site.R,Site.G,Site.B,.55f),X-150*S,Y+32*S,300*Part*S,6*S);
        Text(FString::Printf(TEXT("Site %s %s  %d%%"),Letter,GS->Taking[I]==2?TEXT("contested"):TEXT("takeover"),int32(GS->Capture[I])),X,Y+5*S,1.2f,Site,.5f);
    }
    if(GS->bLastPush&&GS->Phase==EOperatorPhase::Live)Text(TEXT("Last push"),X,H*.2f,2.f,FLinearColor(1,.6f,.3f),.5f);
    float Row=60*S;
    for(const auto& K:GS->Feed){
        if(Now-K.At>6)continue;
        float A,B,TH;GetTextSize(K.Down,A,TH,GEngine->GetMediumFont(),1.43f*S);
        const FString Mid=K.bHead?TEXT("  headshot  "):TEXT("  >  ");GetTextSize(Mid,B,TH,GEngine->GetMediumFont(),1.43f*S);
        Text(K.Down,W-40*S,Row,1.1f,TeamInk(K.ByTeam<0?-1:1-K.ByTeam),1);Text(Mid,W-40*S-A,Row,1.1f,Dim,1);Text(K.By,W-40*S-A-B,Row,1.1f,TeamInk(K.ByTeam),1);Row+=32*S;
    }
    FString Big,Small;FLinearColor Tone=Ink;
    if(GS->Phase==EOperatorPhase::Ready){
        Big=FString::Printf(TEXT("Round %d"),GS->Round);Tone=TeamInk(Team);
        Small=Team<0?FString():Team==GS->Attack?FString(TEXT("Attack. Stand on site A or B until it is yours.")):FString(TEXT("Defend. Keep them off both sites."));
        if(GS->Round==ContractMatch::RoundsPerHalf+1)Big+=TEXT("   sides swapped");else if(GS->bOvertime)Big+=TEXT("   overtime");
    }else if(GS->Phase==EOperatorPhase::Over||GS->Phase==EOperatorPhase::Finished){
        Tone=TeamInk(GS->Winner);const TCHAR* Who=GS->Winner==0?TEXT("Blue"):TEXT("Orange");
        Big=GS->Phase==EOperatorPhase::Finished?FString::Printf(TEXT("%s win the match"),Who).Mid(GS->Winner<0?99:0)+(GS->Winner<0?TEXT("Match drawn"):TEXT("")):GS->Winner<0?FString(TEXT("Round drawn")):FString::Printf(TEXT("%s win the round"),Who);Small=GS->Reason;
    }else if(GS->Phase==EOperatorPhase::Waiting)Big=TEXT("Starting");
    else if(!PC->GetPawn())Small=TEXT("You join next round");
    if(!Big.IsEmpty())Text(Big,X,H*.2f,2.6f,Tone,.5f);
    if(!Small.IsEmpty())Text(Small,X,H*.2f+52*S,1.25f,Dim,.5f);
    if(Watched&&Watched!=PC->GetPawn())if(const auto* Who=Watched->GetPlayerState())Text(FString::Printf(TEXT("Watching %s      E next"),*Who->GetPlayerName()),X,H-104*S,1.2f,Ink,.5f);
    if(!PC->bScoreboard&&GS->Phase!=EOperatorPhase::Finished)return;
    DrawRect(FLinearColor(.01f,.015f,.02f,.82f),X-430*S,H*.32f,860*S,(60+7*34)*S);
    for(int32 T=0;T<2;++T){
        const float L=X+(T?20:-400)*S;float Y=H*.32f+18*S;
        Text(T?TEXT("Orange"):TEXT("Blue"),L,Y,1.4f,TeamInk(T),0);Text(TEXT("Kills"),L+290*S,Y+8*S,1.f,Dim,1);Text(TEXT("Deaths"),L+375*S,Y+8*S,1.f,Dim,1);Y+=44*S;
        TArray<const AOperatorPlayer*> List;for(const APlayerState* P:GS->PlayerArray)if(const auto* O=Cast<AOperatorPlayer>(P);O&&O->Team==T)List.Add(O);
        List.Sort([](const AOperatorPlayer& A,const AOperatorPlayer& B){return A.Kills>B.Kills;});
        for(const auto* O:List){Text(O==PS?FString(TEXT("You")):O->GetPlayerName().Left(14),L,Y,1.15f,O==PS?Ink:Dim,0);Text(FString::FromInt(O->Kills),L+290*S,Y,1.15f,Ink,1);Text(FString::FromInt(O->Deaths),L+375*S,Y,1.15f,Dim,1);Y+=32*S;}
    }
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
    auto Snap=[&](const TCHAR* Name,float Wait){Shoot(Name);++Step;TourAt=Now+Wait;};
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
    case 22:if(GS->Phase==EOperatorPhase::Live){const auto* Mine=Cast<AOperatorCharacter>(GetPawn());if(Mine&&Mine->bFrozen)break;Check(TEXT("released"),Mine&&Mine->CanAct());Go(.1f);}break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);TourStep=-2;ConsoleCommand(TEXT("quit"));
    }
#endif
}
