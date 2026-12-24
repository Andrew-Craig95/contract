#include "OperatorMatch.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorRange.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"

void AOperatorState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorState,Phase);DOREPLIFETIME(AOperatorState,EndsAt);DOREPLIFETIME(AOperatorState,Round);
    DOREPLIFETIME(AOperatorState,Blue);DOREPLIFETIME(AOperatorState,Orange);DOREPLIFETIME(AOperatorState,Attack);
    DOREPLIFETIME(AOperatorState,bOvertime);DOREPLIFETIME(AOperatorState,bLastPush);DOREPLIFETIME(AOperatorState,SiteAt);DOREPLIFETIME(AOperatorState,Capture);DOREPLIFETIME(AOperatorState,Taking);
    DOREPLIFETIME(AOperatorState,Winner);DOREPLIFETIME(AOperatorState,Reason);
}
void AOperatorState::MulticastKill_Implementation(const FString& By,const FString& Down,int8 ByTeam,bool bHead){
    Feed.Add({By,Down,ByTeam,bHead,GetWorld()->GetTimeSeconds()});if(Feed.Num()>5)Feed.RemoveAt(0);
}
void AOperatorPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorPlayer,Team);DOREPLIFETIME(AOperatorPlayer,Kills);DOREPLIFETIME(AOperatorPlayer,Deaths);
}

AOperatorMatch::AOperatorMatch(){
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AOperatorCharacter::StaticClass();PlayerControllerClass=AOperatorController::StaticClass();
    HUDClass=AOperatorHUD::StaticClass();GameStateClass=AOperatorState::StaticClass();PlayerStateClass=AOperatorPlayer::StaticClass();
}
AOperatorState* AOperatorMatch::State() const{return GetGameState<AOperatorState>();}
float AOperatorMatch::LiveFor() const{return GetWorld()->GetTimeSeconds()-LiveAt;}
void AOperatorMatch::InitGame(const FString& Map,const FString& Options,FString& Error){
    Super::InitGame(Map,Options,Error);
    Size=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Size"),5),1,5);
    RoundTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Time"),ContractMatch::LiveSeconds),20,300);
    Level=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Bots"),2),1,3);
#if !UE_BUILD_SHIPPING
    // Bots only, as many rounds as asked, then a report. See Tools/SimulateMatch.ps1.
    if(FParse::Value(FCommandLine::Get(),TEXT("OperatorSim="),SimRounds)){
        ReadyTime=OverTime=.4f;int32 Seed=1;FParse::Value(FCommandLine::Get(),TEXT("OperatorSeed="),Seed);
        FMath::RandInit(Seed);FMath::SRandInit(Seed);
    }
#endif
}
void AOperatorMatch::StartPlay(){
    Super::StartPlay();
    FBox Area(ForceInit);
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)if(It->GetActorEnableCollision())Area+=It->GetComponentsBoundingBox(false);
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It)
        for(int32 T=0;T<2;++T)if(It->PlayerStartTag==(T?TEXT("Defend"):TEXT("Attack")))Starts[T].Add(It->GetActorTransform());
    static const FName Lanes[]={TEXT("Lane_0"),TEXT("Lane_1"),TEXT("Lane_2")},Depths[]={TEXT("Depth_0"),TEXT("Depth_1")};
    int32 Found=0,Placed=0;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)for(int32 I=0;I<2;++I)
        if(It->ActorHasTag(I?TEXT("Site_B"):TEXT("Site_A"))){Sites[I]=It->GetActorLocation();State()->SiteAt[I]=Sites[I];++Placed;}
    bReady=Placed==2&&Area.IsValid&&Grid.Build(GetWorld(),Area)&&Starts[0].Num()>=Size&&Starts[1].Num()>=Size;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("Post"))){
        const int32 T=It->ActorHasTag(TEXT("Defend"))?1:0;
        for(int32 L=0;L<3;++L)for(int32 D=0;D<2;++D)if(It->ActorHasTag(Lanes[L])&&It->ActorHasTag(Depths[D])){
            Posts[T][L][D].Add(FTransform(It->GetActorRotation(),FVector(Grid.Snap(FVector2D(It->GetActorLocation())),0)));++Found;
        }
    }
    if(!bReady)UE_LOG(LogTemp,Error,TEXT("OPERATOR match can't start: sites=%d starts=%d/%d free cells=%d"),Placed,Starts[0].Num(),Starts[1].Num(),Grid.FreeCells());
    UE_LOG(LogTemp,Display,TEXT("OPERATOR match size=%d level=%d posts=%d cells=%d"),Size,Level,Found,Grid.FreeCells());
}
bool AOperatorMatch::Post(bool bAttack,int32 Lane,int32 Depth,FTransform& Out) const{
    const auto& From=Posts[bAttack?0:1][FMath::Clamp(Lane,0,2)][FMath::Clamp(Depth,0,1)];
    if(From.IsEmpty())return false;
    Out=From[FMath::RandRange(0,From.Num()-1)];return true;
}
FVector2D AOperatorMatch::RingSpot(int32 I) const{
    const FVector2D Middle(Site(I));
    for(int32 Try=0;Try<20;++Try){
        const float A=FMath::FRandRange(0.f,2*PI),R=SiteRadius*FMath::FRandRange(.25f,.8f);
        const FVector2D P=Middle+FVector2D(FMath::Cos(A),FMath::Sin(A))*R;if(Grid.Free(P))return P;
    }
    return Grid.Snap(Middle);
}
int32 AOperatorMatch::Alarm() const{
    int32 Best=-1;for(int32 I=0;I<2;++I)if(Progress[I].capture>0&&(Progress[I].state==1||Progress[I].state==2)&&(Best<0||Progress[I].capture>Progress[Best].capture))Best=I;
    return Best;
}
void AOperatorMatch::HandleStartingNewPlayer_Implementation(APlayerController* PC){
    auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS)return;
    if(SimRounds>0){PC->ChangeState(NAME_Spectating);return;}
    int32 Humans[2]={0,0};
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(const auto* O=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr;O&&O!=PS&&O->Team>=0)++Humans[O->Team];
    PS->Team=Humans[1]<Humans[0]?1:0;   // Joins the next round.
}
void AOperatorMatch::FillTeams(){
    static const TCHAR* Names[]={TEXT("Ash"),TEXT("Brook"),TEXT("Cole"),TEXT("Dane"),TEXT("Ellis"),TEXT("Finch"),TEXT("Gray"),TEXT("Hale"),TEXT("Ives"),TEXT("Jules"),TEXT("Kit"),TEXT("Lane")};
    for(int32 T=0;T<2;++T){
        int32 Count=0;
        for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(const auto* PS=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr)Count+=PS->Team==T;
        TArray<AOperatorBot*> Mine;
        for(auto& B:Bots)if(B&&B->GetPlayerState<AOperatorPlayer>()->Team==T)Mine.Add(B);
        while(Count+Mine.Num()>Size&&!Mine.IsEmpty()){auto* B=Mine.Pop();Bots.Remove(B);if(B->GetPawn())B->GetPawn()->Destroy();B->Destroy();}
        while(Count+Mine.Num()<Size){
            auto* B=GetWorld()->SpawnActor<AOperatorBot>();auto* PS=B?B->GetPlayerState<AOperatorPlayer>():nullptr;
            if(!PS){UE_LOG(LogTemp,Error,TEXT("OPERATOR bot has no player state"));return;}
            PS->Team=T;PS->SetPlayerName(Names[BotName++%UE_ARRAY_COUNT(Names)]);Bots.Add(B);Mine.Add(B);
        }
    }
}
void AOperatorMatch::SetPhase(EOperatorPhase To,float For){auto* S=State();S->Phase=To;S->EndsAt=S->GetServerWorldTimeSeconds()+For;S->ForceNetUpdate();}
void AOperatorMatch::StartRound(){
    auto* S=State();++S->Round;S->Reason.Reset();S->Winner=-1;S->bLastPush=false;
    // Halves of six, then overtime with the sides alternating every round.
    const int32 Played=S->Round-1;S->bOvertime=SimRounds==0&&Played>=ContractMatch::MaxRounds;
    S->Attack=int8(SimRounds>0?Played%2:S->bOvertime?Played%2:ContractMatch::Attacker(Played));
    for(int32 I=0;I<2;++I){Progress[I]={};S->Capture[I]=S->Taking[I]=0;}
    FillTeams();FirstContact=-1;
    GoAt=FMath::FRand()<.25f?FMath::FRandRange(6.f,12.f):FMath::FRandRange(18.f,45.f);   // Sometimes a rush.
    TArray<AController*> Teams[2];
    for(FConstControllerIterator It=GetWorld()->GetControllerIterator();It;++It)
        if(auto* C=It->Get())if(const auto* PS=C->GetPlayerState<AOperatorPlayer>();PS&&PS->Team>=0)Teams[PS->Team].Add(C);
    for(int32 T=0;T<2;++T){
        // Attackers choose a site and how to split up to reach it. Defenders spread out.
        static const int32 Go[][5]={{0,0,0,1,1},{0,0,1,1,2},{1,1,1,0,0},{0,0,0,0,1}},Keep[][5]={{0,2,1,0,2},{0,2,1,1,0},{2,0,1,1,2},{0,2,0,2,1}};
        const bool Attacking=T==S->Attack;const int32 Site=FMath::RandRange(0,1),Pick=FMath::RandRange(0,3);
        const float Mood=FMath::FRandRange(.55f,1.35f);const auto& Home=Starts[Attacking?0:1];
        TArray<FTransform> Places=Home;for(int32 I=Places.Num()-1;I>0;--I)Places.Swap(I,FMath::RandRange(0,I));
        for(int32 I=0;I<Teams[T].Num();++I){
            auto* C=Teams[T][I];const FTransform& At=Places[I%Places.Num()];
            auto* P=Cast<AOperatorCharacter>(C->GetPawn());
            if(!P){
                FActorSpawnParameters How;How.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                P=GetWorld()->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),At,How);if(!P)continue;
                C->Possess(P);
            }
            P->SetTeam(T,I);P->Revive(At);P->Gun->Rearm();P->bFrozen=true;
            const FRotator Face(0,At.Rotator().Yaw,0);
            C->SetControlRotation(Face);if(auto* PC=Cast<APlayerController>(C))PC->ClientSetRotation(Face);
            if(auto* B=Cast<AOperatorBot>(C))B->NewRound(Attacking,Site,!Attacking?Keep[Pick][I%5]:Site?2-Go[Pick][I%5]:Go[Pick][I%5],Mood*FMath::FRandRange(.6f,1.4f),Level);
        }
    }
    SetPhase(EOperatorPhase::Ready,ReadyTime);
}
void AOperatorMatch::Alive(int32 (&Count)[2],float (&Health)[2]) const{
    for(int32 T=0;T<2;++T){Count[T]=0;Health[T]=0;}
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team>=0&&It->Controller){++Count[It->Team];Health[It->Team]+=It->Health;}
}
void AOperatorMatch::OnDown(AOperatorCharacter* Who,AController* By,bool bHead){
    auto* Lost=Who->GetPlayerState<AOperatorPlayer>();auto* Won=By?By->GetPlayerState<AOperatorPlayer>():nullptr;
    if(State()->Phase==EOperatorPhase::Live){if(Lost)++Lost->Deaths;if(Won&&Won!=Lost)++Won->Kills;}
    State()->MulticastKill(Won&&Won!=Lost?Won->GetPlayerName():FString(),Lost?Lost->GetPlayerName():FString(TEXT("?")),Won?Won->Team:-1,bHead);
}
void AOperatorMatch::EndRound(int32 Winner,const FString& Why){
    auto* S=State();S->Winner=int8(Winner);S->Reason=Why;
    if(Winner==0)++S->Blue;else if(Winner==1)++S->Orange;
    int32 Count[2];float Health[2];Alive(Count,Health);
    AttackWins+=Winner==S->Attack;
    Lengths.Add(LiveFor());Contacts.Add(FirstContact);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_ROUND %d winner=%d length=%.1f contact=%.1f alive=%d-%d attack=%d why=%s"),S->Round,Winner,LiveFor(),FirstContact,Count[0],Count[1],S->Attack,*Why);
    // Level after twelve: play pairs, one attack each, until someone leads. Six extra at most.
    const int32 Extra=S->Round-ContractMatch::MaxRounds;
    const bool Done=SimRounds>0?S->Round>=SimRounds:Extra<0||(Extra==0&&S->Blue!=S->Orange)?ContractMatch::MatchOver(S->Blue,S->Orange,S->Round):
        Extra>0&&Extra%2==0&&(S->Blue!=S->Orange||Extra>=6);
    if(Done&&SimRounds>0){Report();return;}
    if(Done)S->Winner=int8(ContractMatch::MatchWinner(S->Blue,S->Orange));
    SetPhase(Done?EOperatorPhase::Finished:EOperatorPhase::Over,Done?12:OverTime);
}
void AOperatorMatch::TickSites(){
    const float Now=GetWorld()->GetTimeSeconds();if(Now<SiteAt)return;
    const float Step=FMath::Clamp(Now-SiteAt+.1f,.1f,.4f);SiteAt=Now+.1f;
    auto* S=State();
    for(int32 I=0;I<2;++I){
        int32 On[2]={0,0};
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)
            if(It->IsAlive()&&It->Team>=0&&It->Controller&&FVector::Dist2D(It->GetActorLocation(),Sites[I])<SiteRadius&&FMath::Abs(It->GetActorLocation().Z-Sites[I].Z)<220)++On[It->Team];
        const bool Won=Progress[I].Step(On[S->Attack],On[1-S->Attack],Step);
        S->Capture[I]=uint8(FMath::RoundToInt(Progress[I].capture*100));S->Taking[I]=uint8(Progress[I].state);
        if(Won){++Takeovers;EndRound(S->Attack,I?TEXT("Site B taken over"):TEXT("Site A taken over"));return;}
    }
}
void AOperatorMatch::Tick(float Dt){
    Super::Tick(Dt);
    auto* S=State();if(!bReady||!S)return;
    switch(S->Phase){
    case EOperatorPhase::Waiting:
        if(GetWorld()->GetTimeSeconds()>1.f&&(SimRounds>0||GetNumPlayers()>0))StartRound();break;
    case EOperatorPhase::Ready:
        if(S->Left()>0)break;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)It->bFrozen=false;
        LiveAt=SiteAt=GetWorld()->GetTimeSeconds();SetPhase(EOperatorPhase::Live,RoundTime);break;
    case EOperatorPhase::Live:{
        const int32 Attack=S->Attack;int32 Count[2];float Health[2];Alive(Count,Health);
#if !UE_BUILD_SHIPPING
        // For Tools/CheckMatch.ps1: people go down early in round one, so spectating can be checked.
        if(static const bool Drop=FParse::Param(FCommandLine::Get(),TEXT("OperatorDrop"));Drop&&S->Round==1&&LiveFor()>3)
            for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* P=It->Get()?Cast<AOperatorCharacter>(It->Get()->GetPawn()):nullptr;P&&P->IsAlive())P->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
#endif
        TickSites();if(S->Phase!=EOperatorPhase::Live)break;
        if(!Count[1-Attack])EndRound(Count[Attack]?Attack:1-Attack,TEXT("Defenders eliminated"));
        else if(!Count[Attack])EndRound(1-Attack,TEXT("Attackers eliminated"));
        else if(S->Left()<=0){
            // A takeover under way may finish, but it ends the moment nobody is left on the site.
            const bool Active=(Progress[0].capture>0&&Progress[0].state>0&&Progress[0].state<3)||(Progress[1].capture>0&&Progress[1].state>0&&Progress[1].state<3);
            if(!Active)EndRound(1-Attack,S->bLastPush?TEXT("Takeover stopped"):TEXT("Time ran out"));
            else S->bLastPush=true;
        }
        break;}
    case EOperatorPhase::Over:if(S->Left()<=0)StartRound();break;
    case EOperatorPhase::Finished:
        if(S->Left()>0)break;
        S->Blue=S->Orange=S->Round=0;
        for(APlayerState* P:S->PlayerArray)if(auto* O=Cast<AOperatorPlayer>(P))O->Kills=O->Deaths=0;
        StartRound();break;
    }
}
void AOperatorMatch::Report(){
    auto Middle=[](TArray<float> V){V.Sort();return V.IsEmpty()?0.f:V[V.Num()/2];};
    float Stuck=0;int32 Fired=0,Kills=0;
    for(auto& B:Bots)if(B){Stuck+=B->StuckSeconds;if(const auto* C=Cast<AOperatorCharacter>(B->GetPawn()))Fired+=C->Gun->ShotsFired();Kills+=B->GetPlayerState<AOperatorPlayer>()->Kills;}
    auto Sorted=Lengths;Sorted.Sort();
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SIM rounds=%d blue=%d orange=%d attack=%d takeovers=%d median=%.1f shortest=%.1f longest=%.1f contact=%.1f kills=%d shots=%d stuck=%.1f"),
        State()->Round,State()->Blue,State()->Orange,AttackWins,Takeovers,Middle(Lengths),Sorted[0],Sorted.Last(),Middle(Contacts),Kills,Fired,Stuck);
    bReady=false;FPlatformMisc::RequestExit(false);
}
