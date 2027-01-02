#include "OperatorMatch.h"
#include "OperatorRules.h"
#include "OperatorRetreat.h"
#include "OperatorDoubleCross.h"
#include "OperatorArmory.h"
#include "OperatorWeaponData.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorFx.h"
#include "OperatorGrenade.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorRange.h"
#include "OperatorSentry.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace OC=OperatorContracts;

// --- What everyone sees ---------------------------------------------------------------
void AOperatorState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorState,TowerRound);
    DOREPLIFETIME(AOperatorState,TowerView);
    DOREPLIFETIME(AOperatorState,ExtractEnds);
    DOREPLIFETIME(AOperatorState,Lifts);
    DOREPLIFETIME(AOperatorState,bLobby);DOREPLIFETIME(AOperatorState,SeatsPerTeam);
    DOREPLIFETIME(AOperatorState,Phase);DOREPLIFETIME(AOperatorState,bBriefing);DOREPLIFETIME(AOperatorState,EndsAt);DOREPLIFETIME(AOperatorState,Round);
    DOREPLIFETIME(AOperatorState,Blue);DOREPLIFETIME(AOperatorState,Orange);DOREPLIFETIME(AOperatorState,Attack);DOREPLIFETIME(AOperatorState,bLocked);
    DOREPLIFETIME(AOperatorState,bOvertime);DOREPLIFETIME(AOperatorState,bLastPush);DOREPLIFETIME(AOperatorState,SiteAt);DOREPLIFETIME(AOperatorState,Layout);
    DOREPLIFETIME(AOperatorState,RelaySite);DOREPLIFETIME(AOperatorState,RelayEnds);
    DOREPLIFETIME(AOperatorState,Capture);DOREPLIFETIME(AOperatorState,Taking);DOREPLIFETIME(AOperatorState,FuseEnds);DOREPLIFETIME(AOperatorState,FuseSite);DOREPLIFETIME(AOperatorState,SignalUntil);DOREPLIFETIME(AOperatorState,bDecoyGone);
    DOREPLIFETIME(AOperatorState,Exit);DOREPLIFETIME(AOperatorState,Loose);DOREPLIFETIME(AOperatorState,Tracked);
    DOREPLIFETIME(AOperatorState,Winner);DOREPLIFETIME(AOperatorState,Reason);DOREPLIFETIME(AOperatorState,History);DOREPLIFETIME(AOperatorState,LossRow);DOREPLIFETIME(AOperatorState,BlackAt);DOREPLIFETIME(AOperatorState,BlackBy);
}
void AOperatorState::MulticastKill_Implementation(const FString& By,const FString& Down,int8 ByTeam,bool bHead,uint8 With){
    Feed.Add({By,Down,ByTeam,bHead,With,GetWorld()->GetTimeSeconds()});if(Feed.Num()>5)Feed.RemoveAt(0);
}
void AOperatorState::OnRep_Layout(){
    for(int32 I=0;I<2;++I){
        if(Layout[I]==OC::None||FVector(SiteAt[I]).IsZero())continue;
        if(!Built[I])Built[I]=GetWorld()->SpawnActor<AOperatorSite>(AOperatorSite::StaticClass(),FVector(SiteAt[I].X,SiteAt[I].Y,0),FRotator::ZeroRotator);
        if(Built[I]&&Built[I]->Layout!=Layout[I])Built[I]->Build(I,Layout[I]);
    }
}
void AOperatorState::MulticastSound_Implementation(uint8 What,FVector_NetQuantize At){
    Sound(ESound(What),At);
    if(What==Blast&&GetNetMode()!=NM_DedicatedServer)if(auto* Fx=GetWorld()->GetSubsystem<UOperatorFx>())
        for(int32 I=0;I<7;++I)Fx->Impact(FVector(At)+FMath::VRand()*FVector(90,90,50)+FVector(0,0,40),FVector::UpVector,EOperatorSurface::Stone);
}
void AOperatorState::Sound(ESound What,const FVector& At) const{
    if(GetNetMode()==NM_DedicatedServer)return;
    static const TCHAR* Names[]={TEXT("S_Ding"),TEXT("S_Flare"),TEXT("S_Beep"),TEXT("S_Blast"),TEXT("S_Money"),TEXT("S_Alert"),TEXT("S_Money")};
    static const float Reach[]={1500,1800,2400,5000,1200,0,2200},Level[]={.32f,.3f,.42f,.6f,.35f,.26f,.4f};
    auto* S=LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/Operator/Audio/%s.%s"),Names[What],Names[What]));if(!S)return;
    const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));const float Gain=Level[What]*(PC?PC->Volume:1.f);if(Gain<=.001f)return;
    if(Reach[What]<=0||At.IsZero()){UGameplayStatics::PlaySound2D(this,S,Gain);return;}
    static TMap<int32,TWeakObjectPtr<USoundAttenuation>> Spaces;auto& Space=Spaces.FindOrAdd(What);
    if(!Space.IsValid()){
        auto* A=NewObject<USoundAttenuation>();A->AddToRoot();A->Attenuation.bAttenuate=A->Attenuation.bSpatialize=true;
        A->Attenuation.AttenuationShapeExtents=FVector(200,0,0);A->Attenuation.FalloffDistance=Reach[What];Space=A;
    }
    UGameplayStatics::PlaySoundAtLocation(this,S,At,FRotator::ZeroRotator,Gain,1,0,Space.Get());
}
bool AOperatorPlayer::MayWatch(int32 SeenTeam) const{
    return OperatorRules::CanWatch(Team,PendingTeam,SeenTeam);
}
void AOperatorPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,Transfer,COND_OwnerOnly);
    DOREPLIFETIME(AOperatorPlayer,PendingTeam);DOREPLIFETIME(AOperatorPlayer,Team);DOREPLIFETIME(AOperatorPlayer,bReady);DOREPLIFETIME(AOperatorPlayer,Kills);DOREPLIFETIME(AOperatorPlayer,Deaths);DOREPLIFETIME(AOperatorPlayer,Assists);DOREPLIFETIME(AOperatorPlayer,HeadKills);DOREPLIFETIME(AOperatorPlayer,Damage);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,Plan,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,bKitNew,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,NadeNew,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,Paid,COND_OwnerOnly);
}
void AOperatorPlayer::ClientDown_Implementation(const FString& By,int8 ByTeam,uint8 With,bool bHead,int32 Left,int32 Dealt,int32 Took){End={By,ByTeam,With,bHead,Left,Dealt,Took,GetWorld()->GetTimeSeconds()};}
void AOperatorPlayer::ClientNote_Implementation(const FString& Text){Note=Text;NoteAt=GetWorld()->GetTimeSeconds();}

// --- Setting up -----------------------------------------------------------------------
AOperatorMatch::AOperatorMatch(){
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AOperatorCharacter::StaticClass();PlayerControllerClass=AOperatorController::StaticClass();
    HUDClass=AOperatorHUD::StaticClass();GameStateClass=AOperatorState::StaticClass();PlayerStateClass=AOperatorPlayer::StaticClass();
}
AOperatorState* AOperatorMatch::State() const{return GetGameState<AOperatorState>();}
float AOperatorMatch::LiveFor() const{return GetWorld()->GetTimeSeconds()-LiveAt;}
int32 AOperatorMatch::SideOf(int32 Team) const{return Team==State()->Attack?0:1;}
FVector AOperatorMatch::Feet(const AOperatorCharacter* C){return C->GetActorLocation()-FVector(0,0,C->GetSimpleCollisionHalfHeight());}
void AOperatorMatch::Tell(int32 Team,const FString& Text) const{EachPlayer([&](AOperatorPlayer& P){if(P.Team==Team)P.ClientNote(Text);});}
void AOperatorMatch::InitGame(const FString& Map,const FString& Options,FString& Error){
    Super::InitGame(Map,Options,Error);
    Size=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Size"),5),1,5);
    bLobby=UGameplayStatics::GetIntOption(Options,TEXT("Lobby"),0)>0;
    RoundTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Time"),115),20,300);
    PlanTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Plan"),40),3,90);LockTime=PlanTime*.55f;
    // Time to read the rules, once, before the first vote. Everyone pressing on ends it early.
    BriefTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Brief"),UGameplayStatics::HasOption(Options,TEXT("Plan"))?0:45),0,120);
    Level=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Bots"),2),1,3);bWatch=UGameplayStatics::GetIntOption(Options,TEXT("Watch"),0)>0;
#if !UE_BUILD_SHIPPING
    // Bots only, as many rounds as asked, then a report. See Tools/SimulateMatch.ps1.
    if(FParse::Value(FCommandLine::Get(),TEXT("OperatorSim="),SimRounds)){
        if(SimRounds<1||SimRounds>ContractMatch::MaxRounds){
            Error=TEXT("Use Tools/SimulateMatch.ps1 for independent games of up to 12 rounds.");return;
        }
        PlanTime=.6f;LockTime=.3f;BriefTime=0;OverTime=.4f;int32 Seed=1;FParse::Value(FCommandLine::Get(),TEXT("OperatorSeed="),Seed);
        // Bot simulations only. Replay the previous clock bug independently
        // of testing the decoy route, using the same executable for all runs.
        bSimOldClock=FParse::Param(FCommandLine::Get(),TEXT("OperatorSimOldClock"));
        bSimFlagLanes=FParse::Param(FCommandLine::Get(),TEXT("OperatorFlagLanes"));
        bBudgetTrial=Size==5&&FParse::Param(FCommandLine::Get(),TEXT("OperatorSimBudget"));
        bSimQuick=FParse::Param(FCommandLine::Get(),TEXT("OperatorSimQuick"));
        bSimGroup=FParse::Param(FCommandLine::Get(),TEXT("OperatorSimGroup"));
        if((bSimQuick&&bSimGroup)||((bSimQuick||bSimGroup)&&(bSimOldClock||bSimFlagLanes))){
            Error=TEXT("Run one simulation experiment at a time.");return;
        }
        FMath::RandInit(Seed);FMath::SRandInit(Seed);
    }
    bEconomy=FParse::Param(FCommandLine::Get(),TEXT("OperatorEconomy"));
    FParse::Value(FCommandLine::Get(),TEXT("OperatorJob="),ForceJob);FParse::Value(FCommandLine::Get(),TEXT("OperatorSetup="),ForceSetup);
    const bool FlagTrial=FParse::Param(FCommandLine::Get(),TEXT("OperatorFalseFlag"));
    const bool CrossTrial=FParse::Param(FCommandLine::Get(),TEXT("OperatorDoubleCross"));
    const bool WireTrial=FParse::Param(FCommandLine::Get(),TEXT("OperatorLiveWire"));
    if(int32(FlagTrial)+int32(CrossTrial)+int32(WireTrial)>1){Error=TEXT("Choose a single contract trial.");return;}
    if(SimRounds>0){
        bSimRetreat=FParse::Param(FCommandLine::Get(),TEXT("OperatorSimRetreat"));
        bTraceRetreat=bSimRetreat||FParse::Param(FCommandLine::Get(),TEXT("OperatorTraceRetreat"));
        if(bTraceRetreat){
            if(!bEconomy||Size!=5||ForceJob!=OperatorRetreat::Job||FlagTrial||CrossTrial||WireTrial){
                Error=TEXT("Retreat tests require -OperatorEconomy -OperatorJob=8 and five bots per side.");return;
            }
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_RETREAT_RUN active=%d rounds=%d"),int32(bSimRetreat),SimRounds);
        }
    }
    if(FlagTrial)ForceJob=OC::FalseFlag;
    if(CrossTrial)ForceJob=OC::DoubleCross;
    if(WireTrial)ForceJob=OC::LiveWire;
    if(ForceJob>=0&&OC::IsFalseFlag(uint8(ForceJob))&&Size<2)
        Error=TEXT("False Flag needs at least two seats per team. Bots can fill them.");
#endif
}
void AOperatorMatch::StartPlay(){
    Super::StartPlay();
    State()->SeatsPerTeam=Size;
    SetupTower();
    State()->bLobby=bLobby&&!bWatch&&SimRounds==0;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)if(It->GetActorEnableCollision())Area+=It->GetComponentsBoundingBox(false);
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It)
        for(int32 T=0;T<2;++T)if(It->PlayerStartTag==(T?TEXT("Defend"):TEXT("Attack")))Starts[T].Add(It->GetActorTransform());
    static const FName Lanes[]={TEXT("Lane_0"),TEXT("Lane_1"),TEXT("Lane_2")},Depths[]={TEXT("Depth_0"),TEXT("Depth_1")};
    int32 Found=0,Placed=0;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It){
        const FVector At=It->GetActorLocation()*FVector(1,1,0);
        for(int32 I=0;I<2;++I){
            if(It->ActorHasTag(I?TEXT("Site_B"):TEXT("Site_A"))){Sites[I]=At;State()->SiteAt[I]=At;++Placed;}
            if(It->ActorHasTag(I?TEXT("Exit_Mid"):TEXT("Exit_Base"))){Exits[I]=At;++Placed;}
            if(It->ActorHasTag(I?TEXT("Stash_B"):TEXT("Stash_A")))StashSpots[I].Add(At);
        }
        if(It->ActorHasTag(TEXT("Drop")))DropSpots.Add(At);
        if(!It->ActorHasTag(TEXT("Post")))continue;
        const int32 T=It->ActorHasTag(TEXT("Defend"))?1:0;
        for(int32 L=0;L<3;++L)for(int32 D=0;D<2;++D)if(It->ActorHasTag(Lanes[L])&&It->ActorHasTag(Depths[D])){Posts[T][L][D].Add(FTransform(It->GetActorRotation(),It->GetActorLocation()-FVector(0,0,90)));++Found;}
    }
    bReady=Placed==4&&Area.IsValid&&Starts[0].Num()>=Size&&Starts[1].Num()>=Size&&!StashSpots[0].IsEmpty()&&!StashSpots[1].IsEmpty()&&!DropSpots.IsEmpty();
    if(!bReady)UE_LOG(LogTemp,Error,TEXT("OPERATOR match can't start: sites and exits=%d starts=%d/%d stashes=%d/%d drops=%d"),Placed,Starts[0].Num(),Starts[1].Num(),StashSpots[0].Num(),StashSpots[1].Num(),DropSpots.Num());
    UE_LOG(LogTemp,Display,TEXT("OPERATOR match size=%d level=%d posts=%d"),Size,Level,Found);
    if(!bReady){
        State()->bLobby=false;
        State()->Reason=TEXT("Missing starts or objectives. Check the server log.");
        return;
    }
    for(int32 I=0;I<2;++I)Trophies[I]=GetWorld()->SpawnActor<AOperatorItem>();
    if(ForceJob>=0&&OC::IsFalseFlag(uint8(ForceJob))){
        Decoy=GetWorld()->SpawnActor<AOperatorItem>();
        if(!Decoy){State()->Reason=TEXT("Could not spawn the second device.");return;}
    }
    Bomb=GetWorld()->SpawnActor<AOperatorItem>();for(int32 I=0;I<3;++I)Caches.Add(GetWorld()->SpawnActor<AOperatorItem>());
#if !UE_BUILD_SHIPPING
    // Every layout must leave its objective, posts, exits and stashes reachable.
    if(FParse::Param(FCommandLine::Get(),TEXT("OperatorLayouts"))){
        int32 Bad=0;
        for(int32 L=0;L<OC::Layouts().Num();++L){
            State()->SetLayout(L,L);const double From=FPlatformTime::Seconds();const bool Ok=Grid.Build(GetWorld(),Area,Starts[0][0].GetLocation()*FVector(1,1,0))&&PlaceBoxes();const double Took=(FPlatformTime::Seconds()-From)*1000;
            const FVector Out=Starts[0][0].GetLocation()*FVector(1,1,0),In=Starts[1][0].GetLocation()*FVector(1,1,0);
            if(!Ok){++Bad;continue;}
            auto Try=[&](const FVector& P,const FString& What,bool bLift=false){
                // A place on the way may be marked at floor level under a walkway. Bots are lifted onto it.
                const FVector S=Grid.Snap(P);TArray<FVector> Way;const float Off=bLift&&S.Z>P.Z?FVector::Dist2D(S,P):FVector::Dist(S,P);
                const bool Good=Ok&&Off<130&&Grid.Route(Out,S,1,Way)&&Grid.Route(S,Out,1,Way)&&Grid.Route(In,S,1,Way);
                if(!Good){++Bad;UE_LOG(LogTemp,Error,TEXT("OPERATOR_LAYOUT %s: %s unreachable, nearest ground %.0f cm away at %s"),OC::Layouts()[L].Name,*What,Off,*S.ToCompactString());}
            };
            for(int32 I=0;I<2;++I){
                Try(Site(I)+FVector(-90,0,0),FString::Printf(TEXT("objective %d"),I));int32 N=0;
                for(const auto& P:Layout(I).Posts)Try(OC::Place(I,Sites[I],P.X,P.Y,P.Z),FString::Printf(TEXT("post %d-%d"),I,N++));
                for(const auto& S:StashSpots[I])Try(S,TEXT("stash"));Try(Exits[I],TEXT("exit"));
            }
            for(const auto& D:DropSpots)Try(D,TEXT("drop"));for(int32 T=0;T<2;++T)for(const auto& Lane:Posts[T])for(const auto& G:Lane)for(const auto& P:G)Try(P.GetLocation(),TEXT("post on the way"),true);
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_LAYOUT %s ground=%d measured in %.0f ms"),OC::Layouts()[L].Name,Grid.FreeCells(),Took);
        }
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_LAYOUTS done bad=%d"),Bad);bReady=false;FPlatformMisc::RequestExit(false);return;
    }
#endif
    NewMatch();
}
void AOperatorMatch::ChangeName(AController* Who,const FString& To,bool bLater){
    // Without an online account the engine adds a long code to the computer's name.
    FString Name=To,Head,Code;if(Name.Split(TEXT("-"),&Head,&Code,ESearchCase::IgnoreCase,ESearchDir::FromEnd)&&Code.Len()>=10&&!Head.IsEmpty())Name=Head;
    const FString Base=Name.Left(16);Name=Base;
    // The kill feed goes by name, so no two may be the same.
    auto Taken=[&]{for(const APlayerState* P:GameState->PlayerArray)if(P&&Who&&P!=Who->PlayerState&&P->GetPlayerName()==Name)return true;return false;};
    for(int32 I=2;I<20&&GameState&&Taken();++I)Name=FString::Printf(TEXT("%s %d"),*Base,I);
    Super::ChangeName(Who,Name,bLater);
}
void AOperatorMatch::NewMatch(){
    auto* S=State();S->Blue=S->Orange=S->Round=0;
    for(int32 I=0;I<2;++I){Bank[I]=4000;Losses[I]=0;for(int32 B=0;B<4;++B){Rested[I][B]=0;Offer[I][B]=OC::None;}}
    for(APlayerState* P:S->PlayerArray)if(auto* O=Cast<AOperatorPlayer>(P))O->Kills=O->Deaths=O->Assists=O->HeadKills=O->Damage=0;
    S->History.Reset();
}
const FOperatorLayout& AOperatorMatch::Layout(int32 I) const{const int32 L=State()->Layout[I&1];return OC::Layouts()[OC::Layouts().IsValidIndex(L)?L:0];}
bool AOperatorMatch::Post(bool bAttack,int32 Lane,int32 Depth,FTransform& Out) const{
    // Defenders on a site use the places its layout was built around.
    if(!bAttack&&Lane!=1){
        const int32 S=Lane?1:0;const auto& All=Layout(S).Posts;const int32 First=FMath::RandRange(0,All.Num()-1);
        for(int32 I=0;I<=All.Num();++I){
            const auto& P=All[(First+I)%All.Num()];const FVector At=Grid.Snap(OC::Place(S,Sites[S],P.X,P.Y,P.Z));
            // One defender to a post, while there are enough of them.
            if(I<All.Num()&&((Turret&&FVector::Dist2D(Turret->GetActorLocation(),At)<100)||Bots.ContainsByPredicate([&](const auto& B){return B&&B->Holds(At);})))continue;
            Out=FTransform(FRotator(0,OC::Flipped(S,Sites[S])?-P.Yaw:P.Yaw,0),At);return true;
        }
    }
    const auto& From=Posts[bAttack?0:1][FMath::Clamp(Lane,0,2)][FMath::Clamp(Depth,0,1)];if(From.IsEmpty())return false;
    Out=From[FMath::RandRange(0,From.Num()-1)];Out.SetLocation(Grid.Snap(Out.GetLocation()));return true;
}
FVector AOperatorMatch::HuntSpot() const{
    return AttackUtility(FMath::RandRange(0,1));
}
FVector AOperatorMatch::AttackUtility(int32 S) const{
    const int32 Told=ReportedSite[S];
    if(Told<0)return Sites[S];
    const auto& All=Layout(Told).Posts;const auto& P=All[FMath::RandRange(0,All.Num()-1)];
    return Grid.Snap(OC::Place(S,Sites[S],P.X,P.Y,P.Z));
}
FVector AOperatorMatch::RingSpot(int32 I) const{
    for(int32 Try=0;Try<30;++Try){
        const float A=FMath::FRandRange(0.f,2*PI),R=Radius(I)*FMath::FRandRange(.3f,.85f);
        const FVector P=Site(I)+FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,0);if(Grid.Free(P))return Grid.Snap(P);
    }
    return Grid.Snap(Site(I));
}
int32 AOperatorMatch::Alarm(bool bAttack) const{
    const auto* S=State();if(S->FuseSite>=0)return S->FuseSite;
    if(Decoy){
        if(bAttack)return Signals.Real; // Don't send the bomb carrier to defend a fake.
        return OperatorFalseFlag::FirstAlarm(S->SignalUntil[0],S->SignalUntil[1]);
    }
    auto Known=[&](int32 I){return bAttack||!IsQuiet(I)||Capture[I]>=.5f;};
    int32 Best=-1;for(int32 I=0;I<2;++I)if(Known(I)&&Capture[I]>0&&Capture[I]<1&&(S->Taking[I]==1||S->Taking[I]==2)&&(Best<0||Capture[I]>Capture[Best]))Best=I;
    return Best;
}
void AOperatorMatch::HandleStartingNewPlayer_Implementation(APlayerController* PC){
    auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS)return;
    if(SimRounds>0||bWatch){PS->Team=-1;PC->ChangeState(NAME_Spectating);return;}
    int32 Humans[2]={};
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        const auto* Other=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr;
        if(!Other||Other==PS)continue;
        const int32 Reserved=Other->Team>=0?Other->Team:Other->PendingTeam;
        if(Reserved>=0&&Reserved<2)++Humans[Reserved];
    }
    int32 Team=OperatorRules::AssignTeam(Humans[0],Humans[1],Size);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("OperatorDefend"))&&Humans[1]<Size)Team=1;
#endif
    const bool Immediate=Team>=0&&State()->Phase==EOperatorPhase::Waiting;
    PS->Team=Immediate?int8(Team):int8(-2);
    PS->PendingTeam=Immediate?int8(-1):int8(Team);
    PS->ForceNetUpdate();
}
void AOperatorMatch::Logout(AController* Exiting){
    Depart(Exiting);
    Super::Logout(Exiting);
}
void AOperatorMatch::Depart(AController* Leaving){
    if(!Leaving||!Leaving->IsPlayerController())return;
    auto* PS=Leaving->GetPlayerState<AOperatorPlayer>();
    auto* S=State();
    if(!PS||!S)return;
    SettleWork();   // Leaving can't undo what they had finished either.
    const int32 Team=PS->Team;
    if(Extracting())ResolveSeals();
    if(Team>=0&&!S->Lifts.IsEmpty()){
        PS->TowerClaim={};
        if(auto* Body=Cast<AOperatorCharacter>(Leaving->GetPawn()))TraceExit(TEXT("disconnect"),Body,PS);
        PS->Transfer={};
    }
    PS->PendingTeam=-1;PS->Team=-2;
    if(Team<0)return; // PawnLeavingGame can precede Logout.
    if(PS->Plan.bBuyGuide&&PS->Plan.BuyCall)RefreshBuyCalls(Team);
    ClearRequest(Team);
    const bool Waited=Returning[Team].Get()==Leaving;
    if(Waited){
        Returning[Team].Reset();
        if(Orgs[Team].What==OC::Vanguard&&Orgs[Team].State==1){
            Orgs[Team].State=2;ShowOrg(Team);
        }
    }
    auto* C=Cast<AOperatorCharacter>(Leaving->GetPawn());
    if(!C)return;
    auto Has=[&]{return Bomb->Carrier==C||(Decoy&&Decoy->Carrier==C)||(S->Loose>=0&&Trophies[S->Loose]->Carrier==C);};
    const bool Carried=Has(),WasVip=Vip.Get()==C,Alive_=C->IsAlive();
    ON_SCOPE_EXIT{UE_LOG(LogTemp,Display,TEXT("OPERATOR_LEFT team=%d alive=%d phase=%d carried=%d still=%d vip=%d down=%d next=%d"),Team,Alive_,int32(S->Phase),Carried,Has(),WasVip,bVipDown,Vip.IsValid()&&Vip.Get()!=C);};
    // The same as falling: what they carried stays, and only Body Double finds another VIP. Whoever fell earlier has been through this.
    // The body goes when the connection does, so nothing here may depend on it afterwards.
    if(Alive_)LetGo(C);
    else if(WasVip&&bVipDown&&Waited){   // Their team was counting on them coming back.
        if(NeedsVip(Target)&&!NeedsVip(1-Target))Target=1-Target;
        Tell(Team,TEXT("The VIP won't be back"));
    }
    Hands.Remove(C);Hits.Remove(C);
}
void AOperatorMatch::FillTeams(){
    static const TCHAR* Names[]={TEXT("Ash"),TEXT("Brook"),TEXT("Cole"),TEXT("Dane"),TEXT("Ellis"),TEXT("Finch"),TEXT("Gray"),TEXT("Hale"),TEXT("Ives"),TEXT("Jules"),TEXT("Kit"),TEXT("Lane")};
    for(int32 T=0;T<2;++T){
        int32 Count=0;EachPlayer([&](AOperatorPlayer& P){Count+=P.Team==T;});
        TArray<AOperatorBot*> Mine;for(auto& B:Bots)if(B&&B->GetPlayerState<AOperatorPlayer>()->Team==T)Mine.Add(B);
        while(Count+Mine.Num()>Size&&!Mine.IsEmpty()){auto* B=Mine.Pop();Bots.Remove(B);if(B->GetPawn())B->GetPawn()->Destroy();B->Destroy();}
        while(Count+Mine.Num()<Size){
            auto* B=GetWorld()->SpawnActor<AOperatorBot>();auto* PS=B?B->GetPlayerState<AOperatorPlayer>():nullptr;
            if(!PS){UE_LOG(LogTemp,Error,TEXT("OPERATOR bot has no player state"));return;}
            PS->Team=T;PS->SetPlayerName(Names[BotName++%UE_ARRAY_COUNT(Names)]);Bots.Add(B);Mine.Add(B);
        }
    }
}
void AOperatorMatch::SetPhase(EOperatorPhase To,float For){auto* S=State();S->Phase=To;S->EndsAt=S->GetServerWorldTimeSeconds()+For;S->ForceNetUpdate();}

// --- Planning -------------------------------------------------------------------------
void AOperatorMatch::MakeOffers(){
    for(int32 I=0;I<2;++I){ServicesBought[I]=0;Revealed[I]=false;ReportedSite[I]=-1;}
    ClearRequest(0);ClearRequest(1);
    const int32 Round=State()->Round;
    {using namespace OperatorArmory;static const uint8 Wanted[]={Ak,Ak,M4,M4,G36c,Fal,Ump,Mp5,Mac10,P90,Scout,M249};
    for(int32 T=0;T<2;++T){Banned[T]=OC::None;BanOffer[T]=Wanted[FMath::RandRange(0,UE_ARRAY_COUNT(Wanted)-1)];}}
    // Four cards that ask for four different things: out of a handful of draws, the one that repeats itself least.
    for(int32 Side=0;Side<2;++Side){
        uint8 Best[4]={OC::None,OC::None,OC::None,OC::None};int32 Least=MAX_int32;
        for(int32 Try=0;Try<40&&Least>0;++Try){
            uint8 Draw[4];TArray<int32,TInlineAllocator<8>> Kinds;int32 Same=0;
            for(int32 B=0;B<4;++B){
                // Whoever was hired last round is out of money until the next one.
                if(Rested[Side][B]==Round){Draw[B]=OC::None;continue;}
                const int32 Pool=OC::Broker(Side,B).Jobs.Num(),Last=Offer[Side][B]==OC::None?-1:Offer[Side][B]&7;
                int32 Pick=FMath::RandRange(0,Pool-1);if(Pick==Last)Pick=(Pick+1)%Pool;
                Draw[B]=OC::Offer(B,Pick,FMath::RandBool());
                // A linked pair is a single tactic when scoring duplicate offers.
                for(int32 I=0;I<2;++I){
                    const auto& G=OC::GoalAt(Side,Draw[B],I);
                    if(I&&(G.Flags&OperatorHold::Linked))continue;
                    const int32 Kind=Side?G.Layout:int32(G.Work)*256+G.Flags;
                    for(const int32 K:Kinds)Same+=K==Kind;
                    Kinds.Add(Kind);
                }
            }
            if(Same<Least){Least=Same;FMemory::Memcpy(Best,Draw,sizeof(Best));}
        }
        FMemory::Memcpy(Offer[Side],Best,sizeof(Best));
        const bool Wire=ForceJob>=0&&OC::IsLiveWire(uint8(ForceJob));
        if(!Side&&Wire){
            for(auto& Slot:Offer[0])Slot=OC::None;
            const bool Swap=FParse::Param(FCommandLine::Get(),TEXT("OperatorLiveWire"))?FMath::RandBool():bool(ForceJob&32);
            Offer[0][OC::Person(OC::LiveWire)]=OC::Offer(OC::Person(OC::LiveWire),OC::LiveWire&7,Swap);
        }
        if(!Side&&(Decoy||(ForceJob>=0&&OC::IsDoubleCross(uint8(ForceJob))))){
            for(auto& Slot:Offer[0])Slot=OC::None;
            const uint8 Code=Decoy?OC::FalseFlag:OC::DoubleCross;
            const bool Trial=FParse::Param(FCommandLine::Get(),Decoy?TEXT("OperatorFalseFlag"):TEXT("OperatorDoubleCross"));
            Offer[0][OC::Person(Code)]=Trial?OC::Offer(OC::Person(Code),Code&7,FMath::RandBool()):uint8(ForceJob&63);
        }
    }
    EachPlayer([&](AOperatorPlayer& P){
        const int32 Side=SideOf(P.Team);P.Plan=FOperatorPlan();P.Plan.Bank=Bank[P.Team];P.Plan.BanOffer=BanOffer[P.Team];P.bReady=false;
        for(int32 B=0;B<4;++B)P.Plan.Offers[B]=Offer[Side][B];
    });
    OfferOrgs();
}
void AOperatorMatch::Vote(AOperatorPlayer* Who,int32 B){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bBriefing||S->bLocked||B<0||B>3||Who->Team<0||Offer[SideOf(Who->Team)][B]==OC::None)return;
    Who->Plan.Mine=uint8(B);uint8 Count[4]={};
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==Who->Team&&P.Plan.Mine<4)++Count[P.Plan.Mine];});
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==Who->Team)for(int32 I=0;I<4;++I)P.Plan.Votes[I]=Count[I];});
}
void AOperatorMatch::Buy(AOperatorPlayer* Who,int32 I){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bBriefing||S->bLocked||I<0||I>=OC::Services||Who->Team<0)return;
    const int32 T=Who->Team,Price=OC::Service(I).Price;if(ServicesBought[T]&(1<<I)||Bank[T]<Price)return;
    if(!Authorize(Who,I,OC::Service(I).Name,Price))return;
    const int32 Was=Bank[T];Bank[T]-=Price;ServicesBought[T]|=1<<I;
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SPEND round=%d team=%d what=%d price=%d bank=%d-%d"),S->Round,T,I,Price,Was,Bank[T]);
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Bank=Bank[T];P.Plan.Bought|=1<<I;}});
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T&&&P!=Who)P.ClientNote(FString::Printf(TEXT("%s bought %s"),*Who->GetPlayerName(),OC::Service(I).Name));});
}
void AOperatorMatch::Lock(){
    ClearRequest(0);ClearRequest(1);
    auto* S=State();S->bLocked=true;EachPlayer([](AOperatorPlayer& P){P.bReady=false;});
    for(int32 Side=0;Side<2;++Side){
        const int32 Team=Side?1-S->Attack:S->Attack;int32 Count[4]={},Best=-1;
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==Team&&P.Plan.Mine<4)++Count[P.Plan.Mine];});
        TArray<int32> Order={0,1,2,3};for(int32 I=3;I>0;--I)Order.Swap(I,FMath::RandRange(0,I));   // Ties and silence are settled at random.
        for(const int32 B:Order)if(Offer[Side][B]!=OC::None&&(Best<0||Count[B]>Count[Best]))Best=B;
        Job[Side]=Offer[Side][Best];
#if !UE_BUILD_SHIPPING
        if(const int32 Force=Side?ForceSetup:ForceJob;Force>=0&&(Side||(!Decoy&&!OC::IsDoubleCross(uint8(Force))&&!OC::IsLiveWire(uint8(Force))))){Job[Side]=uint8(Force&63);Best=OC::Person(Job[Side]);}
#endif
        Rested[Side][Best]=S->Round+1;
        // A team of bots spends spare money now and then.
        bool Human=false;EachPlayer([&](AOperatorPlayer& P){Human|=P.Team==Team;});
        uint8& Bought=ServicesBought[Team];
        if(!Human&&!Bought&&Bank[Team]>18000&&FMath::FRand()<.4f){const int32 I=FMath::RandRange(0,OC::Services-1);Bank[Team]-=OC::Service(I).Price;Bought=1<<I;}
        LockOrgs(Team,Human);
        if(Bought&(1<<OC::Embargo)){Banned[1-Team]=BanOffer[Team];EachPlayer([&](AOperatorPlayer& P){if(P.Team!=Team)P.Plan.Banned=BanOffer[Team];});}
        bRacket[1-Side]=(Bought&(1<<OC::Racket))!=0;
        EachPlayer([&](AOperatorPlayer& P){if(P.Team!=Team)P.Plan.bJammed=(Bought&(1<<OC::Jammer))!=0;else P.Plan.Job=Job[Side];});
    }
    // Bots go for the easy goal a little more often than the hard one.
    Target=OC::GoalIndex(Job[0],0)^(FMath::FRand()<.6f?0:1);
    S->SetLayout(OC::GoalAt(1,Job[1],0).Layout,OC::GoalAt(1,Job[1],1).Layout);
    const double BeginBuild=FPlatformTime::Seconds();
    if(!Grid.Build(GetWorld(),Area,Starts[0][0].GetLocation()*FVector(1,1,0))||!PlaceBoxes()){
        bReady=false;
        S->Reason=TEXT("Layout failed validation. Check the server log.");
        S->bLocked=false;SetPhase(EOperatorPhase::Waiting,0);
        UE_LOG(LogTemp,Error,TEXT("OPERATOR failed navigation or device placement for %d/%d"),int32(S->Layout[0]),int32(S->Layout[1]));
        return;
    }
    const double BuiltIn=FPlatformTime::Seconds()-BeginBuild;
    UE_LOG(LogTemp,Display,TEXT("OPERATOR live layout %.1f ms"),BuiltIn*1000);
    S->EndsAt=float(S->GetServerWorldTimeSeconds())+LockTime+float(BuiltIn);
    S->Exit=Exits[0];
    for(int32 I=0;I<2;++I){Trophies[I]->Carrier=nullptr;Trophies[I]->bHome=true;Trophies[I]->Place(AOperatorItem::Trophy,I,Site(I));}
    Bomb->Carrier=nullptr;Bomb->bPlanted=false;Bomb->Place(AOperatorItem::Bomb,0,FVector(0,0,-2000));
    // Stash A tells you about site A, and is always over on B's side of the map. The other way round for B.
    for(int32 I=0;I<3;++I){
        const auto& Spots=I<2?StashSpots[I]:DropSpots;Caches[I]->bOpen=false;
        Caches[I]->Place(I<2?AOperatorItem::Stash:AOperatorItem::Drop,I<2?I:0,Grid.Snap(Spots[FMath::RandRange(0,Spots.Num()-1)]));
    }
    // Someone carries the bomb or is the VIP. A person if there is one, so it isn't left to a bot.
    TArray<AOperatorCharacter*> Team;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->Controller)Team.Add(*It);
    if(Decoy)AssignDevices(Team);
    else if(Team.ContainsByPredicate([](const auto* C){return C->IsPlayerControlled();}))Team.RemoveAll([](const auto* C){return !C->IsPlayerControlled();});
    Vip=nullptr;bVipDown=false;
    if(!Decoy&&!Team.IsEmpty()){
        auto* One=Team[FMath::RandRange(0,Team.Num()-1)];
        if(Wants(EOperatorWork::Plant))Bomb->Carrier=One;
        if(WantsVip()){Vip=One;EachPlayer([&](AOperatorPlayer& P){if(P.Team==S->Attack)P.Plan.Vip=One;});}
    }
    GiveGifts();
    for(int32 T=0;T<2;++T){
        // Attackers split up to reach their site. Defenders spread out.
        static const int32 Keep[][5]={{0,2,2,1,0},{2,2,0,1,2},{2,0,2,0,1},{2,1,0,2,0}};
        const int32 Weak=OC::GoalIndex(Job[1],1);   // More defenders go to the weak site.
        const bool Attacking=T==S->Attack;const int32 Pick=FMath::RandRange(0,3);const float Mood=FMath::FRandRange(.55f,1.35f);int32 N=0;
        int Helpers[3]={};
        if(Attacking&&Decoy&&bSimGroup){
            int32 Seat=0;
            for(const auto& B:Bots)if(B&&B->GetPlayerState<AOperatorPlayer>()->Team==T){
                const APawn* Pawn=B->GetPawn();
                if(Pawn&&Pawn!=Bomb->Carrier.Get()&&Pawn!=Decoy->Carrier.Get())
                    ++Helpers[OperatorRules::AttackLane(Pick,Seat,Target,false)];
                ++Seat;
            }
        }
        int32 FakeLane=-1,Skipped=0,OriginalLane=-1;
        for(auto& B:Bots)if(B&&B->GetPlayerState<AOperatorPlayer>()->Team==T){
            const bool Fake=Attacking&&Decoy&&Decoy->Carrier&&Decoy->Carrier.Get()==B->GetPawn();
            int32 Lane=Attacking?OperatorRules::AttackLane(Pick,N,Target,Fake&&bSimFlagLanes)
                :(Weak?Keep[Pick][N%5]:2-Keep[Pick][N%5]);
            if(Fake){
                OriginalLane=Lane;
                if(bSimGroup)Lane=OperatorRules::SupportedLane(Lane,Helpers);
            }
            B->NewRound(Attacking,Target,Lane,Mood*FMath::FRandRange(.6f,1.4f),Level);
            if(Fake)FakeLane=Lane;
            if(B->HeadingToSite())++Skipped;
            ++N;
        }
        if(Attacking&&SimRounds>0){
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_ROUTE round=%d job=%d setup=%d old=%d split=%d target=%d lane=%d skipped=%d go=%.3f quick=%d group=%d planned=%.3f original=%d"),
                int32(S->Round),int32(Job[0]),int32(Job[1]),int32(bSimOldClock),int32(bSimFlagLanes),Target,FakeLane,Skipped,GoAt,
                int32(bSimQuick),int32(bSimGroup),PlannedGo,OriginalLane);
        }
    }
    OpenShop();
    S->ForceNetUpdate();
}
void AOperatorMatch::StartRound(){
    bRetreatChecked=false;RetreatGoals.Reset();
    if(!State()->Lifts.IsEmpty()){
        ++State()->TowerRound;State()->ExtractEnds=0;
        for(auto& Pad:State()->Lifts){Pad.Cycle=0;Pad.SealAt=Pad.LastSealAt=0;}
    }
    auto* S=State();++S->Round;S->Reason.Reset();S->Winner=-1;S->bLastPush=S->bLocked=false;S->FuseEnds=0;S->FuseSite=S->Loose=-1;S->RelaySite=-1;S->RelayEnds=0;
    if(Decoy){
        Signals={};PublishSignals();
        for(auto* Device:{Bomb.Get(),Decoy.Get()}){
            Device->Carrier=nullptr;Device->bPlanted=false;Device->PickAfter=0;
            Device->Place(AOperatorItem::Bomb,0,FVector(0,0,-2000));
        }
    }
    if(bFloorViews)AdvanceTowerView();
    // Halves of six, then overtime with the sides alternating every round.
    const int32 Past=S->Round-1;S->bOvertime=SimRounds==0&&Past>=ContractMatch::MaxRounds;
    S->Attack=int8(S->bOvertime?Past%2:ContractMatch::Attacker(Past));
    for(int32 I=0;I<2;++I){Capture[I]=0;S->Capture[I]=S->Taking[I]=0;LoudUntil[I]=0;}
    if(Turret)Turret->Destroy();Turret=nullptr;bTrap[0]=bTrap[1]=false;
    for(auto& G:Guns)if(G)G->Destroy();
    for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)It->Destroy();
    for(auto& K:Kits)if(K)K->Destroy();
    Hits.Reset();Kits.Reset();Guns.Reset();Marked.Reset();bDoubled=false;MarkAt=0;bIntel=false;Hands.Reset();NoiseAt=-10;PushUntil=0;
    // Admit reservations only at the boundary, before bot fill and wallet assignment.
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* P=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr;
        if(P&&P->PendingTeam>=0){P->Team=P->PendingTeam;P->PendingTeam=-1;P->ForceNetUpdate();}
    }
    S->bLobby=false;
    FillTeams();
    {int32 People[2]={},Waiting=0;for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(const auto* P=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr){if(P->Team>=0)++People[P->Team];else ++Waiting;}
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SEATS round=%d people=%d-%d waiting=%d"),S->Round,People[0],People[1],Waiting);}
    FirstContact=-1;HuntSite=-1;HuntFinished=0;
    // Sometimes a rush. Otherwise they look around first, longer where there is more to look at.
    PlannedGo=FMath::FRand()<.2f?FMath::FRandRange(6.f,11.f):FarApart()?FMath::FRandRange(34.f,62.f):FMath::FRandRange(24.f,48.f);
    GoAt=OperatorRules::PushTime(PlannedGo,bSimQuick);
    TArray<AController*> Teams[2];
    for(FConstControllerIterator It=GetWorld()->GetControllerIterator();It;++It)
        if(auto* C=It->Get())if(const auto* PS=C->GetPlayerState<AOperatorPlayer>();PS&&PS->Team>=0)Teams[PS->Team].Add(C);
    // A new half starts even, as does the whole match. Overtime guarantees a full buy.
    const bool Fresh=S->Round==1||S->Round==ContractMatch::MaxRounds/2+1;
    if(Fresh)for(int32 T=0;T<2;++T){Bank[T]=4000;Losses[T]=0;S->LossRow[T]=0;}
    if(S->bOvertime)for(int32& B:Bank)B=FMath::Max(B,20000);
    for(int32 T=0;T<2;++T){
        TArray<FTransform> Places=Starts[T==S->Attack?0:1];for(int32 I=Places.Num()-1;I>0;--I)Places.Swap(I,FMath::RandRange(0,I));
        for(int32 I=0;I<Teams[T].Num();++I){
            auto* C=Teams[T][I];const FTransform& At=Places[I%Places.Num()];
            auto* P=Cast<AOperatorCharacter>(C->GetPawn());
            if(!P){
                FActorSpawnParameters How;How.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                P=GetWorld()->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),At,How);if(!P)continue;
                C->Possess(P);
            }
            auto* PS=C->GetPlayerState<AOperatorPlayer>();
            const bool Lived=S->Lifts.IsEmpty()?(P->IsAlive()&&!Fresh&&PS->Own[1]!=OC::None):RestoreTransfer(P,PS,Fresh);
            if(!Lived){PS->Own[0]=OC::None;PS->Own[1]=OperatorArmory::Free(T==S->Attack);P->Armor=0;P->bHelmet=P->bKit=false;for(uint8& N:PS->Nade)N=0;}
            P->SetTeam(T,I);P->Revive(At);Equip(PS,P);P->bFrozen=true;P->SetUsing(false);
            const FRotator Face(0,At.Rotator().Yaw,0);
            C->SetControlRotation(Face);if(auto* PC=Cast<APlayerController>(C))PC->ClientSetRotation(Face);
        }
    }
    if(bEconomy)EconomyStart();
    MakeOffers();S->bBriefing=BriefTime>0;SetPhase(EOperatorPhase::Ready,S->bBriefing?BriefTime:PlanTime);BriefTime=0;
}
void AOperatorMatch::GoLive(){
    if(bEconomy)EconomyClose();
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)It->bFrozen=false;
    LiveAt=NextTick=GetWorld()->GetTimeSeconds();PingAt=0;BlastAt=LiveAt+6;DropAt=LiveAt+FMath::FRandRange(18.f,30.f);
    ClearRequest(0);ClearRequest(1);
    SetPhase(EOperatorPhase::Live,RoundTime);StartBets();
    for(int32 T=0;T<2;++T){BossSays(T,OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)])).Gift.Hello);CallAt[T]=LiveAt+2;SamePlace[T]=WarnAt[T]=0;}
}

// --- Playing --------------------------------------------------------------------------
void AOperatorMatch::Alive(int32 (&Count)[2]) const{
    Count[0]=Count[1]=0;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team>=0&&It->Controller)++Count[It->Team];
}
bool AOperatorMatch::MayGo(const AOperatorCharacter* C) const{
    return OperatorRules::MayPush(bSimOldClock||IsLive(),LiveFor(),GoAt,Vip.Get()==C);
}
bool AOperatorMatch::IsQuiet(int32 I) const{return Goal(I).Work==EOperatorWork::Hold&&Goal(I).Flags&OperatorHold::Quiet;}
bool AOperatorMatch::HasRadar(int32 Team) const{
    const auto* S=State();
    return !(ServicesBought[1-Team]&(1<<OC::Jammer))&&!(S->BlackBy==1-Team&&S->Dark()>0);
}
void AOperatorMatch::Rethink(int32 Weak){
    // Only before they set off. The weak site gets likelier once somebody has seen it.
    if(!Going()&&!Gathering()&&FMath::FRand()<.7f)Target=Weak;
}
bool AOperatorMatch::IsLoud(const FVector& At) const{
    for(int32 I=0;I<2;++I)if(GetWorld()->GetTimeSeconds()<LoudUntil[I]&&FVector::Dist2D(At,Sites[I])<1500)return true;
    return false;
}
void AOperatorMatch::OnNoise(const AOperatorCharacter* Who,float Radius_){
    if(!State()||State()->Phase!=EOperatorPhase::Live||Who->Team!=State()->Attack)return;
    if(Radius_>5000&&HasPerk(1,OC::MuzzleWatch))Marked.Add(const_cast<AOperatorCharacter*>(Who),GetWorld()->GetTimeSeconds()+1.5f);
    for(int32 I=0;I<2;++I)if(IsQuiet(I)&&FVector::Dist2D(Who->GetActorLocation(),Sites[I])<Radius(I)){
        if(Capture[I]>.1f)Tell(Who->Team,TEXT("Too loud. The hold starts again"));
        Capture[I]=0;NoiseAt=GetWorld()->GetTimeSeconds();
    }
}
void AOperatorMatch::OnHurt(AOperatorCharacter* Who,AController* By,float Amount){
    auto* PS=By?By->GetPlayerState<AOperatorPlayer>():nullptr;if(!PS||PS->Team==Who->Team||State()->Phase!=EOperatorPhase::Live)return;
    PS->Damage+=FMath::RoundToInt(Amount);Hits.FindOrAdd(Who).FindOrAdd(By)+=Amount;
}
void AOperatorMatch::OnDown(AOperatorCharacter* Who,AController* By,bool bHead){
    auto* Lost=Who->GetPlayerState<AOperatorPlayer>();auto* Won_=By?By->GetPlayerState<AOperatorPlayer>():nullptr;auto* S=State();
    if(Extracting()){
        if(Lost){Lost->Transfer.Outcome=EOperatorExit::Killed;Lost->ForceNetUpdate();}
        LetGo(Who);return;
    }
    if(SimRounds>0&&S->Phase==EOperatorPhase::Live&&Who->Team==S->Attack){
        const bool HadFake=Decoy&&Decoy->Carrier==Who;
        int32 NearestCm=-1;
        if(HadFake)for(const auto& B:Bots)if(B){
            const auto* Mate=Cast<AOperatorCharacter>(B->GetPawn());
            if(!Mate||Mate==Who||Mate==Bomb->Carrier.Get()||Mate->Team!=Who->Team||!Mate->IsAlive())continue;
            const int32 Cm=FMath::RoundToInt(FVector::Dist(Feet(Who),Feet(Mate)));
            if(NearestCm<0||Cm<NearestCm)NearestCm=Cm;
        }
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_LOSS at=%.3f fake=%d nearest=%d"),LiveFor(),int32(HadFake),NearestCm);
    }
    if(S->Phase==EOperatorPhase::Live&&SideOf(Who->Team)&&OperatorRules::OpposingKill(Won_?Won_->Team:-1,Who->Team))for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Hunt&&FVector::Dist2D(Who->GetActorLocation(),Sites[I])<OnSite){
        if(Who->bKit&&!bPatched[I]){bPatched[I]=true;Tell(Who->Team,TEXT("Their kit saved them from the hit list. That one didn't count"));Tell(S->Attack,TEXT("They had a kit. That one didn't count"));continue;}
        ++Fell[I];
        if(Fell[I]>=Goal(I).Need&&HuntSite<0&&OperatorRules::BeforeFuse(S->GetServerWorldTimeSeconds(),S->FuseEnds)){
            HuntSite=I;HuntFinished=S->GetServerWorldTimeSeconds();
        }
        if(Fell[I]<Goal(I).Need)Tell(S->Attack,FString::Printf(TEXT("%d of %d down at %s"),Fell[I],Goal(I).Need,I?TEXT("B"):TEXT("A")));Reveal(1);}
    if(SideOf(Who->Team))for(int32 I=0;I<2;++I)if(FVector::Dist2D(Who->GetActorLocation(),Sites[I])<1500)LostAt[I]=GetWorld()->GetTimeSeconds();
    if(!Accused.IsEmpty())++SentryKills;
    if(bEconomy&&S->Phase==EOperatorPhase::Live&&Who->Team>=0&&Economy.FirstDown[Who->Team]<0)Economy.FirstDown[Who->Team]=LiveFor();
    if(S->Phase==EOperatorPhase::Live){if(Lost)++Lost->Deaths;if(Won_&&Won_!=Lost){++Won_->Kills;Won_->HeadKills+=bHead;}
        if(const auto* All=Hits.Find(Who))for(const auto& H:*All)if(H.Key.IsValid()&&H.Key.Get()!=By&&H.Value>=40)if(auto* Help=H.Key->GetPlayerState<AOperatorPlayer>())++Help->Assists;}
    const auto* Doer=By&&Won_!=Lost?Cast<AOperatorCharacter>(By->GetPawn()):nullptr;const uint8 With=Blame!=255?Blame:Doer?Doer->Gun->Held(Doer->Gun->InHand()):OperatorArmory::None;
    if(Doer&&With<OperatorArmory::Items)++GunKills[With];
    if(Lost&&Cast<APlayerController>(Who->Controller)){
        auto Dealt=[&](const AOperatorCharacter* To,const AController* From){const auto* All=To?Hits.Find(const_cast<AOperatorCharacter*>(To)):nullptr;const float* N=All&&From?All->Find(const_cast<AController*>(From)):nullptr;return N?FMath::RoundToInt(*N):0;};
        Lost->ClientDown(Doer&&Won_?Won_->GetPlayerName():Accused,Doer?Doer->Team:int8(1-Who->Team),With,bHead,Doer?FMath::CeilToInt(Doer->Health):0,Dealt(Doer,Who->Controller),Dealt(Who,By));
    }
    S->MulticastKill(Won_&&Won_!=Lost?Won_->GetPlayerName():Accused,Lost?Lost->GetPlayerName():FString(TEXT("?")),Won_?Won_->Team:Accused.IsEmpty()?-1:1-Who->Team,bHead,With);
    if(const auto* B=By&&S->Phase==EOperatorPhase::Live?Cast<AOperatorBot>(By):nullptr;B&&Won_&&Won_!=Lost&&GetWorld()->GetTimeSeconds()>CallAt[Won_->Team]&&FMath::FRand()<.5f){
        CallAt[Won_->Team]=GetWorld()->GetTimeSeconds()+3;Say(Won_->Team,Won_->GetPlayerName(),FString::Printf(TEXT("%s, %s"),FMath::RandBool()?TEXT("Got one"):TEXT("One down"),*PlaceName(Who->GetActorLocation())));}
    if(Who->Team>=0){BetOnKill(Won_&&Won_!=Lost?Won_->Team:-1,Who->Team,bHead);if(S->Phase==EOperatorPhase::Live)Fallen(Who);}
    LetGo(Who);
}
void AOperatorMatch::LetGo(AOperatorCharacter* Who){
    auto* S=State();
    // Whatever they carried stays where they fell.
    for(AOperatorItem* I:{Trophies[0].Get(),Trophies[1].Get(),Bomb.Get(),Decoy.Get()})if(I&&I->Carrier==Who){const FVector At=Grid.Snap(I->Where());I->Carrier=nullptr;I->At=At;I->ForceNetUpdate();DeviceLog(TEXT("dropped"),I);}
    if(const int32 Slot=Who->Gun->HasMain()?0:1;CanFight()&&!Who->bUnarmed&&(!Slot||Who->Gun->Held(1)!=OperatorArmory::Free(!SideOf(Who->Team))))Leave(Who,Slot,Feet(Who)+Who->GetActorRightVector()*85);
    for(auto& G:Guns)if(G&&G->Keeper==Who)G->Keeper=nullptr;   // Anyone's now.
    if(Who->bKit){
        Who->bKit=false;
        if(CanFight()){auto* K=GetWorld()->SpawnActor<AOperatorItem>();K->PickAfter=GetWorld()->GetTimeSeconds()+.6f;K->Place(AOperatorItem::Kit,0,Grid.Snap(Feet(Who)-Who->GetActorRightVector()*60));Kits.Add(K);}
    }
    Who->bHauling=false;
    const bool Early=S->Phase==EOperatorPhase::Ready&&S->bLocked;   // Gone before it began: somebody else does it, and it costs nothing.
    if(Vip.Get()==Who&&(Early||S->Phase==EOperatorPhase::Live)){
        AOperatorCharacter* Next=nullptr;if(Early||(!bDoubled&&HasPerk(0,OC::BodyDouble)))for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=Who&&It->Team==Who->Team&&It->IsAlive()&&It->Controller&&(!Next||It->IsPlayerControlled()))Next=*It;
        if(Next){bDoubled|=!Early;Vip=Next;EachPlayer([&](AOperatorPlayer& P){if(P.Team==S->Attack){P.Plan.Vip=Next;P.ClientNote(P.GetPawn()==Next?FString(TEXT("You are the VIP now")):TEXT("The VIP is now ")+Next->GetPlayerState()->GetPlayerName());}});}
        else{
            bVipDown=true;const bool Back=Orgs[S->Attack].State==1&&Returning[S->Attack].Get()==Who->Controller,Other=!NeedsVip(0)||!NeedsVip(1);
            if(Other&&!Back&&NeedsVip(Target))Target=1-Target;   // Bots turn to the goal that's left.
            Tell(S->Attack,Back?TEXT("The VIP is down, but back in 6 seconds"):Other?FString::Printf(TEXT("The VIP is down. Only %s is left"),NeedsVip(0)?TEXT("B"):TEXT("A")):FString(TEXT("The VIP is down. Eliminate the defenders")));Tell(1-S->Attack,TEXT("Their VIP is down"));}
    }
}
AOperatorItem* AOperatorMatch::Leave(AOperatorCharacter* Who,int32 Slot,const FVector& Where){
    if(Guns.Num()>=PoolLimit){
        const int32 Old=Guns.IndexOfByPredicate([](const auto& Item){return !Item||!Item->Keeper.IsValid();});
        if(Old!=INDEX_NONE){if(Guns[Old])Guns[Old]->Destroy();Guns.RemoveAt(Old);}
    }
    auto* G=GetWorld()->SpawnActor<AOperatorItem>();G->PickAfter=GetWorld()->GetTimeSeconds()+.6f;G->Rounds=Who->Gun->AmmoIn(Slot);G->Place(AOperatorItem::Gun,Who->Gun->Held(Slot),Grid.Snap(Where));Guns.Add(G);return G;
}
AOperatorItem* AOperatorMatch::GunFor(const AOperatorCharacter* C) const{
    AOperatorItem* Best=nullptr;const FVector Me=Feet(C);float Near=130;const bool Own=C->bUnarmed;
    for(const auto& G:Guns)if(G&&GetWorld()->GetTimeSeconds()>=G->PickAfter&&FMath::Abs(G->At.Z-Me.Z)<110)
        if(const float D=FVector::Dist2D(G->At,Me);D<Near&&(!G->Keeper.IsValid()||G->Keeper==C)&&(Own||G->Site!=C->Gun->Held(OperatorArmory::SlotOf(G->Site)))&&Reachable(C,G->At)){Near=D;Best=G;}
    return Best;
}
void AOperatorMatch::DropKey(AOperatorCharacter* Who){
    if(Extracting())ResolveSeals();
    auto* S=State();if(!Who||!Who->IsAlive())return;
    if(S->Phase==EOperatorPhase::Ready){PutInPool(Who->GetPlayerState<AOperatorPlayer>());return;}
    if(!CanFight()||Who->NadeAim>=0)return;
    Who->SetUsing(false);
    if(!Who->bHauling){   // Throw the gun in front of you, for a teammate or for good.
        const int32 I=Who->Gun->HasMain()?0:1;const uint8 Item=Who->Gun->Held(I),Spare=OperatorArmory::Free(!SideOf(Who->Team));if(Who->bUnarmed||Item==OperatorArmory::None||(I&&Item==Spare))return;
        auto* G=Leave(Who,I,Feet(Who)+Who->GetActorForwardVector()*110);G->PickAfter=GetWorld()->GetTimeSeconds()+1;if(auto* PS=Who->GetPlayerState<AOperatorPlayer>())PS->Own[I]=I?Spare:uint8(OperatorArmory::None);
        if(I){const auto* W=OperatorArmory::Gun(Spare);Who->Gun->Put(1,Spare,FIntPoint(W->Magazine,W->Reserve));}else{const FIntPoint Left=Who->Gun->AmmoIn(1);Who->Gun->Put(0,OperatorArmory::None,FIntPoint::ZeroValue);Who->Gun->Put(1,Who->Gun->Held(1),Left);}
        Who->ForceNetUpdate();return;
    }
    if(!Who->bUnarmed){
        Who->Gun->Halt();Who->bUnarmed=true;Who->ForceNetUpdate();
        const int32 Slot=Who->Gun->HasMain()?0:1;
        auto* G=Leave(Who,Slot,Feet(Who));G->Keeper=Who;
        // The ground item owns the ammo. Keep a valid fallback slot while unarmed.
        auto* PS=Who->GetPlayerState<AOperatorPlayer>();
        if(Slot==0){
            const FIntPoint Secondary=Who->Gun->AmmoIn(1);
            Who->Gun->Put(0,OperatorArmory::None,FIntPoint::ZeroValue);
            Who->Gun->Put(1,Who->Gun->Held(1),Secondary);
            if(PS)PS->Own[0]=OperatorArmory::None;
        }else{
            const uint8 Spare=OperatorArmory::Free(!SideOf(Who->Team));
            const auto* W=OperatorArmory::Gun(Spare);
            Who->Gun->Put(1,Spare,FIntPoint(W->Magazine,W->Reserve));
            if(PS)PS->Own[1]=Spare;
        }
        return;
    }
    if(S->Loose<0)return;auto* I=Trophies[S->Loose].Get();if(I->Carrier!=Who)return;
    I->At=Grid.Snap(Feet(Who)+Who->GetActorRightVector()*85);I->Carrier=nullptr;I->PickAfter=GetWorld()->GetTimeSeconds()+1.5f;I->ForceNetUpdate();Who->bHauling=false;
}
void AOperatorMatch::Reveal(int32 ToSide){
    if(Revealed[ToSide])return;
    Revealed[ToSide]=true;
    if(!ToSide){
        ReportedSite[0]=0;ReportedSite[1]=1;
        Rethink(OC::GoalIndex(Job[1],1));
    }
    const int32 Team=ToSide?1-State()->Attack:State()->Attack;
    EachPlayer([&](AOperatorPlayer& P){
        if(P.Team!=Team||P.Plan.Seen!=OC::None)return;
        P.Plan.Seen=Job[1-ToSide];if(!ToSide){P.Plan.SeenSites=3;P.Plan.Fooled=0;}
        P.ClientNote(FString::Printf(TEXT("%s contract: %s"),ToSide?TEXT("Attackers'"):TEXT("Defenders'"),OC::Job(1-ToSide,Job[1-ToSide]).Name));
    });
}
float AOperatorMatch::UseTime(EOperatorUse What,int32 Near,bool bKit) const{
    const float Slow=HasPerk(1,OC::Reinforced)?1.35f:1,Quick=bKit?.6f:1,Half=bKit?.5f:1;
    if(What==EOperatorUse::RemoteDefuse)return OperatorDoubleCross::Shutdown;
    switch(What){case EOperatorUse::TakeTrophy:return Goal(Near).Seconds*(HasPerk(0,OC::LightFingers)?.5f:1)*Slow*Quick;case EOperatorUse::Deny:return 2.5f*Half;case EOperatorUse::PlantBomb:return Goal(Near).Arm*(HasPerk(0,OC::ShortFuse)?.5f:1)*Slow*Quick;case EOperatorUse::Defuse:return bKit?OC::DefuseKit:OC::DefuseBare;case EOperatorUse::OpenStash:return 2.5f*Half;case EOperatorUse::OpenDrop:return 2*Half;case EOperatorUse::TakeGun:return .35f;case EOperatorUse::CutBox:return Goal(Near).Arm*(HasPerk(0,OC::ShortFuse)?.5f:1)*Slow*Quick;case EOperatorUse::FixBox:return 5*Half;default:return 1;}
}
bool AOperatorMatch::Reachable(const AOperatorCharacter* C,const FVector& At) const{
    const FVector Start=Feet(C)+FVector(0,0,75);
    return !GetWorld()->LineTraceTestByObjectType(Start,At+FVector(0,0,30),
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(OperatorReach),false,C));
}
EOperatorUse AOperatorMatch::CanUse(const AOperatorCharacter* C,AOperatorItem** OutItem) const{
    const FVector Me=Feet(C);const int32 Side=SideOf(C->Team);
    auto Pick=[OutItem](AOperatorItem* Item,EOperatorUse Action){if(OutItem)*OutItem=Item;return Action;};
    auto Close=[&](const AOperatorItem* Item,float R){
        const FVector W=Item->Where();
        return FVector::Dist2D(W,Me)<R&&FMath::Abs(W.Z-Me.Z)<110&&Reachable(C,W);
    };
    if(!Side)for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Carry&&Trophies[I]->bHome&&State()->Loose<0&&(!(Goal(I).Flags&OperatorHold::Vip)||Vip.Get()==C)&&Close(Trophies[I],190))return Pick(Trophies[I],EOperatorUse::TakeTrophy);
    AOperatorItem* HeldDevice=Decoy&&Decoy->Carrier==C?Decoy.Get():Bomb.Get();
    if(!Side&&HeldDevice->Carrier==C&&!HeldDevice->bPlanted)for(int32 I=0;I<2;++I){
        if(Decoy&&!Signals.CanPlant(HeldDevice==Decoy.Get(),I))continue;
        if(Goal(I).Work==EOperatorWork::Plant&&FVector::Dist2D(Me,Sites[I])<Radius(I)&&FMath::Abs(Me.Z-Site(I).Z)<80&&Grid.Free(Me)&&Reachable(C,Grid.Snap(Me))&&FMath::Abs(Grid.Snap(Me).Z-Site(I).Z)<80)
            return Pick(HeldDevice,EOperatorUse::PlantBomb);
    }
    if(Side&&Decoy&&Decoy->bPlanted&&Close(Decoy,140))return Pick(Decoy,EOperatorUse::Defuse);
    if(Side&&Bomb->bPlanted&&Close(Bomb,140))return Pick(Bomb,EOperatorUse::Defuse);
    if(Side&&Bomb->bPlanted&&State()->RelaySite>=0){
        const auto* S=State();const int32 I=S->RelaySite;
        const auto* Active=Hands.Find(const_cast<AOperatorCharacter*>(C));
        // A completed hold may be settling a frame late. Only gate new starts.
        const bool Started=Active&&Active->What==EOperatorUse::RemoteDefuse;
        if((Started||OperatorDoubleCross::CanStart(S->GetServerWorldTimeSeconds(),S->FuseEnds))&&
            OperatorDoubleCross::InRing(FVector::Dist2D(Me,Sites[I]),Me.Z-Site(I).Z,Radius(I))&&
            Grid.Free(Me)&&Reachable(C,Grid.Snap(Me))&&FMath::Abs(Grid.Snap(Me).Z-Site(I).Z)<80)
            return Pick(Bomb,EOperatorUse::RemoteDefuse);
    }
    for(const auto& B:Boxes)if(B&&Goal(B->Site).Work==EOperatorWork::Cut&&B->bOpen==!Side&&Close(B,130))
        return Pick(B,Side?EOperatorUse::FixBox:EOperatorUse::CutBox);
    for(int32 I=0;I<3;++I)if(Caches[I]->bOpen&&Close(Caches[I],150))
        return Pick(Caches[I],Side?EOperatorUse::Deny:I<2?EOperatorUse::OpenStash:EOperatorUse::OpenDrop);
    if(C->bUnarmed||!C->bHauling)if(auto* Gun=GunFor(C))return Pick(Gun,EOperatorUse::TakeGun);
    return Pick(nullptr,EOperatorUse::None);
}
void AOperatorMatch::Use(AOperatorCharacter* C,EOperatorUse What,AOperatorItem* TargetItem,double Finish){
    auto* S=State();const FVector Me=Feet(C);const int32 Side=SideOf(C->Team);
    switch(What){
    case EOperatorUse::TakeTrophy:{
        const int32 I=TargetItem->Site;
        Trophies[I]->Carrier=C;C->bHauling=true;Trophies[I]->bHome=false;S->Loose=int8(I);S->Exit=Exits[Goal(I).bNearExit?1:0];PingAt=0;S->MulticastSound(AOperatorState::Alert,Me);Reveal(1);
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team)P.ClientNote(&P==C->GetPlayerState()?FString(TEXT("You have the trophy")):C->GetPlayerState()->GetPlayerName()+TEXT(" has the trophy"));});break;}
    case EOperatorUse::PlantBomb:{
        const int32 I=FVector::Dist2D(Me,Sites[0])<FVector::Dist2D(Me,Sites[1])?0:1;
        const double Duration=Goal(I).Seconds-(HasPerk(0,OC::ShortFuse)?5:0);
        if(Decoy){
            if(!Signals.Plant(TargetItem==Decoy.Get(),I,Finish,Duration))return;
            PublishSignals();
        }else{
            S->FuseSite=int8(I);S->FuseEnds=Finish+Duration;
            S->RelaySite=int8(OperatorDoubleCross::Relay(OC::IsDoubleCross(Job[0]),I));
            if(S->RelaySite>=0)S->ForceNetUpdate();
        }
        TargetItem->Carrier=nullptr;TargetItem->At=Grid.Snap(Me);TargetItem->bPlanted=true;TargetItem->Site=uint8(I);
        TargetItem->ForceNetUpdate();S->MulticastSound(AOperatorState::Alert,Me);Reveal(1);DeviceLog(TEXT("planted"),TargetItem);
        int32 Count[2];Alive(Count);UE_LOG(LogTemp,Display,TEXT("OPERATOR_PLANT at=%.1f fuse=%.0f attackers=%d defenders=%d"),LiveFor(),Finish+Duration-S->GetServerWorldTimeSeconds(),Count[S->Attack],Count[1-S->Attack]);break;}
    case EOperatorUse::RemoteDefuse:
        if(S->RelaySite<0||!Bomb->bPlanted||TargetItem!=Bomb.Get()||!Side||Finish>=S->FuseEnds)return;
        Bomb->bPlanted=false;S->FuseEnds=0;S->MulticastSound(AOperatorState::Defused,Me);
        EndRound(C->Team,FString::Printf(TEXT("Remote shutdown from %s"),S->RelaySite?TEXT("B"):TEXT("A")),AOperatorState::Defused_);break;
    case EOperatorUse::Defuse:
        if(Decoy){
            const auto Result=Signals.InspectSite(TargetItem->Site,Finish);
            if(Result==OperatorFalseFlag::Effect::ClearDecoy){ClearDecoy();return;}
            if(Result!=OperatorFalseFlag::Effect::Defused)return;
        }
        Bomb->bPlanted=false;S->FuseEnds=0;S->MulticastSound(AOperatorState::Defused,Me);EndRound(C->Team,TEXT("Bomb defused"),AOperatorState::Defused_);break;
    case EOperatorUse::CutBox:case EOperatorUse::FixBox:{
        AOperatorItem* B=TargetItem;
        B->bOpen=Side!=0;B->ForceNetUpdate();const int32 I=B->Site,Cut=CutAt(I);Capture[I]=float(Cut)/OC::Boxes;S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));
        S->MulticastSound(AOperatorState::Defused,Me);if(!Side)Reveal(1);
        if(Cut<OC::Boxes){Tell(S->Attack,Side?FString::Printf(TEXT("They switched a fuse box back on at %s"),I?TEXT("B"):TEXT("A")):FString::Printf(TEXT("%d of %d boxes off at %s"),Cut,OC::Boxes,I?TEXT("B"):TEXT("A")));if(Side)Tell(C->Team,TEXT("Fuse box back on"));else Tell(1-C->Team,FString::Printf(TEXT("They are cutting the power at %s"),I?TEXT("B"):TEXT("A")));}
        else EndRound(S->Attack,FString::Printf(TEXT("Power cut at %s"),I?TEXT("B"):TEXT("A")),AOperatorState::Held,I);
        break;}
    case EOperatorUse::OpenStash:{
        const int32 It=TargetItem->Site;
        Feat(C->Team,EOperatorFeat::Intel);++Opened;
        Caches[It]->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
        const int32 About=Caches[It]->Site;const bool Lie=ReportedSite[About]!=About&&HasPerk(1,OC::TallTales);const int32 Told=Lie?1-About:About;
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team){if(!(P.Plan.SeenSites&(1<<About))&&Lie)P.Plan.Fooled|=1<<About;P.Plan.SeenSites|=1<<About;P.ClientNote(FString::Printf(TEXT("Intel: site %s is %s, their %s site"),About?TEXT("B"):TEXT("A"),*FString(Layout(Told).Name).ToLower(),OC::GoalIndex(Job[1],Told)?TEXT("weak"):TEXT("strong")));}});
        ReportedSite[About]=Told;
        Rethink(OC::GoalIndex(Job[1],Told)?About:1-About);break;}
    case EOperatorUse::OpenDrop:{
        ++Opened;Caches[2]->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
        if(!HasRadar(C->Team)){Tell(C->Team,TEXT("Drop taken. Radar unavailable"));break;}
        TArray<FVector_NetQuantize> Seen;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==1-C->Team)Seen.Add(It->GetActorLocation());
        for(const auto& B:Bots)if(B&&B->GetPawn()&&!Seen.IsEmpty()){
            const auto* PS=B->GetPlayerState<AOperatorPlayer>();
            if(PS&&PS->Team==C->Team)B->Hear(Seen[FMath::RandRange(0,Seen.Num()-1)],200);
        }
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team){P.Plan.Spotted=Seen;P.Plan.SpottedAt=S->GetServerWorldTimeSeconds();P.ClientNote(TEXT("Intel: every defender marked on your radar"));}});break;}
    case EOperatorUse::Deny:
        Feat(C->Team,EOperatorFeat::Intel);
        for(int32 I=0;I<3;++I)if(Caches[I]==TargetItem){
            // Worth going forward for: the first terminal gives away their contract, anything after that shows where they are.
            ++Denied;Caches[I]->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
            const bool Known=Revealed[1];
            if(I<2&&!Known){Reveal(1);Tell(C->Team,TEXT("Terminal taken. You know their contract"));}
            else if(!HasRadar(C->Team)){Tell(C->Team,TEXT("Taken. Radar unavailable"));Tell(1-C->Team,TEXT("They took the intel"));break;}
            else{for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==S->Attack)Marked.Add(*It,GetWorld()->GetTimeSeconds()+4);Tell(C->Team,I<2?TEXT("Terminal taken. Attackers on your radar"):TEXT("Drop taken. Attackers on your radar"));}
            Tell(1-C->Team,I<2?TEXT("They took one of your terminals"):TEXT("They took the drop and can see you"));break;}
        break;
    case EOperatorUse::TakeGun:
        {
            auto* G=TargetItem;
            const int32 Slot=OperatorArmory::SlotOf(G->Site);
            for(auto& Other:Guns)if(Other&&Other->Keeper==C)Other->Keeper=nullptr;
            // Remove before Leave can recycle the oldest item in a full list.
            Guns.Remove(G);
            if(C->Gun->Held(Slot)!=OperatorArmory::None&&C->Gun->Held(Slot)!=OperatorArmory::Free(!Side))
                Leave(C,Slot,Me+C->GetActorRightVector()*45);
            C->Gun->Put(Slot,G->Site,G->Rounds);
            if(auto* PS=C->GetPlayerState<AOperatorPlayer>())PS->Own[Slot]=G->Site;
            ++Picked;
            G->Destroy();C->bUnarmed=false;C->ForceNetUpdate();
        }
        break;
    default:break;
    }
}
void AOperatorMatch::SettleWork(){
    if(bSettling||!IsLive()||Hands.IsEmpty())return;
    TGuardValue<bool> Guard(bSettling,true);
    const double Now=State()->GetServerWorldTimeSeconds();
    struct FDone{double Finish;AOperatorCharacter* Player;FHands Work;};
    TArray<FDone,TInlineAllocator<10>> Done;
    for(const auto& H:Hands)if(H.Key.IsValid()){
        const bool Probe=Decoy&&H.Value.What==EOperatorUse::Defuse&&H.Value.Target.Get()==Decoy.Get();
        const double Finish=Signals.Complete(Probe,H.Value.Since,H.Value.Duration);
        if(Now>=Finish)Done.Add(FDone{Finish,H.Key.Get(),H.Value});
    }
    // Resolve by scheduled completion rather than actor iteration or arrival frame.
    Done.Sort([](const FDone& A,const FDone& B){
        if(A.Finish!=B.Finish)return A.Finish<B.Finish;
        if(A.Work.What!=B.Work.What)return A.Work.What<B.Work.What;
        return A.Player->GetUniqueID()<B.Player->GetUniqueID();
    });
    for(const auto& D:Done){
        if(!IsLive()||!OperatorRules::BeforeFuse(D.Finish,RealFuse()))break;
        if(HuntSite>=0&&HuntFinished<D.Finish)break;
        if(State()->bLastPush&&RealFuse()<=0&&D.Finish>PushUntil)break;
        AOperatorItem* Current=nullptr;auto* C=D.Player;
        // IsUsing isn't asked: the key may be coming up in this very call. Having an entry in Hands means it was down until now.
        if(!C->IsAlive()||!C->Controller||C->Team<0||C->GetVelocity().Size2D()>70||C->NadeAim>=0||C->Gun->IsReloading()||
           !D.Work.Target.IsValid()||CanUse(C,&Current)!=D.Work.What||Current!=D.Work.Target.Get())continue;
        Hands.Remove(C);C->SetPrompt(EOperatorUse::None,0);
        Use(C,D.Work.What,Current,D.Finish);
    }
}
void AOperatorMatch::UseChanged(AOperatorCharacter* C){
    SettleWork();   // Letting go can't take back what was already finished.
    Hands.Remove(C);
    C->SetPrompt(EOperatorUse::None,0);
    if(!IsLive()||!C->IsUsing()||!C->CanAct()||C->NadeAim>=0||C->Gun->IsReloading()||
       C->GetVelocity().Size2D()>70||!C->Controller||C->Team<0)return;
    AOperatorItem* Device=nullptr;
    const auto What=CanUse(C,&Device);
    if(!Device)return;
    if((Decoy||State()->FuseSite<0)&&State()->GetServerWorldTimeSeconds()>=State()->EndsAt&&
       (What==EOperatorUse::PlantBomb||What==EOperatorUse::TakeTrophy||What==EOperatorUse::CutBox))return;
    const int32 SiteIndex=FVector::Dist2D(Feet(C),Sites[0])<FVector::Dist2D(Feet(C),Sites[1])?0:1;
    auto& H=Hands.FindOrAdd(C);
    H.What=What;H.Target=Device;H.Since=State()->GetServerWorldTimeSeconds();
    H.Duration=UseTime(What,What==EOperatorUse::PlantBomb?SiteIndex:Device->Site,C->bKit);
    if(SimRounds>0&&What==EOperatorUse::PlantBomb)DeviceLog(TEXT("started"),Device);
    C->SetPrompt(What,0);
}
void AOperatorMatch::TickHands(){
    // Prompts, progress and what interrupts work. SettleWork has already handed out what is done.
    const double Now=State()->GetServerWorldTimeSeconds();
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* C=*It;if(!C->Controller||C->Team<0)continue;
        AOperatorItem* Device=nullptr;
        const auto What=C->IsAlive()?CanUse(C,&Device):EOperatorUse::None;
        const auto* Active=Hands.Find(C);
        if(!Device||!C->IsUsing()||C->GetVelocity().Size2D()>70||C->NadeAim>=0||C->Gun->IsReloading()){
            Hands.Remove(C);C->SetPrompt(What,0);continue;
        }
        if(!Active||Active->What!=What||Active->Target.Get()!=Device){
            UseChanged(C);continue;
        }
        const auto& H=*Active;
        if(Now-H.Since>.3f&&Now-H.Since<.5f&&Cast<AOperatorBot>(C->Controller)&&Now>CallAt[C->Team]){   // Bots say what they are busy with.
            const TCHAR* Line=What==EOperatorUse::PlantBomb?TEXT("Planting, cover me"):What==EOperatorUse::Defuse?TEXT("I'm on the bomb, cover me"):What==EOperatorUse::TakeTrophy?TEXT("Lifting it, watch my back"):What==EOperatorUse::CutBox?TEXT("Cutting a fuse box"):What==EOperatorUse::FixBox?TEXT("Switching it back on"):nullptr;
            if(Line){CallAt[C->Team]=Now+3;Say(C->Team,C->GetPlayerState()->GetPlayerName(),Line);}
        }
        C->SetPrompt(What,uint8(FMath::Clamp((Now-H.Since)/H.Duration,0.,1.)*100));
    }
    if(State()->RelaySite>=0)UpdateRelay();
}
void AOperatorMatch::TickKits(){
    for(int32 I=Kits.Num()-1;I>=0;--I){
        auto* K=Kits[I].Get();if(!K||GetWorld()->GetTimeSeconds()<K->PickAfter)continue;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||!It->Controller||It->Team<0||It->bKit||FVector::Dist2D(K->At,It->GetActorLocation())>90||FMath::Abs(K->At.Z-Feet(*It).Z)>110||!Reachable(*It,K->At))continue;
            It->bKit=true;It->ForceNetUpdate();if(auto* PS=It->GetPlayerState<AOperatorPlayer>();PS&&It->IsPlayerControlled())PS->ClientNote(TEXT("You picked up a kit"));
            K->Destroy();Kits.RemoveAt(I);break;
        }
    }
}
void AOperatorMatch::Blast(const FVector& At,float Loud){
    State()->MulticastSound(AOperatorState::Blast,At);
    for(int32 I=0;I<2;++I)if(FVector::Dist2D(At,Sites[I])<1500)LoudUntil[I]=GetWorld()->GetTimeSeconds()+Loud;
}
void AOperatorMatch::TickSides(){
    auto* S=State();const float Now=GetWorld()->GetTimeSeconds();
    // Attackers know a site once one of them has been near it.
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive())for(int32 I=0;I<2;++I)
        if(FVector::Dist2D(It->GetActorLocation(),Sites[I])<850&&ReportedSite[I]!=I){
            ReportedSite[I]=I;
            EachPlayer([&](AOperatorPlayer& P){if(P.Team!=S->Attack)return;P.Plan.SeenSites|=1<<I;if(P.Plan.Fooled&(1<<I)){P.Plan.Fooled&=~(1<<I);P.ClientNote(FString::Printf(TEXT("The terminal lied about site %s"),I?TEXT("B"):TEXT("A")));}});
        }
    for(int32 I=0;I<2;++I)if(bTrap[I])for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive()&&FVector::Dist2D(It->GetActorLocation(),Sites[I])<Radius(I)+90){
        bTrap[I]=false;AOperatorGrenade::Trap(GetWorld(),Site(I)+FVector(0,0,30));Marked.Add(*It,Now+2);
        Tell(1-S->Attack,FString::Printf(TEXT("The smoke trap went off at %s. They're inside"),I?TEXT("B"):TEXT("A")));Tell(S->Attack,TEXT("You walked into a smoke trap"));break;}
    if(HasGift(1,OC::Spotter)&&LiveFor()>=SpotAt){
        SpotAt=LiveFor()+OC::SpotEvery;TMap<FString,int32> Seen;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive()&&It->Controller){Marked.Add(*It,Now+1.2f);++Seen.FindOrAdd(PlaceName(It->GetActorLocation()));}
        Seen.ValueSort([](int32 A,int32 B){return A>B;});FString Line;int32 N=0;for(const auto& P:Seen)if(N++<2)Line+=FString::Printf(TEXT("%s%d at %s"),N>1?TEXT(", "):TEXT(""),P.Value,*P.Key);
        if(!Line.IsEmpty())BossSays(1-S->Attack,*Line);
    }
    if(Now>=SeekAt&&HasRadar(S->Attack)){   // A kit on a hit list: whoever carries it sees the defenders on that site.
        SeekAt=Now+1;
        for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Hunt){
            TArray<FVector_NetQuantize> There;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==1-S->Attack&&FVector::Dist2D(It->GetActorLocation(),Sites[I])<OnSite)There.Add(It->GetActorLocation());
            if(!There.IsEmpty())for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
                if(!It->bKit||!It->IsAlive()||It->Team!=S->Attack||FVector::Dist2D(It->GetActorLocation(),Sites[I])>1500)continue;
                if(auto* Bot=Cast<AOperatorBot>(It->Controller))Bot->Hear(FVector(There[FMath::RandRange(0,There.Num()-1)]),200);
                else if(auto* P=It->GetPlayerState<AOperatorPlayer>()){P->Plan.Spotted=There;P->Plan.SpottedAt=S->GetServerWorldTimeSeconds();}
            }
        }
    }
    if(Now>=MarkAt){   // Attackers the defenders' perk is pointing out.
        MarkAt=Now+.4f;
        if(HasPerk(1,OC::FloorPlates))for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive()&&It->Controller)
            for(int32 I=0;I<2;++I)if(FVector::Dist2D(It->GetActorLocation(),Sites[I])<720)Marked.Add(*It,Now+1);
        TArray<FVector_NetQuantize> Seen;for(auto It=Marked.CreateIterator();It;++It)if(!It->Key.IsValid()||!It->Key->IsAlive()||It->Value<Now)It.RemoveCurrent();else Seen.Add(It->Key->GetActorLocation());
        if(!Seen.IsEmpty()&&HasRadar(1-S->Attack)){
            EachPlayer([&](AOperatorPlayer& P){if(P.Team!=S->Attack){P.Plan.Spotted=Seen;P.Plan.SpottedAt=S->GetServerWorldTimeSeconds();}});
            for(auto& B:Bots)if(B)if(const auto* PS=B->GetPlayerState<AOperatorPlayer>();PS&&PS->Team!=S->Attack){const FVector* Near=nullptr;const FVector Me=B->GetPawn()?B->GetPawn()->GetActorLocation():FVector::ZeroVector;for(const auto& V:Seen)if(FVector::Dist2D(V,Me)<1800&&(!Near||FVector::Dist2D(V,Me)<FVector::Dist2D(*Near,Me)))Near=&V;if(Near)B->Hear(*Near,120);}
        }
    }
    if(!bIntel&&LiveFor()>=10){
        bIntel=true;for(int32 I=0;I<2;++I)Caches[I]->bOpen=true;
        for(int32 Side=0;Side<2;++Side){
            const int32 Team=Side?1-S->Attack:S->Attack;
            if(ServicesBought[Team]&(1<<OC::Wiretap))Reveal(Side);
        }
    }
    if(DropAt>0&&Now>=DropAt){DropAt=0;Caches[2]->bOpen=true;S->MulticastSound(AOperatorState::Alert,Caches[2]->At);}
    if((bRacket[0]||bRacket[1])&&Now>=BlastAt){
        BlastAt=Now+FMath::FRandRange(6.f,9.f);
        for(int32 Side=0;Side<2;++Side)if(bRacket[Side]){
            // Defenders get it around the site under attack, attackers on their way in to it.
            const float A=FMath::FRandRange(0.f,2*PI);const FVector Off(FMath::Cos(A)*600,FMath::Sin(A)*600,0);
            Blast(Grid.Snap(Sites[Target]+(Side?Off:Off*.5f+FVector(-1500,0,0))),3);
        }
    }
}
void AOperatorMatch::TickGoal(float Step){
    auto* S=State();const float Now=GetWorld()->GetTimeSeconds();
    // Clean Up still allows the hit list to finish while the other site's bomb ticks.
    if(HuntSite>=0){
        S->Capture[HuntSite]=100;
        EndRound(S->Attack,FString::Printf(TEXT("Site %s cleared out"),HuntSite?TEXT("B"):TEXT("A")),AOperatorState::Held,HuntSite);
        return;
    }
    if(Decoy&&Signals.Due(S->GetServerWorldTimeSeconds())==OperatorFalseFlag::Effect::ClearDecoy)ClearDecoy();
    if(Bomb->bPlanted&&S->GetServerWorldTimeSeconds()>=RealFuse()){
        const FVector At=Bomb->At;const int32 I=Decoy?Signals.Real:S->FuseSite;Bomb->bPlanted=false;Bomb->At=FVector(0,0,-2000);Blast(At,2);
        if(bTraceRetreat){
            int32 Standing[2];Alive(Standing);
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_RETREAT_BLAST round=%d attack=%d defence=%d"),
                int32(S->Round),Standing[S->Attack],Standing[1-S->Attack]);
        }
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(const float D=FVector::Dist(It->GetActorLocation(),At);It->IsAlive()&&D<OC::BlastRadius)It->TakeDamage(220*(1-D/OC::BlastRadius),FDamageEvent(),nullptr,nullptr);
        EndRound(S->Attack,FString::Printf(TEXT("Site %s blown up"),I?TEXT("B"):TEXT("A")),AOperatorState::Bombed,I);return;
    }
    if(Bomb->bPlanted&&!Decoy)return;
    for(AOperatorItem* I:{S->Loose>=0?Trophies[S->Loose].Get():nullptr,Wants(EOperatorWork::Plant)?Bomb.Get():nullptr,Decoy.Get()}){
        if(!I||I->bPlanted||(I==Decoy.Get()&&Signals.Spent))continue;
        const bool Trophy=I->Kind==AOperatorItem::Trophy;
        if(!I->Carrier&&Now>=I->PickAfter)for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||!It->Controller||It->Team<0||FVector::Dist2D(I->At,It->GetActorLocation())>(Trophy&&It->bKit&&It->Team!=S->Attack?180:90)||FMath::Abs(I->At.Z-Feet(*It).Z)>110||!Reachable(*It,I->At))continue;
            if(It->Team==S->Attack){
                if(Decoy&&Bomb->Carrier==*It)continue;
                if(Decoy&&Decoy->Carrier==*It){
                    // A lone decoy carrier must still be able to recover the bomb.
                    if(I!=Bomb.Get())continue;
                    Decoy->At=I->At;Decoy->Carrier=nullptr;Decoy->PickAfter=Now+.5f;
                    Decoy->ForceNetUpdate();
                    if(auto* P=It->GetPlayerState<AOperatorPlayer>())P->ClientNote(TEXT("Real bomb recovered. You left the decoy here."));
                }
                I->Carrier=*It;if(Trophy)It->bHauling=true;I->ForceNetUpdate();DeviceLog(TEXT("taken"),I);break;
            }
            if(!Trophy)continue;
            I->bHome=true;I->At=Site(I->Site);S->Loose=-1;S->MulticastSound(AOperatorState::Defused,I->At);
            Tell(It->Team,TEXT("Trophy recovered"));Tell(S->Attack,TEXT("The trophy is back on its site"));break;
        }
        if(!Trophy||S->Loose<0)continue;
        if(PingAt<Now){PingAt=Now+3;S->Tracked=I->Where();}   // The trophy is tagged. Defenders get its position now and then.
        if(I->Carrier&&FVector::Dist2D(I->Where(),FVector(S->Exit))<380){const int32 From=I->Site;I->Carrier=nullptr;EndRound(S->Attack,TEXT("Trophy delivered"),AOperatorState::Stolen,From);return;}
    }
    // Snapshot both rings before advancing either. Contests break the link
    // in this very step, irrespective of which site was evaluated first.
    struct FRing { int32 Way=-1; bool Fast=false,Reset=false; } Rings[2];
    for(int32 I=0;I<2;++I){
        const auto& G=Goal(I);
        if(G.Work==EOperatorWork::Hunt){Capture[I]=FMath::Min(1.f,float(Fell[I])/G.Need);S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));continue;}
        if(G.Work==EOperatorWork::Cut)S->Taking[I]=Capture[I]>0?1:0;   // Known to everyone from the first box on.
        if(G.Work!=EOperatorWork::Hold)continue;
        const bool Escort=G.Flags&OperatorHold::Vip,Clear=G.Flags&OperatorHold::Clear;
        if(Escort&&bVipDown){S->Taking[I]=0;continue;}
        int32 On[2]={0,0};bool Tools[2]={false,false};
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||It->Team<0||!It->Controller)continue;
            const int32 Side=SideOf(It->Team);
            const float D=FVector::Dist2D(It->GetActorLocation(),Sites[I]),Z=Feet(*It).Z;
            // Clearing means the whole site. Otherwise it's the ring, at the ring's height.
            if(!(Clear?D<720:D<Radius(I)&&Z>Site(I).Z-60))continue;
            Tools[Side]|=It->bKit;   // Anyone's kit helps, also next to a VIP.
            if(Side||!Escort||Vip.Get()==*It)++On[Side];
        }
        int32 Left=0;
        if(G.Flags&OperatorHold::Crew)for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)Left+=It->IsAlive()&&It->Team==State()->Attack;
        const bool Few=G.Flags&OperatorHold::Crew&&On[0]<FMath::Min(OperatorHold::CrewSize,Left);
        Rings[I].Way=On[0]&&!Few?(On[1]?2:1):On[1]?3:0;
        Rings[I].Fast=Tools[0];Rings[I].Reset=Tools[1];
    }
    const bool Linked=(Goal(0).Flags&OperatorHold::Linked)&&Rings[0].Way==1&&Rings[1].Way==1;
    int32 Won=-1;
    float First=2;
    for(int32 I=0;I<2;++I){
        const int32 Way=Rings[I].Way;
        if(Way<0)continue;
        const auto& G=Goal(I);
        const bool Clear=G.Flags&OperatorHold::Clear;
        const bool Hush=G.Flags&OperatorHold::Quiet&&Now-NoiseAt<1;
        if(Way==1&&!Hush){
            const float Gain=Step/G.Seconds*(Linked?2.f:1.f)*(HasPerk(0,OC::RushJob)?1.35f:1)*(Rings[I].Fast?1.25f:1)/(HasPerk(1,OC::Reinforced)?1.35f:1);
            const float Before=Capture[I];
            Capture[I]=FMath::Min(1.f,Before+Gain);
            if(Capture[I]>=1&&Gain>0){
                // Earliest completion wins. On an exact tie pay the harder contract.
                const float When=(1-Before)/Gain;
                if(Won<0||When<First||(When==First&&G.Pay>Goal(Won).Pay)){Won=I;First=When;}
            }
        }
        else if(!Clear&&Way==3)Capture[I]=FMath::Max(0.f,Capture[I]-Step/(Rings[I].Reset?3.5f:7.f));
        else if(!Clear&&Way==0)Capture[I]=FMath::Max(0.f,Capture[I]-Step/35);
        if(Capture[I]>(G.Flags&OperatorHold::Quiet?.5f:.05f))Reveal(1);
        S->Taking[I]=uint8(Way);S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));
    }
    if(Won>=0){
        ++Takeovers;
        const TCHAR* Where=Won?TEXT("B"):TEXT("A");
        const FString Why=(Goal(Won).Flags&OperatorHold::Vip)?FString(TEXT("VIP kept safe")):
            FString::Printf(TEXT("%sSite %s held"),Linked?TEXT("Both rings linked. "):TEXT(""),Where);
        EndRound(S->Attack,Why,AOperatorState::Held,Won);
    }
}
void AOperatorMatch::EndRound(int32 Winner,const FString& Why,AOperatorState::EWay Way,int32 AtSite){
    auto* S=State();if(S->Phase!=EOperatorPhase::Live)return;
    if(Decoy){
        S->FuseSite=int8(Signals.Real); // Reveal the answer only with the result.
        S->SignalUntil[0]=S->SignalUntil[1]=0;
        Bomb->bPlanted=Decoy->bPlanted=false;
    }
    S->RelaySite=-1;S->RelayEnds=0;
    Hands.Reset();   // Everybody is about to let go. Nothing more gets finished in a round that is decided.
    EndBets(Winner);for(int32 T=0;T<2;++T)if(Orgs[T].What!=OC::None)OrgUse[Orgs[T].What][1]+=T==Winner;
    S->Winner=int8(Winner);S->Reason=Why;
    if(Winner==0)++S->Blue;else if(Winner==1)++S->Orange;
    int32 Count[2];Alive(Count);const bool Attack=Winner==S->Attack;
    AtSite=OperatorRules::PaidSite(Attack,AtSite,S->FuseSite);
    // Stop live actions before payment. Eligible tower survivors resume after settlement.
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        It->bFrozen=true;It->SetUsing(false);It->SetPrompt(EOperatorUse::None,0);
        It->Gun->Halt();It->ForceNetUpdate();
    }
    const bool bGoal=Attack&&AtSite>=0;
    for(int32 T=0;T<2;++T){
        // Any win pays more than any loss. Finishing the contract pays more again.
        int32 Pay;if(T==Winner){Losses[T]=0;Pay=T==S->Attack?(bGoal?Goal(AtSite).Pay:OC::PlainWin):OC::GoalAt(1,Job[1],0).Pay;}
        else Pay=7000+2000*FMath::Min(++Losses[T],OC::LossSteps);
        const auto& Man=OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)]));const int32 Owed=Deal[T]!=2?0:T==Winner?Man.Perk.IfWon():Man.Perk.IfLost();
        Economy.Before[T]=Bank[T];Economy.Pay[T]=Pay;Economy.Owed[T]=Owed;
        Bank[T]=FMath::Min(40000,Bank[T]+Pay)-Owed;   // Below zero is a debt, and the next pay goes towards it.
        if(Deal[T]){auto& Use=PerkUse[SideOf(T)*4+OC::Person(Job[SideOf(T)])];Use[1]+=T==Winner;Use[3]+=T==Winner&&Deal[T]==2;}
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)P.Plan.Collected=Owed;});
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Bank=Bank[T];P.Plan.Seen=Job[1-SideOf(T)];}});
        Tell(T,FString::Printf(TEXT("%s  +$%s"),T!=Winner?TEXT("Loss payment"):T==S->Attack&&!bGoal?TEXT("Won the round, contract unfinished"):TEXT("Contract paid"),*FText::AsNumber(Pay).ToString())+(Owed?FString::Printf(TEXT("   %s takes $%s"),Man.Name,*FText::AsNumber(Owed).ToString()):FString()));
    }
    for(int32 T=0;T<2;++T)S->LossRow[T]=uint8(FMath::Min(Losses[T],OC::LossSteps));
    if(Winner>=0)S->History.Add(uint8(OperatorRules::RoundMark(Winner,int32(Way),Way==AOperatorState::Defused_?S->FuseSite:AtSite)));
    AttackWins+=Attack;
    for(int32 T=0;T<2;++T){   // The contract person has an opinion.
        static const TCHAR* Done[]={TEXT("That's what I paid for. Lovely work."),TEXT("Contract finished, money's in. Call me again."),TEXT("Clean. The full amount is yours.")},*Plain[]={TEXT("You won. You also forgot what I hired you for."),TEXT("Good fight. Finish the job next time and I'll pay in full.")},
            *Lost[]={TEXT("That was not the plan."),TEXT("Disappointing. Get yourselves together."),TEXT("I've seen worse. Not often.")},*Kept[]={TEXT("Nobody got past you. Paid in full."),TEXT("Site's still ours. Good."),TEXT("Exactly as agreed.")};
        BossSays(T,T!=Winner?Lost[FMath::RandRange(0,2)]:T!=S->Attack?Kept[FMath::RandRange(0,2)]:bGoal?Done[FMath::RandRange(0,2)]:Plain[FMath::RandRange(0,1)]);
    }
    Lengths.Add(LiveFor());if(FirstContact>=0)Contacts.Add(FirstContact);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_ROUND %d winner=%d length=%.1f contact=%.1f alive=%d-%d attack=%d goal=%d job=%s setup=%s why=%s"),S->Round,Winner,LiveFor(),FirstContact,Count[0],Count[1],S->Attack,bGoal?1+OC::GoalIndex(Job[0],AtSite):0,OC::Job(0,Job[0]).Name,OC::Job(1,Job[1]).Name,*Why);
    // Level after twelve: play pairs, one attack each, until someone leads. Six extra at most.
    const int32 Extra=S->Round-ContractMatch::MaxRounds;
    const bool Over=SimRounds>0?S->Round>=SimRounds:Extra<0||(Extra==0&&S->Blue!=S->Orange)?ContractMatch::MatchOver(S->Blue,S->Orange,S->Round):
        Extra>0&&Extra%2==0&&(S->Blue!=S->Orange||Extra>=6);
    if(!S->Lifts.IsEmpty()&&BeginExtraction(Over,Count[0]+Count[1]))return;
    if(bEconomy)EconomyEnd(Over);
    if(Over&&SimRounds>0){S->Phase=EOperatorPhase::Over;Report();return;}
    if(Over)S->Winner=int8(ContractMatch::MatchWinner(S->Blue,S->Orange));
    SetPhase(Over?EOperatorPhase::Finished:EOperatorPhase::Over,Over?12:OverTime);
}
void AOperatorMatch::Tick(float Dt){
    Super::Tick(Dt);
    auto* S=State();if(!bReady||!S)return;const float Now=GetWorld()->GetTimeSeconds();
    EdgeCheck();ShopCheck();GuideCheck();WeaponCheck();if(bEconomy)EconomyTick();
    switch(S->Phase){
    case EOperatorPhase::Waiting:{
        int32 Seated=0;EachPlayer([&](AOperatorPlayer&){++Seated;});
        const bool CanStart=!S->bLobby||(GetNetMode()==NM_DedicatedServer&&Seated==2*Size);
        if(CanStart&&Now>1&&(SimRounds>0||GetNumPlayers()>0))StartRound();
        break;}
    case EOperatorPhase::Ready:
        for(int32 T=0;T<2;++T)if(Requests[T].Id&&Now>=Requests[T].Expires)ClearRequest(T);
        if(S->bBriefing){
            if(S->Left()<=0){S->bBriefing=false;EachPlayer([](AOperatorPlayer& P){P.bReady=false;});SetPhase(EOperatorPhase::Ready,PlanTime);}
        }else if(!S->bLocked){
            // No need to wait once every person has voted.
            int32 People=0,Voted=0;EachPlayer([&](AOperatorPlayer& P){++People;Voted+=P.Plan.Mine<4;});
            if(People>1&&Voted==People&&S->Left()>LockTime+3)S->EndsAt=S->GetServerWorldTimeSeconds()+LockTime+3;
            if(S->Left()<=LockTime)Lock();
        }else{
            for(int32 T=0;T<2;++T)if(bBotsShop[T]&&(Now>=BotsShopAt||S->Left()<=.5f))SendBotsShopping(T);
            if(S->Left()<=0)GoLive();
        }
        break;
    case EOperatorPhase::Live:{
#if !UE_BUILD_SHIPPING
        // For Tools/CheckMatch.ps1: people go down early in round one, so spectating can be checked.
        if(static const bool Drop=FParse::Param(FCommandLine::Get(),TEXT("OperatorDrop"));Drop&&S->Round==1&&LiveFor()>3)
            for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* P=It->Get()?Cast<AOperatorCharacter>(It->Get()->GetPawn()):nullptr;P&&P->IsAlive()){
                AOperatorCharacter* Foe=nullptr;for(TActorIterator<AOperatorCharacter> F(GetWorld());F;++F)if(F->IsAlive()&&!F->IsFriend(P)&&F->Health>50)Foe=*F;
                if(Foe){Foe->TakeDamage(30,FDamageEvent(),P->GetController(),P);P->TakeDamage(500,FDamageEvent(),Foe->GetController(),Foe);}else P->TakeDamage(500,FDamageEvent(),nullptr,nullptr);}
#endif
        // Every frame, so that moving off right after finishing doesn't undo it either.
        SettleWork();if(S->Phase!=EOperatorPhase::Live)break;
        if(Now<NextTick)break;
        const float Step=FMath::Clamp(Now-NextTick+.1f,.1f,.4f);NextTick=Now+.1f;
        TickSides();TickOrgs();TickBets();TickKits();TickHands();if(S->Phase!=EOperatorPhase::Live)break;
        if(S->bLastPush&&Now>PushUntil&&RealFuse()<=0){EndRound(1-S->Attack,TEXT("Last push stopped"),AOperatorState::Clock);break;}
        TickGoal(Step);if(S->Phase!=EOperatorPhase::Live)break;
        if(bTraceRetreat)CheckRetreat();
        const int32 A=S->Attack;int32 Count[2];Alive(Count);const bool Fuse=Decoy?Signals.Real>=0:S->FuseSite>=0;
        // Nobody left to defuse it: let it go off, so the round ends on the bomb.
        if(!Count[1-A]&&Bomb->bPlanted){
            const double End=FMath::Min(RealFuse(),double(S->GetServerWorldTimeSeconds())+2);
            if(Decoy){Signals.Until[Signals.Real]=End;PublishSignals();}else S->FuseEnds=End;
        }
        else if(!Count[1-A])EndRound(Count[A]||Fuse?A:1-A,TEXT("Defenders eliminated"),AOperatorState::Wiped);
        else if(!Count[A]&&!Fuse)EndRound(1-A,TEXT("Attackers eliminated"),AOperatorState::Wiped);   // A planted bomb still has to be defused.
        else if(S->Left()<=0&&!Fuse){
            // A goal under way may finish, but it ends the moment nobody is working on it.
            bool Active=S->Loose>=0&&Trophies[S->Loose]->Carrier!=nullptr;for(int32 I=0;I<2;++I)Active|=Goal(I).Work==EOperatorWork::Hold&&Capture[I]>0&&Capture[I]<1&&(S->Taking[I]==1||S->Taking[I]==2);
            for(const auto& H:Hands){
                if(!H.Key.IsValid()||!H.Key->IsAlive()||!H.Value.Target.IsValid()||H.Value.Since>=S->EndsAt)continue;
                const auto What=H.Value.What;
                if(Decoy)Active|=Signals.KeepsRound(What==EOperatorUse::PlantBomb&&H.Value.Target.Get()==Bomb.Get());
                else Active|=What==EOperatorUse::CutBox||What==EOperatorUse::PlantBomb||What==EOperatorUse::TakeTrophy;
            }
            if(!S->bLastPush)PushUntil=S->EndsAt+20;
            if(!Active||Now>PushUntil)EndRound(1-A,S->bLastPush?TEXT("Last push stopped"):TEXT("Time ran out"),AOperatorState::Clock);else S->bLastPush=true;
        }
        break;}
    case EOperatorPhase::Extract:TickExtraction();break;
    case EOperatorPhase::Over:if(S->Left()<=0)StartRound();break;
    case EOperatorPhase::Finished:if(S->Left()<=0){NewMatch();StartRound();}break;
    }
}

// --- Bots -----------------------------------------------------------------------------
bool AOperatorMatch::Errand(const AOperatorBot* Bot,FVector& Where,bool& bUse) const{
    const auto* C=Cast<AOperatorCharacter>(Bot->GetPawn());const auto* S=State();if(!C||S->Phase!=EOperatorPhase::Live)return false;
    const FVector Me=Feet(C);bUse=false;
    if(bSimRetreat&&C->Team!=S->Attack){
        if(const FVector* ExitGoal=RetreatGoals.Find(C->Seat)){Where=*ExitGoal;return true;}
    }
    auto Nearest=[&](const FVector& To){   // Is this the closest living bot on the team?
        for(const auto& B:Bots)if(B&&B!=Bot)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&FVector::Dist(Feet(O),To)<FVector::Dist(Me,To))return false;
        return true;
    };
    auto Beside=[&](const AOperatorItem* I){Where=Grid.Snap(I->Where()+(Me-I->Where()).GetSafeNormal2D()*85);bUse=FVector::Dist2D(Me,I->Where())<135;};
    if(Decoy&&DeviceErrand(C,Where,bUse))return true;
    const auto* RelayUser=(S->RelaySite>=0&&C->Team!=S->Attack)?RelayBot():nullptr;
    if(S->RelaySite>=0){
        const FVector Centre=Site(S->RelaySite);
        if(RelayUser==C){
            bUse=CanUse(C)==EOperatorUse::RemoteDefuse;
            Where=bUse?Me:Grid.Snap(Centre);return true;
        }
        // React to the public channel only. Never aim at a hidden defender.
        if(C->Team==S->Attack&&S->RelayEnds>0&&Nearest(Centre)){
            Where=Grid.Snap(Centre);return true;
        }
    }
    if(C->bUnarmed&&!C->bHauling)for(const auto& G:Guns)if(G&&G->Keeper==C){Beside(G);return true;}
    // Down to a pistol: a better gun close by is worth the walk.
    if(!C->Gun->HasMain()&&!C->bHauling&&Alarm(!SideOf(C->Team))<0)for(const auto& G:Guns)if(G&&!G->Keeper.IsValid()&&!OperatorArmory::SlotOf(G->Site)&&FVector::Dist2D(G->At,Me)<900&&Nearest(G->At)){Beside(G);return true;}
    const AOperatorItem* Loose=S->Loose>=0?Trophies[S->Loose].Get():nullptr;
    if(!SideOf(C->Team)){
        const auto& G=Goal(Target);
        if(Loose){
            if(Loose->Carrier==C){Where=S->Exit;return true;}
            if(!Loose->Carrier){if(Nearest(Loose->At)){Where=Grid.Snap(Loose->At);return true;}return false;}
            Where=Grid.Snap(Loose->Where());return FVector::Dist2D(Me,Where)>450;   // Walk them home.
        }
        if(G.Work==EOperatorWork::Hold&&G.Flags&OperatorHold::Crew&&Going()){   // The closest three stand in the ring together.
            const FVector Mid=Site(Target);const float Far=FVector::Dist2D(Me,Mid);int32 Closer=0;
            for(const auto& B:Bots)if(B&&B!=Bot)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&FVector::Dist2D(Feet(O),Mid)<Far)++Closer;
            if(Closer<OperatorHold::CrewSize){Where=Far<Radius(Target)*.7f?Me:Grid.Snap(Mid+(Me-Mid).GetSafeNormal2D()*Radius(Target)*.5f);return true;}
        }
        if(G.Work==EOperatorWork::Cut&&Going()){const AOperatorItem* Best=nullptr;for(const auto& B:Boxes)if(B&&B->Site==Target&&B->bOpen&&Nearest(B->At)&&(!Best||FVector::Dist2D(B->At,Me)<FVector::Dist2D(Best->At,Me)))Best=B;if(Best){Beside(Best);return true;}}
        if(G.Work==EOperatorWork::Carry&&(G.Flags&OperatorHold::Vip?Vip.Get()==C&&MayGo(C):Going()&&Nearest(Site(Target)))){Beside(Trophies[Target]);return true;}
        if(!Decoy&&G.Work==EOperatorWork::Plant&&!Bomb->bPlanted){
            if(Bomb->Carrier==C&&Going()){bUse=CanUse(C)==EOperatorUse::PlantBomb;Where=bUse?Me:Grid.Snap(Site(Target)+(Me-Site(Target)).GetSafeNormal2D()*Radius(Target)*.6f);return true;}
            if(!Bomb->Carrier&&Nearest(Bomb->At)){Where=Grid.Snap(Bomb->At);return true;}
        }
    }else{
        if(!Decoy&&Bomb->bPlanted){
            // Five seconds saved is worth sending someone from further off.
            auto Cost=[&](const AOperatorCharacter* O){return FVector::Dist(Feet(O),Bomb->At)-(O->bKit?2000:0);};
            for(const auto& B:Bots)if(B&&B!=Bot)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O!=RelayUser&&O->IsAlive()&&C->IsFriend(O)&&Cost(O)<Cost(C))return false;
            Beside(Bomb);return true;}
        for(const auto& B:Boxes)if(B&&!B->bOpen&&Goal(B->Site).Work==EOperatorWork::Cut&&Nearest(B->At)){Beside(B);return true;}
        if(Loose){Where=Grid.Snap(FVector(S->Tracked));return FVector::Dist2D(Me,Where)>120;}
    }
    if(!C->bKit)for(const auto& K:Kits)if(K&&FVector::Dist2D(K->At,Me)<600&&Nearest(K->At)){Where=Grid.Snap(K->At);return true;}
    // With a bet on it, one bot goes out of its way: whoever has the shortest walk to any of it.
    if(const int32 T=C->Team;Bets[T].State==1&&Clause(T).What==EOperatorFeat::Intel&&!C->bHauling&&Bomb->Carrier!=C&&!(Decoy&&Decoy->Carrier==C)&&Vip.Get()!=C&&Alarm(!SideOf(T))<0){
        const AOperatorItem* Best=nullptr;const AOperatorCharacter* Who=nullptr;float Least=4500;
        for(const auto& B:Bots)if(B)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&!O->bHauling&&Bomb->Carrier!=O&&!(Decoy&&Decoy->Carrier==O)&&Vip.Get()!=O)
            for(const auto& I:Caches)if(I->bOpen)if(const float D=FVector::Dist2D(I->At,Feet(O));D<Least){Least=D;Best=I;Who=O;}
        if(Best&&Who==C){Beside(Best);return true;}
    }
    // Pick up intel and money when it's on the way.
    if(!S->bLastPush&&(SideOf(C->Team)||!Going())&&Alarm(!SideOf(C->Team))<0)for(const auto& I:Caches)if(I->bOpen&&FVector::Dist2D(I->At,Me)<(SideOf(C->Team)?1500:1100)&&Nearest(I->At)){Beside(I);return true;}
    return false;
}
void AOperatorMatch::Report(){
    auto Middle=[](TArray<float> V){V.Sort();return V.IsEmpty()?-1.f:(V[V.Num()/2]+V[(V.Num()-1)/2])*.5f;};
    float Stuck=0;int32 Kills=0;
    for(auto& B:Bots)if(B){Stuck+=B->StuckSeconds;Kills+=B->GetPlayerState<AOperatorPlayer>()->Kills;}
    for(uint8 I=0;I<OperatorArmory::Items;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_GUN %s|%d|%d"),*OperatorArmory::NameOf(I),Sold[I],GunKills[I]);
    for(int32 K=0;K<4;++K)UE_LOG(LogTemp,Display,TEXT("OPERATOR_NADE %s|%d"),OperatorArmory::Nade(K).Name,Thrown[K]);
    for(int32 I=0;I<8;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_PERK %s|%d|%d|%d|%d"),OC::Broker(I/4,I%4).Perk.Name,PerkUse[I][0],PerkUse[I][1],PerkUse[I][2],PerkUse[I][3]);
    for(int32 I=0;I<3;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_ORG %s|%d|%d|%d"),OC::Org(I).Name,OrgUse[I][0],OrgUse[I][1],OrgUse[I][2]);
    for(int32 A=0;A<2;++A)for(int32 I=0;I<OC::Clauses(A).Num();++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_CLAUSE %s %s|%d|%d"),A?TEXT("D"):TEXT("A"),OC::Clauses(A)[I].Name,BetUse[A][I][0],BetUse[A][I][1]);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SIM rounds=%d blue=%d orange=%d attack=%d median=%.1f contact=%.1f kills=%d opened=%d denied=%d picked=%d stuck=%.1f bank=%d/%d sentry=%d"),
        State()->Round,State()->Blue,State()->Orange,AttackWins,Middle(Lengths),Middle(Contacts),Kills,Opened,Denied,Picked,Stuck,Bank[0],Bank[1],SentryKills);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_NO_CONTACT %d"),Lengths.Num()-Contacts.Num());
    bReady=false;FPlatformMisc::RequestExit(false);
}
