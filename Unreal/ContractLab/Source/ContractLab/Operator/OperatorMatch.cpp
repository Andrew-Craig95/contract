#include "OperatorMatch.h"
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
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace OC=OperatorContracts;

// --- What everyone sees ---------------------------------------------------------------
void AOperatorState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorState,Phase);DOREPLIFETIME(AOperatorState,bBriefing);DOREPLIFETIME(AOperatorState,Size);DOREPLIFETIME(AOperatorState,bLobby);DOREPLIFETIME(AOperatorState,EndsAt);DOREPLIFETIME(AOperatorState,Round);
    DOREPLIFETIME(AOperatorState,Blue);DOREPLIFETIME(AOperatorState,Orange);DOREPLIFETIME(AOperatorState,Attack);DOREPLIFETIME(AOperatorState,bLocked);
    DOREPLIFETIME(AOperatorState,bOvertime);DOREPLIFETIME(AOperatorState,bLastPush);DOREPLIFETIME(AOperatorState,SiteAt);DOREPLIFETIME(AOperatorState,Layout);
    DOREPLIFETIME(AOperatorState,Capture);DOREPLIFETIME(AOperatorState,Taking);DOREPLIFETIME(AOperatorState,FuseEnds);DOREPLIFETIME(AOperatorState,FuseSite);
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
void AOperatorPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOperatorPlayer,Team);DOREPLIFETIME(AOperatorPlayer,bReady);DOREPLIFETIME(AOperatorPlayer,Kills);DOREPLIFETIME(AOperatorPlayer,Deaths);DOREPLIFETIME(AOperatorPlayer,Assists);DOREPLIFETIME(AOperatorPlayer,HeadKills);DOREPLIFETIME(AOperatorPlayer,Damage);
    DOREPLIFETIME_CONDITION(AOperatorPlayer,Plan,COND_OwnerOnly);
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
    RoundTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Time"),115),20,300);
    PlanTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Plan"),40),3,90);LockTime=PlanTime*.55f;
    // Time to read the rules, once, before the first vote. Everyone pressing on ends it early.
    BriefTime=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Brief"),UGameplayStatics::HasOption(Options,TEXT("Plan"))?0:45),0,120);
    Level=FMath::Clamp(UGameplayStatics::GetIntOption(Options,TEXT("Bots"),2),1,3);bWatch=UGameplayStatics::GetIntOption(Options,TEXT("Watch"),0)>0;bLobby=UGameplayStatics::GetIntOption(Options,TEXT("Lobby"),0)>0;
#if !UE_BUILD_SHIPPING
    // Bots only, as many rounds as asked, then a report. See Tools/SimulateMatch.ps1.
    if(FParse::Value(FCommandLine::Get(),TEXT("OperatorSim="),SimRounds)){
        PlanTime=.6f;LockTime=.3f;BriefTime=0;OverTime=.4f;int32 Seed=1;FParse::Value(FCommandLine::Get(),TEXT("OperatorSeed="),Seed);
        FMath::RandInit(Seed);FMath::SRandInit(Seed);
    }
    FParse::Value(FCommandLine::Get(),TEXT("OperatorJob="),ForceJob);FParse::Value(FCommandLine::Get(),TEXT("OperatorSetup="),ForceSetup);
#endif
}
void AOperatorMatch::StartPlay(){
    Super::StartPlay();State()->Size=uint8(Size);State()->bLobby=bLobby;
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
    if(!bReady)return;
    for(int32 I=0;I<2;++I)Trophies[I]=GetWorld()->SpawnActor<AOperatorItem>();
    Bomb=GetWorld()->SpawnActor<AOperatorItem>();for(int32 I=0;I<3;++I)Caches.Add(GetWorld()->SpawnActor<AOperatorItem>());
#if !UE_BUILD_SHIPPING
    // Every layout must leave its objective, posts, exits and stashes reachable.
    if(FParse::Param(FCommandLine::Get(),TEXT("OperatorLayouts"))){
        int32 Bad=0;
        for(int32 L=0;L<OC::Layouts().Num();++L){
            State()->SetLayout(L,L);const double From=FPlatformTime::Seconds();const bool Ok=Grid.Build(GetWorld(),Area,Starts[0][0].GetLocation()*FVector(1,1,0));const double Took=(FPlatformTime::Seconds()-From)*1000;
            const FVector Out=Starts[0][0].GetLocation()*FVector(1,1,0),In=Starts[1][0].GetLocation()*FVector(1,1,0);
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
    const int32 S=FMath::RandRange(0,1);const auto& All=Layout(S).Posts;const auto& P=All[FMath::RandRange(0,All.Num()-1)];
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
    auto Known=[&](int32 I){return bAttack||!IsQuiet(I)||Capture[I]>=.5f;};
    int32 Best=-1;for(int32 I=0;I<2;++I)if(Known(I)&&Capture[I]>0&&Capture[I]<1&&(S->Taking[I]==1||S->Taking[I]==2)&&(Best<0||Capture[I]>Capture[Best]))Best=I;
    return Best;
}
void AOperatorMatch::HandleStartingNewPlayer_Implementation(APlayerController* PC){
    auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS)return;
    if(SimRounds>0||bWatch){PS->Team=-1;PC->ChangeState(NAME_Spectating);return;}
    int32 Humans[2]={0,0};EachPlayer([&](AOperatorPlayer& O){if(&O!=PS)++Humans[O.Team];});
    PS->Team=int8(ContractRound::Seat(Humans[0],Humans[1],Size));   // Joins the next round.
    if(PS->Team<0){PC->ChangeState(NAME_Spectating);PC->ClientGotoState(NAME_Spectating);PS->ClientNote(TEXT("Both teams are full. You play as soon as somebody leaves"));}
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("OperatorDefend")))PS->Team=1;
#endif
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
                for(int32 I=0;I<2;++I){const auto& G=OC::GoalAt(Side,Draw[B],I);const int32 Kind=Side?G.Layout:int32(G.Work)*256+G.Flags;for(const int32 K:Kinds)Same+=K==Kind;Kinds.Add(Kind);}
            }
            if(Same<Least){Least=Same;FMemory::Memcpy(Best,Draw,sizeof(Best));}
        }
        FMemory::Memcpy(Offer[Side],Best,sizeof(Best));
    }
    EachPlayer([&](AOperatorPlayer& P){
        const int32 Side=SideOf(P.Team);P.Plan=FOperatorPlan();P.Plan.Bank=Bank[P.Team];P.Plan.BanOffer=BanOffer[P.Team];P.bReady=false;
        for(int32 B=0;B<4;++B)P.Plan.Offers[B]=Offer[Side][B];
    });
    OfferOrgs();
}
void AOperatorMatch::Vote(AOperatorPlayer* Who,int32 B){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bLocked||B<0||B>3||Who->Team<0||Offer[SideOf(Who->Team)][B]==OC::None)return;
    if(!Who->GetPawn())return;
    Who->Plan.Mine=uint8(B);CountVotes(Who->Team);
}
void AOperatorMatch::CountVotes(int32 T){
    uint8 Count[4]={};EachActive([&](AOperatorPlayer& P){if(P.Team==T&&P.Plan.Mine<4)++Count[P.Plan.Mine];});
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)for(int32 I=0;I<4;++I)P.Plan.Votes[I]=Count[I];});
}
void AOperatorMatch::ShowAsk(int32 T){EachPlayer([&](AOperatorPlayer& P){if(P.Team!=T)return;P.Plan.Asked=Asks[T].What;P.Plan.AskedBy=Asks[T].By.IsValid()?Asks[T].By->GetPlayerName():FString();});}
bool AOperatorMatch::Agreed(AOperatorPlayer* Who,uint8 What,const FString& Name,const FString& Terms){
    const int32 T=Who->Team;auto& A=Asks[T];const auto* Asker=A.By.Get();const bool Same=Asker&&Asker->Team==T&&Asker->GetPawn()&&A.What==What;
    const auto Answer=ContractRound::Agree(People(T),Same,Asker==Who);A=FAsk();
    if(Answer==ContractRound::Consent::Ask){
        A.What=What;A.By=Who;
        EachActive([&](AOperatorPlayer& P){if(P.Team==T)P.ClientNote(&P==Who?FString(TEXT("Asked. One of the others has to agree")):FString::Printf(TEXT("%s wants %s. %s"),*Who->GetPlayerName(),*Name,*Terms));});
    }
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_ASK round=%d team=%d what=%d answer=%s people=%d bank=%d"),State()->Round,T,What,Answer==ContractRound::Consent::Go?TEXT("go"):Answer==ContractRound::Consent::Ask?TEXT("ask"):TEXT("withdraw"),People(T),Bank[T]);
    ShowAsk(T);return Answer==ContractRound::Consent::Go;
}
void AOperatorMatch::Buy(AOperatorPlayer* Who,int32 I){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bLocked||I<0||I>=OC::Services||Who->Team<0)return;
    const int32 T=Who->Team,Price=OC::Service(I).Price;if(Who->Plan.Bought&(1<<I)||Bank[T]<Price||!Who->GetPawn())return;
    if(!Agreed(Who,uint8(AskService+I),OC::Service(I).Name,FString::Printf(TEXT("It leaves $%d each"),ContractRound::Share(Bank[T]-Price,Size))))return;
    Bank[T]-=Price;
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Bank=Bank[T];P.Plan.Bought|=1<<I;}});
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T&&&P!=Who)P.ClientNote(FString::Printf(TEXT("%s bought %s"),*Who->GetPlayerName(),OC::Service(I).Name));});
}
bool AOperatorMatch::BuildSites(){
    auto* S=State();S->SetLayout(OC::GoalAt(1,Job[1],0).Layout,OC::GoalAt(1,Job[1],1).Layout);
    const double From=FPlatformTime::Seconds();const FVector Out=Starts[0][0].GetLocation()*FVector(1,1,0);bool Ok=Grid.Build(GetWorld(),Area,Out);
    for(int32 I=0;I<2&&Ok;++I){TArray<FVector> Way;Ok=Grid.Route(Out,Grid.Snap(Site(I)+FVector(-90,0,0)),1,Way);}
    const float Took=float(FPlatformTime::Seconds()-From);S->EndsAt+=Took;S->ForceNetUpdate();   // The time to shop is theirs, however slow this computer is.
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_BUILD round=%d layouts=%d/%d ok=%d in %.0f ms"),S->Round,S->Layout[0],S->Layout[1],Ok,Took*1000);return Ok;
}
void AOperatorMatch::Lock(){
    auto* S=State();S->bLocked=true;EachPlayer([](AOperatorPlayer& P){P.bReady=false;});for(int32 T=0;T<2;++T){Asks[T]=FAsk();ShowAsk(T);}
    for(int32 Side=0;Side<2;++Side){
        const int32 Team=Side?1-S->Attack:S->Attack;int32 Count[4]={},Best=-1;
        EachActive([&](AOperatorPlayer& P){if(P.Team==Team&&P.Plan.Mine<4)++Count[P.Plan.Mine];});
        TArray<int32> Order={0,1,2,3};for(int32 I=3;I>0;--I)Order.Swap(I,FMath::RandRange(0,I));   // Ties and silence are settled at random.
        for(const int32 B:Order)if(Offer[Side][B]!=OC::None&&(Best<0||Count[B]>Count[Best]))Best=B;
        Job[Side]=Offer[Side][Best];
#if !UE_BUILD_SHIPPING
        if(const int32 Force=Side?ForceSetup:ForceJob;Force>=0){Job[Side]=uint8(Force&63);Best=OC::Person(Job[Side]);}
#endif
        Rested[Side][Best]=S->Round+1;
        // A team of bots spends spare money now and then.
        const bool Human=People(Team)>0;
        uint8 Bought=0;EachPlayer([&](AOperatorPlayer& P){if(P.Team==Team)Bought|=P.Plan.Bought;});
        if(!Human&&Bank[Team]>18000&&FMath::FRand()<.4f){const int32 I=FMath::RandRange(0,OC::Services-1);
            // Only what does something for them: a jammer needs people to fool, and knowing the attackers' contract changes nothing a bot does.
            if(!(I==OC::Jammer&&!People(1-Team))&&!(I==OC::Wiretap&&Side)){Bank[Team]-=OC::Service(I).Price;Bought=1<<I;}}
        Services_[Team]=Bought;
        LockOrgs(Team,Human);
        if(Bought&(1<<OC::Embargo)){Banned[1-Team]=BanOffer[Team];EachPlayer([&](AOperatorPlayer& P){if(P.Team!=Team)P.Plan.Banned=BanOffer[Team];});}
        bRacket[1-Side]=(Bought&(1<<OC::Racket))!=0;
        EachPlayer([&](AOperatorPlayer& P){if(P.Team!=Team)P.Plan.bJammed=(Bought&(1<<OC::Jammer))!=0;else P.Plan.Job=Job[Side];});
    }
    // Bots go for the easy goal a little more often than the hard one.
    Target=OC::GoalIndex(Job[0],0)^(FMath::FRand()<.6f?0:1);
    if(!BuildSites()){   // Never seen, but nobody should sit through a round without a floor. Take another of the four.
        const uint8 Chosen=Job[1];bool Ok=false;
        for(int32 B=0;B<4&&!Ok;++B)if(Offer[1][B]!=OC::None&&Offer[1][B]!=Chosen){Job[1]=Offer[1][B];Ok=BuildSites();}
        if(!Ok){Job[1]=Chosen;BuildSites();}
        UE_LOG(LogTemp,Error,TEXT("OPERATOR the ground under %s could not be measured. Using %s"),OC::Job(1,Chosen).Name,OC::Job(1,Job[1]).Name);
        EachPlayer([&](AOperatorPlayer& P){if(P.Team!=S->Attack)P.Plan.Job=Job[1];});
    }
    S->Exit=Exits[0];
    for(int32 I=0;I<2;++I){Trophies[I]->Carrier=nullptr;Trophies[I]->bHome=true;Trophies[I]->Place(AOperatorItem::Trophy,I,Site(I));}
    Bomb->Carrier=nullptr;Bomb->bPlanted=false;Bomb->Place(AOperatorItem::Bomb,0,FVector(0,0,-2000));
    // Stash A tells you about site A, and is always over on B's side of the map. The other way round for B.
    for(int32 I=0;I<3;++I){
        const auto& Spots=I<2?StashSpots[I]:DropSpots;Caches[I]->bOpen=false;
        Caches[I]->Place(I<2?AOperatorItem::Stash:AOperatorItem::Drop,I<2?I:0,Grid.Snap(Spots[FMath::RandRange(0,Spots.Num()-1)]));
    }
    PlaceBoxes();
    // Someone carries the bomb or is the VIP. A person if there is one, so it isn't left to a bot.
    TArray<AOperatorCharacter*> Team;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->Controller)Team.Add(*It);
    if(Team.ContainsByPredicate([](const auto* C){return C->IsPlayerControlled();}))Team.RemoveAll([](const auto* C){return !C->IsPlayerControlled();});
    Vip=nullptr;bVipDown=false;
    if(!Team.IsEmpty()){
        auto* One=Team[FMath::RandRange(0,Team.Num()-1)];
        if(Wants(EOperatorWork::Plant))Bomb->Carrier=One;
        if(WantsVip()){Vip=One;EachPlayer([&](AOperatorPlayer& P){if(P.Team==S->Attack)P.Plan.Vip=One;});}
    }
    GiveGifts();
    for(int32 T=0;T<2;++T){
        // Attackers split up to reach their site. Defenders spread out.
        static const int32 Go[][5]={{0,0,0,1,1},{0,0,1,1,2},{1,1,1,0,0},{0,0,0,0,1}},Keep[][5]={{0,2,2,1,0},{2,2,0,1,2},{2,0,2,0,1},{2,1,0,2,0}};
        const int32 Weak=OC::GoalIndex(Job[1],1);   // More defenders go to the weak site.
        const bool Attacking=T==S->Attack;const int32 Pick=FMath::RandRange(0,3);const float Mood=FMath::FRandRange(.55f,1.35f);int32 N=0;
        for(auto& B:Bots)if(B&&B->GetPlayerState<AOperatorPlayer>()->Team==T){B->NewRound(Attacking,Target,!Attacking?(Weak?Keep[Pick][N%5]:2-Keep[Pick][N%5]):Target?2-Go[Pick][N%5]:Go[Pick][N%5],Mood*FMath::FRandRange(.6f,1.4f),Level);++N;}
    }
    OpenShop();
    S->ForceNetUpdate();
}
void AOperatorMatch::StartRound(){
    auto* S=State();++S->Round;S->Reason.Reset();S->Winner=-1;S->bLastPush=S->bLocked=false;S->FuseEnds=0;S->FuseSite=S->Loose=-1;
    // Halves of six, then overtime with the sides alternating every round.
    // A simulation has no overtime: it plays one match of twelve after another.
    const int32 Past=SimRounds>0?(S->Round-1)%ContractMatch::MaxRounds:S->Round-1;S->bOvertime=SimRounds==0&&Past>=ContractMatch::MaxRounds;
    S->Attack=int8(S->bOvertime?Past%2:ContractMatch::Attacker(Past));
    for(int32 I=0;I<2;++I){Capture[I]=0;S->Capture[I]=S->Taking[I]=0;LoudUntil[I]=0;}
    if(Turret)Turret->Destroy();Turret=nullptr;bTrap[0]=bTrap[1]=false;
    for(auto& G:Guns)if(G)G->Destroy();
    for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)It->Destroy();
    for(auto& K:Kits)if(K)K->Destroy();
    Hits.Reset();Kits.Reset();Guns.Reset();Marked.Reset();bDoubled=false;MarkAt=0;bIntel=false;Hands.Reset();NoiseAt=-10;PushUntil=0;
    // Places that have come free go to whoever is waiting for one.
    if(SimRounds<=0&&!bWatch)for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AOperatorPlayer>();PS&&PS->Team<0&&!PS->IsOnlyASpectator()){
        int32 Humans[2]={0,0};EachPlayer([&](AOperatorPlayer& O){++Humans[O.Team];});
        if(const int32 T=ContractRound::Seat(Humans[0],Humans[1],Size);T>=0){PS->Team=int8(T);PC->ChangeState(NAME_Playing);PC->ClientGotoState(NAME_Playing);}
    }
    FillTeams();FirstContact=-1;
    // Sometimes a rush. Otherwise they look around first, longer where there is more to look at.
    GoAt=FMath::FRand()<.2f?FMath::FRandRange(6.f,11.f):FarApart()?FMath::FRandRange(34.f,62.f):FMath::FRandRange(24.f,48.f);
    TArray<AController*> Teams[2];
    for(FConstControllerIterator It=GetWorld()->GetControllerIterator();It;++It)
        if(auto* C=It->Get())if(const auto* PS=C->GetPlayerState<AOperatorPlayer>();PS&&PS->Team>=0)Teams[PS->Team].Add(C);
    // A new half starts even, as does the whole match. Overtime guarantees a full buy.
    const bool Fresh=ContractRound::FreshStart(Past+1);
    if(Fresh)for(int32 T=0;T<2;++T){Losses[T]=0;S->LossRow[T]=0;}
    for(int32& B:Bank)B=ContractRound::OpeningBank(Past+1,B);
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
            const bool Lived=P->IsAlive()&&!Fresh&&PS->Own[1]!=OC::None;   // Survivors keep what they carry.
            if(!Lived){PS->Own[0]=OC::None;PS->Own[1]=OperatorArmory::Free(T==S->Attack);P->Armor=0;P->bHelmet=P->bKit=false;for(uint8& N:PS->Nade)N=0;}
            P->SetTeam(T,I);P->Revive(At);Equip(PS,P);P->bFrozen=true;P->SetUsing(false);
            const FRotator Face(0,At.Rotator().Yaw,0);
            C->SetControlRotation(Face);if(auto* PC=Cast<APlayerController>(C))PC->ClientSetRotation(Face);
        }
    }
    Asks[0]=Asks[1]=FAsk();Services_[0]=Services_[1]=SiteKnown=0;
    {int32 Seated[2]={0,0},Robots[2]={0,0},Looking=0;for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(const auto* P=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr){if(P->Team<0)++Looking;else ++Seated[P->Team];}
        for(const auto& B:Bots)if(B)++Robots[B->GetPlayerState<AOperatorPlayer>()->Team];
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_SEATS round=%d people=%d-%d bots=%d-%d looking on=%d"),S->Round,Seated[0],Seated[1],Robots[0],Robots[1],Looking);}
    MakeOffers();S->bBriefing=BriefTime>0;SetPhase(EOperatorPhase::Ready,S->bBriefing?BriefTime:PlanTime);BriefTime=0;
}
void AOperatorMatch::GoLive(){
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)It->bFrozen=false;
    LiveAt=NextTick=GetWorld()->GetTimeSeconds();PingAt=0;BlastAt=LiveAt+6;DropAt=LiveAt+FMath::FRandRange(18.f,30.f);
    SetPhase(EOperatorPhase::Live,RoundTime);StartBets();
    for(int32 T=0;T<2;++T){BossSays(T,OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)])).Gift.Hello);CallAt[T]=LiveAt+2;SamePlace[T]=WarnAt[T]=0;}
}

// --- Playing --------------------------------------------------------------------------
void AOperatorMatch::Alive(int32 (&Count)[2]) const{
    Count[0]=Count[1]=0;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team>=0&&It->Controller)++Count[It->Team];
}
bool AOperatorMatch::MayGo(const AOperatorCharacter* C) const{return LiveFor()>=GoAt+(Vip.Get()==C?6:0);}   // The VIP comes in behind the others.
bool AOperatorMatch::IsQuiet(int32 I) const{return Goal(I).Work==EOperatorWork::Hold&&Goal(I).Flags&OperatorHold::Quiet;}
void AOperatorMatch::Rethink(){
    // Only before they set off. The weak site gets likelier once somebody has seen it.
    if(!Going()&&!Gathering()&&FMath::FRand()<.7f)Target=OC::GoalIndex(Job[1],1);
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
    if(S->Phase==EOperatorPhase::Live&&SideOf(Who->Team))for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Hunt&&Won_&&Won_->Team==S->Attack&&FVector::Dist2D(Who->GetActorLocation(),Sites[I])<OnSite){   // Taken down by an attacker, not by a fall or their own fire.
        if(Who->bKit&&!bPatched[I]){bPatched[I]=true;Tell(Who->Team,TEXT("Their kit saved them from the hit list. That one didn't count"));Tell(S->Attack,TEXT("They had a kit. That one didn't count"));continue;}
        ++Fell[I];if(Fell[I]<Goal(I).Need)Tell(S->Attack,FString::Printf(TEXT("%d of %d down at %s"),Fell[I],Goal(I).Need,I?TEXT("B"):TEXT("A")));Reveal(1);}
    if(SideOf(Who->Team))for(int32 I=0;I<2;++I)if(FVector::Dist2D(Who->GetActorLocation(),Sites[I])<1500)LostAt[I]=GetWorld()->GetTimeSeconds();
    if(!Accused.IsEmpty())++SentryKills;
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
void AOperatorMatch::Leaving(APlayerController* PC){
    auto* C=Cast<AOperatorCharacter>(PC->GetPawn());auto* PS=PC->GetPlayerState<AOperatorPlayer>();auto* S=State();if(!C||!PS||!S||PS->Team<0)return;
    const int32 T=PS->Team;const bool Alive_=C->IsAlive();const FString Name=PS->GetPlayerName();PS->Team=-1;   // No longer counted, from here on.
    // A Sixth Man who never came back is still there for the next one to fall.
    if(Returning[T].Get()==PC&&Orgs[T].State==1){Returning[T]=nullptr;Orgs[T].State=0;Orgs[T].At=0;ShowOrg(T);}
    if(Asks[T].By.Get()==PS){Asks[T]=FAsk();ShowAsk(T);}
    if(S->Phase==EOperatorPhase::Ready&&!S->bLocked)CountVotes(T);
    const bool Bearer=Bomb->Carrier==C||(S->Loose>=0&&Trophies[S->Loose]->Carrier==C),WasVip=Vip.Get()==C;
    if(Alive_)LetGo(C);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_LEFT %s team=%d alive=%d phase=%d carried=%d still=%d vip=%d next=%d"),*Name,T,Alive_,int32(S->Phase),Bearer,Bomb->Carrier==C||(S->Loose>=0&&Trophies[S->Loose]->Carrier==C),WasVip,Vip.IsValid()&&Vip.Get()!=C);
    Tell(T,Name+(Alive_&&S->Phase==EOperatorPhase::Live?TEXT(" left the match. What they carried is where they stood"):TEXT(" left the match. A bot takes over next round")));
}
void AOperatorMatch::LetGo(AOperatorCharacter* Who){
    auto* S=State();
    // Whatever they carried stays where they fell.
    for(AOperatorItem* I:{Trophies[0].Get(),Trophies[1].Get(),Bomb.Get()})if(I&&I->Carrier==Who){const FVector At=Grid.Snap(I->Where());I->Carrier=nullptr;I->At=At;I->ForceNetUpdate();}
    if(const int32 Slot=Who->Gun->HasMain()?0:1;S->Phase==EOperatorPhase::Live&&!Who->bUnarmed&&(!Slot||Who->Gun->Held(1)!=OperatorArmory::Free(!SideOf(Who->Team))))Leave(Who,Slot,Feet(Who)+Who->GetActorRightVector()*85);
    for(auto& G:Guns)if(G&&G->Keeper==Who)G->Keeper=nullptr;   // Anyone's now.
    if(Who->bKit){
        Who->bKit=false;
        if(S->Phase==EOperatorPhase::Live){auto* K=GetWorld()->SpawnActor<AOperatorItem>();K->PickAfter=GetWorld()->GetTimeSeconds()+.6f;K->Place(AOperatorItem::Kit,0,Grid.Snap(Feet(Who)-Who->GetActorRightVector()*60));Kits.Add(K);}
    }
    Who->bHauling=false;
    if(Vip.Get()==Who&&(S->Phase==EOperatorPhase::Live||(S->Phase==EOperatorPhase::Ready&&S->bLocked))){
        const bool Early=S->Phase!=EOperatorPhase::Live;   // Gone before it began: somebody else does it, and it costs nothing.
        AOperatorCharacter* Next=nullptr;if(Early||(!bDoubled&&HasPerk(0,OC::BodyDouble)))for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=Who&&It->Team==Who->Team&&It->IsAlive()&&It->Controller&&(!Next||It->IsPlayerControlled()))Next=*It;
        if(Next){bDoubled|=!Early;Vip=Next;EachPlayer([&](AOperatorPlayer& P){if(P.Team==S->Attack){P.Plan.Vip=Next;P.ClientNote(P.GetPawn()==Next?FString(TEXT("You are the VIP now")):TEXT("The VIP is now ")+Next->GetPlayerState()->GetPlayerName());}});}
        else{
            bVipDown=true;const bool Back=Orgs[S->Attack].State==1&&Returning[S->Attack].Get()==Who->Controller,Other=!NeedsVip(0)||!NeedsVip(1);
            if(Other&&!Back&&NeedsVip(Target))Target=1-Target;   // Bots turn to the goal that's left.
            Tell(S->Attack,Back?TEXT("The VIP is down, but back in 6 seconds"):Other?FString::Printf(TEXT("The VIP is down. Only %s is left"),NeedsVip(0)?TEXT("B"):TEXT("A")):FString(TEXT("The VIP is down. Eliminate the defenders")));Tell(1-S->Attack,TEXT("Their VIP is down"));}
    }
}
AOperatorItem* AOperatorMatch::Leave(AOperatorCharacter* Who,int32 Slot,const FVector& Where){
    if(Guns.Num()>=16){int32 Old=Guns.IndexOfByPredicate([](const auto& X){return !X||!X->Keeper.IsValid();});if(Old==INDEX_NONE)Old=0;if(Guns[Old])Guns[Old]->Destroy();Guns.RemoveAt(Old);}   // Never one that is being kept for somebody.
    auto* G=GetWorld()->SpawnActor<AOperatorItem>();G->PickAfter=GetWorld()->GetTimeSeconds()+.6f;G->Rounds=Who->Gun->AmmoIn(Slot);G->Place(AOperatorItem::Gun,Who->Gun->Held(Slot),Grid.Snap(Where));Guns.Add(G);return G;
}
AOperatorItem* AOperatorMatch::GunFor(const AOperatorCharacter* C) const{
    AOperatorItem* Best=nullptr;const FVector Me=Feet(C);float Near=130;const bool Own=C->bUnarmed;
    for(const auto& G:Guns)if(G&&GetWorld()->GetTimeSeconds()>=G->PickAfter&&FMath::Abs(G->At.Z-Me.Z)<110)
        if(const float D=FVector::Dist2D(G->At,Me);D<Near&&(!G->Keeper.IsValid()||G->Keeper==C)&&(Own||G->Site!=C->Gun->Held(OperatorArmory::SlotOf(G->Site)))&&InReach(C,G->At)){Near=D;Best=G;}
    return Best;
}
void AOperatorMatch::DropKey(AOperatorCharacter* Who){
    auto* S=State();if(!Who||!Who->IsAlive())return;
    if(S->Phase==EOperatorPhase::Ready){PutInPool(Who->GetPlayerState<AOperatorPlayer>());return;}
    if(S->Phase!=EOperatorPhase::Live)return;
    if(!Who->bHauling){   // Throw the gun in front of you, for a teammate or for good.
        const int32 I=Who->Gun->HasMain()?0:1;const uint8 Item=Who->Gun->Held(I),Spare=OperatorArmory::Free(!SideOf(Who->Team));if(Who->bUnarmed||Item==OperatorArmory::None||(I&&Item==Spare))return;
        auto* G=Leave(Who,I,Feet(Who)+Who->GetActorForwardVector()*110);G->PickAfter=GetWorld()->GetTimeSeconds()+1;if(auto* PS=Who->GetPlayerState<AOperatorPlayer>())PS->Own[I]=I?Spare:uint8(OperatorArmory::None);
        if(I){const auto* W=OperatorArmory::Gun(Spare);Who->Gun->Put(1,Spare,FIntPoint(W->Magazine,W->Reserve));}else{const FIntPoint Left=Who->Gun->AmmoIn(1);Who->Gun->Put(0,OperatorArmory::None,FIntPoint::ZeroValue);Who->Gun->Put(1,Who->Gun->Held(1),Left);}
        Who->ForceNetUpdate();return;
    }
    if(!Who->bUnarmed){
        Who->Gun->Halt();Who->bUnarmed=true;Who->ForceNetUpdate();
        auto* G=Leave(Who,Who->Gun->HasMain()?0:1,Feet(Who));G->Keeper=Who;return;   // Kept for them while they carry the trophy.
    }
    if(S->Loose<0)return;auto* I=Trophies[S->Loose].Get();if(I->Carrier!=Who)return;
    I->At=Grid.Snap(Feet(Who)+Who->GetActorRightVector()*85);I->Carrier=nullptr;I->PickAfter=GetWorld()->GetTimeSeconds()+1.5f;I->ForceNetUpdate();Who->bHauling=false;
}
void AOperatorMatch::Reveal(int32 ToSide){
    const int32 Team=ToSide?1-State()->Attack:State()->Attack;
    if(!ToSide&&SiteKnown!=3){SiteKnown=3;if(!People(Team))Rethink();}   // Bots act on it as well.
    EachPlayer([&](AOperatorPlayer& P){
        if(P.Team!=Team||P.Plan.Seen!=OC::None)return;
        P.Plan.Seen=Job[1-ToSide];if(!ToSide){P.Plan.SeenSites=3;P.Plan.Fooled=0;}
        P.ClientNote(FString::Printf(TEXT("%s contract: %s"),ToSide?TEXT("Attackers'"):TEXT("Defenders'"),OC::Job(1-ToSide,Job[1-ToSide]).Name));
    });
}
float AOperatorMatch::UseTime(EOperatorUse What,int32 Near,bool bKit) const{
    const float Slow=HasPerk(1,OC::Reinforced)?1.35f:1,Quick=bKit?.6f:1,Half=bKit?.5f:1;
    switch(What){case EOperatorUse::TakeTrophy:return Goal(Near).Seconds*(HasPerk(0,OC::LightFingers)?.5f:1)*Slow*Quick;case EOperatorUse::Deny:return 2.5f*Half;case EOperatorUse::PlantBomb:return Goal(Near).Arm*(HasPerk(0,OC::ShortFuse)?.5f:1)*Slow*Quick;case EOperatorUse::Defuse:return bKit?OC::DefuseKit:OC::DefuseBare;case EOperatorUse::OpenStash:return 2.5f*Half;case EOperatorUse::OpenDrop:return 2*Half;case EOperatorUse::TakeGun:return .35f;case EOperatorUse::CutBox:return Goal(Near).Arm*(HasPerk(0,OC::ShortFuse)?.5f:1)*Slow*Quick;case EOperatorUse::FixBox:return 5*Half;default:return 1;}
}
bool AOperatorMatch::InReach(const AOperatorCharacter* C,const FVector& At) const{return Reaches(Feet(C)+FVector(0,0,C->bIsCrouched?C->CrouchedEye:C->StandingEye),At);}
bool AOperatorMatch::Reaches(const FVector& Eye,const FVector& At) const{
    // Any part of it will do: low ones show over a railing, tall ones past a crate. The last hand's width is forgiven, for things that stand against a wall.
    for(const float Z:{25.f,70.f,115.f}){
        const FVector To=At+FVector(0,0,Z);FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByObjectType(Hit,Eye,To,FCollisionObjectQueryParams(ECC_WorldStatic))||FVector::Dist(Hit.ImpactPoint,To)<14)return true;
    }
    return false;
}
EOperatorUse AOperatorMatch::CanUse(const AOperatorCharacter* C,AOperatorItem** On) const{
    const FVector Me=Feet(C);const int32 Side=SideOf(C->Team);AOperatorItem* Found=nullptr;
    auto Close=[&](AOperatorItem* I,float R){const FVector W=I->Where();if(FVector::Dist2D(W,Me)>=R||FMath::Abs(W.Z-Me.Z)>=110||(Found&&FVector::Dist2D(Found->Where(),Me)<=FVector::Dist2D(W,Me))||!InReach(C,W))return false;Found=I;return true;};
    auto Give=[&](EOperatorUse What){if(On)*On=Found;return What;};if(On)*On=nullptr;
    if(!Side)for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Carry&&Trophies[I]->bHome&&State()->Loose<0&&(!(Goal(I).Flags&OperatorHold::Vip)||Vip.Get()==C)&&Close(Trophies[I],190))return Give(EOperatorUse::TakeTrophy);
    if(!Side&&Bomb->Carrier==C&&!Bomb->bPlanted)for(int32 I=0;I<2;++I)if(Goal(I).Work==EOperatorWork::Plant&&FVector::Dist2D(Me,Sites[I])<Radius(I)&&FMath::Abs(Me.Z-Site(I).Z)<80){Found=Bomb;return Give(EOperatorUse::PlantBomb);}
    if(Side&&Bomb->bPlanted&&Close(Bomb,140))return Give(EOperatorUse::Defuse);
    for(const auto& B:Boxes)if(B&&Goal(B->Site).Work==EOperatorWork::Cut&&B->bOpen==!Side)Close(B,130);
    if(Found)return Give(Side?EOperatorUse::FixBox:EOperatorUse::CutBox);
    for(int32 I=0;I<3;++I)if(Caches[I]->bOpen)Close(Caches[I],150);
    if(Found)return Give(Side?EOperatorUse::Deny:Found->Kind==AOperatorItem::Stash?EOperatorUse::OpenStash:EOperatorUse::OpenDrop);
    if(C->bUnarmed||!C->bHauling)if(Found=GunFor(C);Found)return Give(EOperatorUse::TakeGun);
    return EOperatorUse::None;
}
void AOperatorMatch::Use(AOperatorCharacter* C,EOperatorUse What,AOperatorItem* On){
    if(!On)return;auto* S=State();const FVector Me=Feet(C);const int32 Side=SideOf(C->Team);
    switch(What){
    case EOperatorUse::TakeTrophy:{
        const int32 I=On->Site;
        Trophies[I]->Carrier=C;C->bHauling=true;Trophies[I]->bHome=false;S->Loose=int8(I);S->Exit=Exits[Goal(I).bNearExit?1:0];PingAt=0;S->MulticastSound(AOperatorState::Alert,Me);Reveal(1);
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team)P.ClientNote(&P==C->GetPlayerState()?FString(TEXT("You have the trophy")):C->GetPlayerState()->GetPlayerName()+TEXT(" has the trophy"));});break;}
    case EOperatorUse::PlantBomb:{
        const int32 I=FVector::Dist2D(Me,Sites[0])<FVector::Dist2D(Me,Sites[1])?0:1;
        // In front of the feet, unless that is inside something or off an edge.
        const FVector Ahead=Me+C->GetActorForwardVector()*30,Put=Grid.Snap(Ahead);
        Bomb->Carrier=nullptr;Bomb->At=Grid.Free(Ahead)&&FMath::Abs(Put.Z-Me.Z)<30&&InReach(C,Put)?Put:Me;Bomb->bPlanted=true;Bomb->Site=uint8(I);
        S->FuseSite=int8(I);S->FuseEnds=S->GetServerWorldTimeSeconds()+Goal(I).Seconds-(HasPerk(0,OC::ShortFuse)?5:0);S->MulticastSound(AOperatorState::Alert,Me);Reveal(1);
        int32 Count[2];Alive(Count);UE_LOG(LogTemp,Display,TEXT("OPERATOR_PLANT at=%.1f fuse=%.0f attackers=%d defenders=%d"),LiveFor(),S->FuseEnds-S->GetServerWorldTimeSeconds(),Count[S->Attack],Count[1-S->Attack]);break;}
    case EOperatorUse::Defuse:
        Bomb->bPlanted=false;S->FuseEnds=0;S->MulticastSound(AOperatorState::Defused,Me);EndRound(C->Team,AOperatorState::Defused_,TEXT("Bomb defused"));break;
    case EOperatorUse::CutBox:case EOperatorUse::FixBox:{
        AOperatorItem* B=On;
        B->bOpen=Side!=0;B->ForceNetUpdate();const int32 I=B->Site,Cut=CutAt(I);Capture[I]=float(Cut)/OC::Boxes;S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));
        S->MulticastSound(AOperatorState::Defused,Me);if(!Side)Reveal(1);
        if(Cut<OC::Boxes){Tell(S->Attack,Side?FString::Printf(TEXT("They switched a fuse box back on at %s"),I?TEXT("B"):TEXT("A")):FString::Printf(TEXT("%d of %d boxes off at %s"),Cut,OC::Boxes,I?TEXT("B"):TEXT("A")));if(Side)Tell(C->Team,TEXT("Fuse box back on"));else Tell(1-C->Team,FString::Printf(TEXT("They are cutting the power at %s"),I?TEXT("B"):TEXT("A")));}
        else EndRound(S->Attack,AOperatorState::Held,FString::Printf(TEXT("Power cut at %s"),I?TEXT("B"):TEXT("A")),I);
        break;}
    case EOperatorUse::OpenStash:{
        Feat(C->Team,EOperatorFeat::Intel);++Opened;On->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
        const int32 About=On->Site;const bool Lie=HasPerk(1,OC::TallTales);const int32 Told=Lie?1-About:About;
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team){if(!(P.Plan.SeenSites&(1<<About))&&Lie)P.Plan.Fooled|=1<<About;P.Plan.SeenSites|=1<<About;P.ClientNote(FString::Printf(TEXT("Intel: site %s is %s, their %s site"),About?TEXT("B"):TEXT("A"),*FString(Layout(Told).Name).ToLower(),OC::GoalIndex(Job[1],Told)?TEXT("weak"):TEXT("strong")));}});
        if(!Lie)SiteKnown|=1<<About;Rethink();if(Lie&&!Going()&&Target==OC::GoalIndex(Job[1],1)&&FMath::FRand()<.7f)Target=1-Target;break;}
    case EOperatorUse::OpenDrop:{
        ++Opened;On->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
        TArray<FVector_NetQuantize> Seen;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==1-C->Team)Seen.Add(It->GetActorLocation());
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team){P.Plan.Spotted=Seen;P.Plan.SpottedAt=S->GetServerWorldTimeSeconds();P.ClientNote(TEXT("Intel: every defender marked on your radar"));}});break;}
    case EOperatorUse::Deny:{
            Feat(C->Team,EOperatorFeat::Intel);const int32 I=On==Caches[2]?2:On->Site;
            // Worth going forward for: the first terminal gives away their contract, anything after that shows where they are.
            ++Denied;On->bOpen=false;S->MulticastSound(AOperatorState::Money,Me);
            bool Known=false;EachPlayer([&](AOperatorPlayer& P){Known|=P.Team==C->Team&&P.Plan.Seen!=OC::None;});
            if(I<2&&!Known){Reveal(1);Tell(C->Team,TEXT("Terminal taken. You know their contract"));}
            else{for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==S->Attack)Marked.Add(*It,GetWorld()->GetTimeSeconds()+4);Tell(C->Team,I<2?TEXT("Terminal taken. Attackers on your radar"):TEXT("Drop taken. Attackers on your radar"));}
            Tell(1-C->Team,I<2?TEXT("They took one of your terminals"):TEXT("They took the drop and can see you"));break;}
    case EOperatorUse::TakeGun:
        if(auto* G=On;Guns.Contains(G)){
            const int32 Slot=OperatorArmory::SlotOf(G->Site);
            if(G->Keeper!=C){
                // Whatever was in that hand stays here instead, unless it's the free pistol or already on the ground.
                bool Out=false;auto* PS=C->GetPlayerState<AOperatorPlayer>();
                for(int32 K=Guns.Num()-1;K>=0;--K)if(auto* O=Guns[K].Get();O&&O->Keeper==C){
                    // The one that was being kept stays where it lies, so it leaves the hands. It can't be in both places.
                    const int32 Was=OperatorArmory::SlotOf(O->Site);const uint8 Spare=OperatorArmory::Free(!Side);O->Keeper=nullptr;
                    if(Was==1&&O->Site==Spare){Guns.RemoveAt(K);O->Destroy();continue;}   // The free pistol: everyone has one.
                    if(Was==Slot){Out=true;continue;}
                    if(Was){const auto* W=OperatorArmory::Gun(Spare);C->Gun->Put(1,Spare,FIntPoint(W->Magazine,W->Reserve));}else C->Gun->Put(0,OperatorArmory::None,FIntPoint::ZeroValue);
                    if(PS)PS->Own[Was]=Was?Spare:uint8(OperatorArmory::None);
                }
                if(!Out&&C->Gun->Held(Slot)!=OperatorArmory::None&&C->Gun->Held(Slot)!=OperatorArmory::Free(!Side))Leave(C,Slot,Me+C->GetActorRightVector()*45);
                C->Gun->Put(Slot,G->Site,G->Rounds);if(PS)PS->Own[Slot]=G->Site;++Picked;
            }
            Guns.Remove(G);G->Destroy();C->bUnarmed=false;C->ForceNetUpdate();
        }
        break;
    default:break;
    }
}
void AOperatorMatch::TickHands(float Step){
    const float Now=GetWorld()->GetTimeSeconds();
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* C=*It;if(!C->Controller||C->Team<0)continue;
        AOperatorItem* On=nullptr;const auto What=C->IsAlive()?CanUse(C,&On):EOperatorUse::None;auto& H=Hands.FindOrAdd(C);
        // Hands need to be still and free. Moving, letting go, shooting, reloading, changing guns or turning to another thing starts it over.
        if(What==EOperatorUse::None||What!=H.What||On!=H.On.Get()||!C->IsUsing()||C->GetVelocity().Size2D()>70||C->HandsBusy())H={What,On,C->Presses,Now};
        else if(H.Press!=C->Presses){H.Press=C->Presses;H.Since=C->UsingSince;}   // Pressed since the last look: count from the press itself.
        else if(Now-H.Since>.3f&&Now-H.Since<.5f&&Cast<AOperatorBot>(C->Controller)&&Now>CallAt[C->Team]){   // Bots say what they are busy with.
            const TCHAR* Line=What==EOperatorUse::PlantBomb?TEXT("Planting, cover me"):What==EOperatorUse::Defuse?TEXT("I'm on the bomb, cover me"):What==EOperatorUse::TakeTrophy?TEXT("Lifting it, watch my back"):What==EOperatorUse::CutBox?TEXT("Cutting a fuse box"):What==EOperatorUse::FixBox?TEXT("Switching it back on"):nullptr;
            if(Line){CallAt[C->Team]=Now+3;Say(C->Team,C->GetPlayerState()->GetPlayerName(),Line);}
        }
        const float Takes=UseTime(What,FVector::Dist2D(C->GetActorLocation(),Sites[0])<FVector::Dist2D(C->GetActorLocation(),Sites[1])?0:1,C->bKit);
        C->SetPrompt(What,uint8(FMath::Clamp((Now-H.Since)/Takes,0.f,1.f)*100));
        if(What==EOperatorUse::Defuse&&!ContractRound::DefuseInTime(H.Since,Takes,State()->FuseEnds))continue;   // Too late, even if this look comes before the bang. World and server time are the same here.
        if(What!=EOperatorUse::None&&Now-H.Since>=Takes){H.What=EOperatorUse::None;C->SetPrompt(EOperatorUse::None,0);Use(C,What,On);if(State()->Phase!=EOperatorPhase::Live)return;}
    }
}
void AOperatorMatch::TickKits(){
    for(int32 I=Kits.Num()-1;I>=0;--I){
        auto* K=Kits[I].Get();if(!K||GetWorld()->GetTimeSeconds()<K->PickAfter)continue;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||!It->Controller||It->Team<0||It->bKit||FVector::Dist2D(K->At,It->GetActorLocation())>90||FMath::Abs(K->At.Z-Feet(*It).Z)>110||!InReach(*It,K->At))continue;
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
        if(FVector::Dist2D(It->GetActorLocation(),Sites[I])<850){SiteKnown|=1<<I;EachPlayer([&](AOperatorPlayer& P){if(P.Team!=S->Attack)return;P.Plan.SeenSites|=1<<I;if(P.Plan.Fooled&(1<<I)){P.Plan.Fooled&=~(1<<I);P.ClientNote(FString::Printf(TEXT("The terminal lied about site %s"),I?TEXT("B"):TEXT("A")));}});}
    for(int32 I=0;I<2;++I)if(bTrap[I])for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive()&&FVector::Dist2D(It->GetActorLocation(),Sites[I])<Radius(I)+90){
        bTrap[I]=false;AOperatorGrenade::Trap(GetWorld(),Site(I)+FVector(0,0,30));Marked.Add(*It,Now+2);
        Tell(1-S->Attack,FString::Printf(TEXT("The smoke trap went off at %s. They're inside"),I?TEXT("B"):TEXT("A")));Tell(S->Attack,TEXT("You walked into a smoke trap"));break;}
    if(HasGift(1,OC::Spotter)&&LiveFor()>=SpotAt){
        SpotAt=LiveFor()+OC::SpotEvery;TMap<FString,int32> Seen;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==S->Attack&&It->IsAlive()&&It->Controller){Marked.Add(*It,Now+1.2f);++Seen.FindOrAdd(PlaceName(It->GetActorLocation()));}
        Seen.ValueSort([](int32 A,int32 B){return A>B;});FString Line;int32 N=0;for(const auto& P:Seen)if(N++<2)Line+=FString::Printf(TEXT("%s%d at %s"),N>1?TEXT(", "):TEXT(""),P.Value,*P.Key);
        if(!Line.IsEmpty())BossSays(1-S->Attack,*Line);
    }
    if(Now>=SeekAt){   // A kit on a hit list: whoever carries it sees the defenders on that site.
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
        if(!Seen.IsEmpty()){
            EachPlayer([&](AOperatorPlayer& P){if(P.Team!=S->Attack){P.Plan.Spotted=Seen;P.Plan.SpottedAt=S->GetServerWorldTimeSeconds();}});
            for(auto& B:Bots)if(B)if(const auto* PS=B->GetPlayerState<AOperatorPlayer>();PS&&PS->Team!=S->Attack){const FVector* Near=nullptr;const FVector Me=B->GetPawn()?B->GetPawn()->GetActorLocation():FVector::ZeroVector;for(const auto& V:Seen)if(FVector::Dist2D(V,Me)<1800&&(!Near||FVector::Dist2D(V,Me)<FVector::Dist2D(*Near,Me)))Near=&V;if(Near)B->Hear(*Near,120);}
        }
    }
    if(!bIntel&&LiveFor()>=10){
        bIntel=true;for(int32 I=0;I<2;++I)Caches[I]->bOpen=true;
        for(int32 Side=0;Side<2;++Side)if(Services_[Side?1-S->Attack:S->Attack]&(1<<OC::Wiretap))Reveal(Side);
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
    if(Bomb->bPlanted){
        if(S->GetServerWorldTimeSeconds()<S->FuseEnds)return;
        const FVector At=Bomb->At;const int32 I=S->FuseSite;Bomb->bPlanted=false;Bomb->At=FVector(0,0,-2000);Blast(At,2);
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(const float D=FVector::Dist(It->GetActorLocation(),At);It->IsAlive()&&D<900)It->TakeDamage(220*(1-D/900),FDamageEvent(),nullptr,nullptr);
        EndRound(S->Attack,AOperatorState::Bombed,FString::Printf(TEXT("Site %s blown up"),I?TEXT("B"):TEXT("A")),I);return;
    }
    for(AOperatorItem* I:{S->Loose>=0?Trophies[S->Loose].Get():nullptr,Wants(EOperatorWork::Plant)?Bomb.Get():nullptr}){
        if(!I)continue;const bool Trophy=I->Kind==AOperatorItem::Trophy;
        if(!I->Carrier&&Now>=I->PickAfter)for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(!It->IsAlive()||!It->Controller||It->Team<0||FVector::Dist2D(I->At,It->GetActorLocation())>(Trophy&&It->bKit&&It->Team!=S->Attack?180:90)||FMath::Abs(I->At.Z-Feet(*It).Z)>110||!InReach(*It,I->At))continue;
            if(It->Team==S->Attack){I->Carrier=*It;if(Trophy)It->bHauling=true;break;}
            if(!Trophy)continue;
            I->bHome=true;I->At=Site(I->Site);S->Loose=-1;S->MulticastSound(AOperatorState::Defused,I->At);
            Tell(It->Team,TEXT("Trophy recovered"));Tell(S->Attack,TEXT("The trophy is back on its site"));break;
        }
        if(!Trophy||S->Loose<0)continue;
        if(PingAt<Now){PingAt=Now+3;S->Tracked=I->Where();}   // The trophy is tagged. Defenders get its position now and then.
        if(I->Carrier&&FVector::Dist2D(I->Where(),FVector(S->Exit))<380){const int32 From=I->Site;I->Carrier=nullptr;EndRound(S->Attack,AOperatorState::Stolen,TEXT("Trophy delivered"),From);return;}
    }
    for(int32 I=0;I<2;++I){
        const auto& G=Goal(I);
        if(G.Work==EOperatorWork::Hunt){Capture[I]=FMath::Min(1.f,float(Fell[I])/G.Need);S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));if(Fell[I]>=G.Need){EndRound(S->Attack,AOperatorState::Held,FString::Printf(TEXT("Site %s cleared out"),I?TEXT("B"):TEXT("A")),I);return;}}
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
        int32 Left=0;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)Left+=It->IsAlive()&&It->Team==State()->Attack;
        const bool Few=G.Flags&OperatorHold::Crew&&On[0]<FMath::Min(OperatorHold::CrewSize,Left);
        const int32 Way=On[0]&&!Few?(On[1]?2:1):On[1]?3:0;
        const bool Hush=G.Flags&OperatorHold::Quiet&&Now-NoiseAt<1;
        if(Way==1&&!Hush)Capture[I]=FMath::Min(1.f,Capture[I]+Step/G.Seconds*(HasPerk(0,OC::RushJob)?1.35f:1)*(Tools[0]?1.25f:1)/(HasPerk(1,OC::Reinforced)?1.35f:1));
        else if(!Clear&&Way==3)Capture[I]=FMath::Max(0.f,Capture[I]-Step/(Tools[1]?3.5f:7.f));
        else if(!Clear&&Way==0)Capture[I]=FMath::Max(0.f,Capture[I]-Step/35);
        if(Capture[I]>(G.Flags&OperatorHold::Quiet?.5f:.05f))Reveal(1);   // A quiet hold stays secret for longer.
        S->Taking[I]=uint8(Way);S->Capture[I]=uint8(FMath::RoundToInt(Capture[I]*100));
        if(Capture[I]>=1){++Takeovers;EndRound(S->Attack,AOperatorState::Held,Escort?TEXT("VIP kept safe"):FString::Printf(TEXT("Site %s held"),I?TEXT("B"):TEXT("A")),I);return;}
    }
}
void AOperatorMatch::EndRound(int32 Winner,AOperatorState::EWay Way,const FString& Why,int32 AtSite){
    auto* S=State();if(S->Phase!=EOperatorPhase::Live)return;
    EndBets(Winner);for(int32 T=0;T<2;++T)if(Orgs[T].What!=OC::None)OrgUse[Orgs[T].What][1]+=T==Winner;
    S->Winner=int8(Winner);S->Reason=Why;
    if(Winner==0)++S->Blue;else if(Winner==1)++S->Orange;
    int32 Count[2];Alive(Count);const bool Attack=Winner==S->Attack;
    if(AtSite<0&&S->FuseSite>=0&&Attack)AtSite=S->FuseSite;   // Planted and won is a finished job. A job finished at the other site is its own.
    const bool bGoal=Attack&&AtSite>=0;
    for(int32 T=0;T<2;++T){
        // Any win pays more than any loss. Finishing the contract pays more again.
        int32 Pay;if(T==Winner){Losses[T]=0;Pay=T==S->Attack?(bGoal?Goal(AtSite).Pay:OC::PlainWin):OC::GoalAt(1,Job[1],0).Pay;}
        else Pay=ContractRound::LossPay(++Losses[T]);
        const auto& Man=OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)]));const int32 Owed=Deal[T]!=2?0:T==Winner?Man.Perk.IfWon():Man.Perk.IfLost();
        Bank[T]=ContractRound::AfterRound(Bank[T],Pay,Owed);   // Below zero is a debt, and the next pay goes towards it.
        if(Deal[T]){auto& Use=PerkUse[SideOf(T)*4+OC::Person(Job[SideOf(T)])];Use[1]+=T==Winner;Use[3]+=T==Winner&&Deal[T]==2;}
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)P.Plan.Collected=Owed;});
        EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Bank=Bank[T];P.Plan.Seen=Job[1-SideOf(T)];}});
        Tell(T,FString::Printf(TEXT("%s  +$%s"),T!=Winner?TEXT("Loss payment"):T==S->Attack&&!bGoal?TEXT("Won the round, contract unfinished"):TEXT("Contract paid"),*FText::AsNumber(Pay).ToString())+(Owed?FString::Printf(TEXT("   %s takes $%s"),Man.Name,*FText::AsNumber(Owed).ToString()):FString()));
    }
    for(int32 T=0;T<2;++T)S->LossRow[T]=uint8(FMath::Min(Losses[T],OC::LossSteps));
    if(Winner>=0)S->History.Add(uint8(Winner|Way<<1));
    AttackWins+=Attack;
    for(int32 T=0;T<2;++T){   // The contract person has an opinion.
        static const TCHAR* Done[]={TEXT("That's what I paid for. Lovely work."),TEXT("Contract finished, money's in. Call me again."),TEXT("Clean. The full amount is yours.")},*Plain[]={TEXT("You won. You also forgot what I hired you for."),TEXT("Good fight. Finish the job next time and I'll pay in full.")},
            *Lost[]={TEXT("That was not the plan."),TEXT("Disappointing. Get yourselves together."),TEXT("I've seen worse. Not often.")},*Kept[]={TEXT("Nobody got past you. Paid in full."),TEXT("Site's still ours. Good."),TEXT("Exactly as agreed.")};
        BossSays(T,T!=Winner?Lost[FMath::RandRange(0,2)]:T!=S->Attack?Kept[FMath::RandRange(0,2)]:bGoal?Done[FMath::RandRange(0,2)]:Plain[FMath::RandRange(0,1)]);
    }
    Lengths.Add(LiveFor());Contacts.Add(FirstContact);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_ROUND %d winner=%d length=%.1f contact=%.1f alive=%d-%d attack=%d goal=%d job=%s setup=%s why=%s"),S->Round,Winner,LiveFor(),FirstContact,Count[0],Count[1],S->Attack,bGoal?1+OC::GoalIndex(Job[0],AtSite):0,OC::Job(0,Job[0]).Name,OC::Job(1,Job[1]).Name,*Why);
    // Level after twelve: play pairs, one attack each, until someone leads. Six extra at most.
    const bool Over=SimRounds>0?S->Round>=SimRounds:ContractRound::Finished(S->Blue,S->Orange,S->Round);
    if(Over&&SimRounds>0){S->Phase=EOperatorPhase::Over;Report();return;}
    if(Over)S->Winner=int8(ContractMatch::MatchWinner(S->Blue,S->Orange));
    SetPhase(Over?EOperatorPhase::Finished:EOperatorPhase::Over,Over?12:OverTime);
}
void AOperatorMatch::Tick(float Dt){
    Super::Tick(Dt);
    auto* S=State();if(!bReady||!S)return;const float Now=GetWorld()->GetTimeSeconds();
    switch(S->Phase){
    case EOperatorPhase::Waiting:{
        if(Now<=1||(SimRounds<=0&&GetNumPlayers()<=0))break;
        if(bLobby&&SimRounds<=0){   // The host starts it. Without one, everyone together. A full house needs no asking.
            bool Host=false,All=true;int32 Here=0;
            for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(const auto* PS=PC->GetPlayerState<AOperatorPlayer>()){++Here;All&=PS->bReady;Host|=PS->bReady&&PC->IsLocalController();}
            if(!Host&&!All&&Here<Size*2)break;
        }
        StartRound();break;}
    case EOperatorPhase::Ready:
        CheckReady();
        if(S->bBriefing){
            if(S->Left()<=0){S->bBriefing=false;EachPlayer([](AOperatorPlayer& P){P.bReady=false;});SetPhase(EOperatorPhase::Ready,PlanTime);}
        }else if(!S->bLocked){
            // No need to wait once every person has voted.
            int32 All=0,Voted=0;EachActive([&](AOperatorPlayer& P){++All;Voted+=P.Plan.Mine<4;});
            if(All>1&&Voted==All&&S->Left()>LockTime+3)S->EndsAt=S->GetServerWorldTimeSeconds()+LockTime+3;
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
        if(Now<NextTick)break;
        const float Step=FMath::Clamp(Now-NextTick+.1f,.1f,.4f);NextTick=Now+.1f;
        TickSides();TickOrgs();TickBets();TickKits();TickHands(Step);if(S->Phase!=EOperatorPhase::Live)break;
        TickGoal(Step);if(S->Phase!=EOperatorPhase::Live)break;
        const int32 A=S->Attack;int32 Count[2];Alive(Count);const bool Fuse=S->FuseSite>=0;
        // Nobody left to defuse it: let it go off, so the round ends on the bomb.
        if(!Count[1-A]&&Bomb->bPlanted)S->FuseEnds=FMath::Min(S->FuseEnds,float(S->GetServerWorldTimeSeconds())+2);
        else if(!Count[1-A])EndRound(Count[A]||Fuse?A:1-A,AOperatorState::Wiped,TEXT("Defenders eliminated"));
        else if(!Count[A]&&!Fuse)EndRound(1-A,AOperatorState::Wiped,TEXT("Attackers eliminated"));   // A planted bomb still has to be defused.
        else if(S->Left()<=0&&!Fuse){
            // A job under way may finish, for 20 seconds at most: carrying the trophy, a hold that is filling or contested, or hands on a trophy,
            // the bomb or a fuse box. It ends the moment nobody is working on it. A bomb that gets planted runs its own clock from there.
            bool Active=S->Loose>=0&&Trophies[S->Loose]->Carrier!=nullptr;for(int32 I=0;I<2;++I)Active|=Goal(I).Work==EOperatorWork::Hold&&Capture[I]>0&&Capture[I]<1&&(S->Taking[I]==1||S->Taking[I]==2);
            for(const auto& H:Hands)Active|=H.Key.IsValid()&&H.Key->IsAlive()&&(H.Value.What==EOperatorUse::CutBox||H.Value.What==EOperatorUse::PlantBomb||H.Value.What==EOperatorUse::TakeTrophy)&&H.Key->IsUsing()&&H.Key->PromptPart>0;
            if(!S->bLastPush)PushUntil=Now+20;
            if(!Active||Now>PushUntil)EndRound(1-A,AOperatorState::Clock,S->bLastPush?TEXT("Last push stopped"):TEXT("Time ran out"));else S->bLastPush=true;
        }
        break;}
    case EOperatorPhase::Over:if(S->Left()<=0)StartRound();break;
    case EOperatorPhase::Finished:if(S->Left()<=0){NewMatch();StartRound();}break;
    }
}

// --- Bots -----------------------------------------------------------------------------
bool AOperatorMatch::Errand(const AOperatorBot* Bot,FVector& Where,bool& bUse) const{
    const auto* C=Cast<AOperatorCharacter>(Bot->GetPawn());const auto* S=State();if(!C||S->Phase!=EOperatorPhase::Live)return false;
    const FVector Me=Feet(C);bUse=false;
    auto Nearest=[&](const FVector& To){   // Is this the closest living bot on the team?
        for(const auto& B:Bots)if(B&&B!=Bot)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&FVector::Dist(Feet(O),To)<FVector::Dist(Me,To))return false;
        return true;
    };
    auto Beside=[&](const AOperatorItem* I){
        // The nearest side of it that isn't behind a wall.
        const FVector At=I->Where(),Off=(Me-At).GetSafeNormal2D()*85;Where=Grid.Snap(At+Off);
        for(const float Turn:{0.f,45.f,-45.f,90.f,-90.f,135.f,-135.f,180.f}){const FVector P=At+FRotator(0,Turn,0).RotateVector(Off);if(!Grid.Free(P))continue;const FVector Q=Grid.Snap(P);if(Reaches(Q+FVector(0,0,C->StandingEye),At)){Where=Q;break;}}
        bUse=FVector::Dist2D(Me,At)<125&&InReach(C,At);
    };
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
        if(G.Work==EOperatorWork::Plant&&!Bomb->bPlanted){
            if(Bomb->Carrier==C&&Going()){bUse=CanUse(C)==EOperatorUse::PlantBomb;Where=bUse?Me:Grid.Snap(Site(Target)+(Me-Site(Target)).GetSafeNormal2D()*Radius(Target)*.6f);return true;}
            if(!Bomb->Carrier&&Nearest(Bomb->At)){Where=Grid.Snap(Bomb->At);return true;}
        }
    }else{
        if(Bomb->bPlanted){
            // Five seconds saved is worth sending someone from further off.
            auto Cost=[&](const AOperatorCharacter* O){return FVector::Dist(Feet(O),Bomb->At)-(O->bKit?2000:0);};
            for(const auto& B:Bots)if(B&&B!=Bot)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&Cost(O)<Cost(C))return false;
            Beside(Bomb);return true;}
        for(const auto& B:Boxes)if(B&&!B->bOpen&&Goal(B->Site).Work==EOperatorWork::Cut&&Nearest(B->At)){Beside(B);return true;}
        if(Loose){Where=Grid.Snap(FVector(S->Tracked));return FVector::Dist2D(Me,Where)>120;}
    }
    if(!C->bKit)for(const auto& K:Kits)if(K&&FVector::Dist2D(K->At,Me)<600&&Nearest(K->At)){Where=Grid.Snap(K->At);return true;}
    // With a bet on it, one bot goes out of its way: whoever has the shortest walk to any of it.
    if(const int32 T=C->Team;Bets[T].State==1&&Clause(T).What==EOperatorFeat::Intel&&!C->bHauling&&Bomb->Carrier!=C&&Vip.Get()!=C&&Alarm(!SideOf(T))<0){
        const AOperatorItem* Best=nullptr;const AOperatorCharacter* Who=nullptr;float Least=4500;
        for(const auto& B:Bots)if(B)if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->IsAlive()&&C->IsFriend(O)&&!O->bHauling&&Bomb->Carrier!=O&&Vip.Get()!=O)
            for(const auto& I:Caches)if(I->bOpen)if(const float D=FVector::Dist2D(I->At,Feet(O));D<Least){Least=D;Best=I;Who=O;}
        if(Best&&Who==C){Beside(Best);return true;}
    }
    // Pick up intel and money when it's on the way.
    if(!S->bLastPush&&(SideOf(C->Team)||!Going())&&Alarm(!SideOf(C->Team))<0)for(const auto& I:Caches)if(I->bOpen&&FVector::Dist2D(I->At,Me)<(SideOf(C->Team)?1500:1100)&&Nearest(I->At)){Beside(I);return true;}
    return false;
}
void AOperatorMatch::Report(){
    const int32 Quiet=Contacts.RemoveAll([](float V){return V<0;});   // Rounds without a shot fired at anyone have no first contact.
    auto Middle=[](TArray<float> V){V.Sort();return V.IsEmpty()?0.f:V[V.Num()/2];};
    float Stuck=0;int32 Kills=0;
    for(auto& B:Bots)if(B){Stuck+=B->StuckSeconds;Kills+=B->GetPlayerState<AOperatorPlayer>()->Kills;}
    for(uint8 I=0;I<OperatorArmory::Items;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_GUN %s|%d|%d"),*OperatorArmory::NameOf(I),Sold[I],GunKills[I]);
    for(int32 K=0;K<4;++K)UE_LOG(LogTemp,Display,TEXT("OPERATOR_NADE %s|%d"),OperatorArmory::Nade(K).Name,Thrown[K]);
    for(int32 I=0;I<8;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_PERK %s|%d|%d|%d|%d"),OC::Broker(I/4,I%4).Perk.Name,PerkUse[I][0],PerkUse[I][1],PerkUse[I][2],PerkUse[I][3]);
    for(int32 I=0;I<3;++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_ORG %s|%d|%d|%d"),OC::Org(I).Name,OrgUse[I][0],OrgUse[I][1],OrgUse[I][2]);
    for(int32 A=0;A<2;++A)for(int32 I=0;I<OC::Clauses(A).Num();++I)UE_LOG(LogTemp,Display,TEXT("OPERATOR_CLAUSE %s %s|%d|%d"),A?TEXT("D"):TEXT("A"),OC::Clauses(A)[I].Name,BetUse[A][I][0],BetUse[A][I][1]);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_SIM rounds=%d blue=%d orange=%d attack=%d median=%.1f contact=%.1f nocontact=%d kills=%d opened=%d denied=%d picked=%d stuck=%.1f bank=%d/%d sentry=%d"),
        State()->Round,State()->Blue,State()->Orange,AttackWins,Middle(Lengths),Middle(Contacts),Quiet,Kills,Opened,Denied,Picked,Stuck,Bank[0],Bank[1],SentryKills);
    bReady=false;FPlatformMisc::RequestExit(false);
}
