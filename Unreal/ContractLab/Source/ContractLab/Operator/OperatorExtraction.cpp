#include "OperatorMatch.h"
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace {
bool AtLift(const AOperatorCharacter* C,const FOperatorLiftState& Pad){
    const FVector D=C->GetActorLocation()-Pad.Center;
    return OperatorTower::Inside(D.X,D.Y,D.Z);
}
bool Passenger(const AOperatorCharacter* C){
    if(!C||!C->CanAct()||!C->GetController())return false;
    const auto* PS=C->GetPlayerState<AOperatorPlayer>();
    return PS&&PS->Team>=0&&PS->Team==C->Team&&PS->Transfer.Outcome==EOperatorExit::Active;
}
}

void AOperatorMatch::SetupTower(){
#if !UE_BUILD_SHIPPING
    const TCHAR* Cmd=FCommandLine::Get();
    FString Tour;
    if(SimRounds||!FParse::Param(Cmd,TEXT("OperatorTower"))||FParse::Value(Cmd,TEXT("OperatorTour="),Tour)||
       !GetWorld()->GetMapName().EndsWith(TEXT("Operator_Customs")))return;
    bTowerCover=FParse::Param(Cmd,TEXT("OperatorTowerCover"));
    bFloorViews=FParse::Param(Cmd,TEXT("OperatorTowerFloors"));
    bSwapDistricts=FParse::Param(Cmd,TEXT("OperatorSwapDistricts"));
    if(bFloorViews)FParse::Value(Cmd,TEXT("OperatorFloorPreview="),PreviewFloor);
    auto Add=[&](const TCHAR* Name,FVector At){
        FParse::Value(Cmd, *FString::Printf(TEXT("Tower%sX="),Name),At.X);
        FParse::Value(Cmd, *FString::Printf(TEXT("Tower%sY="),Name),At.Y);
        FParse::Value(Cmd, *FString::Printf(TEXT("Tower%sZ="),Name),At.Z);
        State()->Lifts.AddDefaulted_GetRef().Center=At;
    };
    Add(TEXT("West"),FVector(-3315,495,0));
    Add(TEXT("Mid"),FVector(445,785,0));
    Add(TEXT("East"),FVector(2655,75,0));
    State()->ForceNetUpdate();
#endif
}

void AOperatorMatch::TraceExit(const TCHAR* Event,const AOperatorCharacter* C,const AOperatorPlayer* PS) const{
    if(!bEconomy||!C||!PS||PS->Team<0)return;
    const auto* S=State();
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_TOWER event=%s seq=%d round=%d cover=%d team=%d seat=%d bank=%d alive=%d outcome=%d pad=%d secured=%d %s"),
        Event,S->TowerRound,S->Round,int32(bTowerCover),int32(PS->Team),int32(C->Seat),Bank[PS->Team],int32(C->IsAlive()),
        int32(PS->Transfer.Outcome),int32(PS->Transfer.Lift),
        int32(PS->Transfer.Outcome==EOperatorExit::Saved&&PS->TowerClaim.Sequence==S->TowerRound),*GearOf(PS));
}

bool AOperatorMatch::BeginExtraction(bool bFinished,int32 Living){
    auto* S=State();
    const bool Run=OperatorTower::Eligible(!S->Lifts.IsEmpty(),S->Round,ContractMatch::MaxRounds/2,bFinished,Living);
    if(Run){
        SetPhase(EOperatorPhase::Extract,float(OperatorTower::Duration));
        NextTowerEvent=S->ExtractEnds=S->GetServerWorldTimeSeconds()+OperatorTower::Duration;
        S->bLastPush=false;S->FuseEnds=0;S->FuseSite=S->Loose=-1;S->BlackAt=0;
        Marked.Reset();bIntel=false;
        for(auto* Item:{Bomb.Get(),Decoy.Get(),Trophies[0].Get(),Trophies[1].Get()})if(Item){
            Item->Carrier=nullptr;Item->bPlanted=false;Item->At=FVector(0,0,-2000);Item->ForceNetUpdate();
        }
        for(auto& G:Guns)if(G)G->Keeper=nullptr;
        for(auto& Group:Boarding)Group.Reset();
    }
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* PS=It->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0)continue;
        PS->TowerClaim={};PS->Transfer={};PS->Transfer.Sequence=S->TowerRound;
        PS->Transfer.Outcome=bFinished||S->Round==ContractMatch::MaxRounds/2?EOperatorExit::Reset:
            Run&&It->IsAlive()?EOperatorExit::Active:EOperatorExit::Killed;
        if(Run&&It->IsAlive()){
            It->bFrozen=false;It->bQuick=It->bLight=false;It->bHauling=false;It->bUnarmed=false;It->ForceNetUpdate();
        }
        PS->ForceNetUpdate();TraceExit(TEXT("decision"),*It,PS);
    }
    return Run;
}

void AOperatorMatch::LiftAction(AOperatorCharacter* C,int32 Sequence,int32 Pad){
    if(!Extracting())return;
    ResolveSeals();
    auto* S=State();
    if(!Extracting()||Sequence!=S->TowerRound||!Passenger(C)||C->NadeAim>=0)return;
    const double Now=S->GetServerWorldTimeSeconds();
    if(Pad==INDEX_NONE){
        for(const auto& L:S->Lifts)if(AtLift(C,L))return; // Match E priority on clients.
        if(C->Gun->IsReloading())return;
        if(auto* G=GunFor(C))Use(C,EOperatorUse::TakeGun,G,Now);
        return;
    }
    if(!S->Lifts.IsValidIndex(Pad))return;
    auto& L=S->Lifts[Pad];
    const bool Inside=AtLift(C,L);
    if(!OperatorTower::Call(S->TowerRound,Sequence,Pad,Passenger(C),Inside,L.SealAt,Now,S->ExtractEnds,L.LastSealAt)){
        if(C->IsPlayerControlled()&&!L.SealAt)C->GetPlayerState<AOperatorPlayer>()->ClientNote(
            !Inside?TEXT("Stand inside the lift."):
            Now+OperatorTower::Boarding>S->ExtractEnds?TEXT("Too late to call. Find a boarding lift."):
            TEXT("Lift resetting. Wait for the doors."));
        return;
    }
    L.SealAt=Now+OperatorTower::Boarding;++L.Cycle;
    NextTowerEvent=FMath::Min(NextTowerEvent,L.SealAt);
    auto& Group=Boarding[Pad];Group.Reset();SampledAt[Pad]=Now;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)
        if(Passenger(*It)&&AtLift(*It,L))Group.Add(*It);
    S->ForceNetUpdate();
}

void AOperatorMatch::SavePassenger(AOperatorCharacter* C,AOperatorPlayer* PS,int32 Pad){
    if(!PS->TowerClaim.Issue(State()->TowerRound,PS->Team))return;
    auto& R=PS->Transfer;
    R.Outcome=EOperatorExit::Saved;R.Lift=int8(Pad);
    R.Primary=C->Gun->Held(0);R.Secondary=C->Gun->Held(1);
    R.Armor=C->Armor;R.bHelmet=C->bHelmet;R.bKit=C->bKit;
    for(int32 I=0;I<4;++I)R.Utility[I]=C->Nades[I];
    C->bFrozen=true;C->bTransferred=true;C->OnRep_Transferred();
    PS->ForceNetUpdate();C->ForceNetUpdate();
    TraceExit(TEXT("seal"),C,PS);
}

bool AOperatorMatch::RestoreTransfer(AOperatorCharacter* C,AOperatorPlayer* PS,bool bFresh){
    if(C->bTransferred){C->bTransferred=false;C->OnRep_Transferred();}
    const auto& R=PS->Transfer;
    if(!PS->TowerClaim.Consume(State()->TowerRound,PS->Team,bFresh)||
       R.Sequence!=State()->TowerRound-1||R.Outcome!=EOperatorExit::Saved)return false;
    PS->Own[0]=R.Primary;PS->Own[1]=R.Secondary;
    C->Armor=R.Armor;C->bHelmet=R.bHelmet;C->bKit=R.bKit;
    for(int32 I=0;I<4;++I)PS->Nade[I]=R.Utility[I];
    return true;
}

void AOperatorMatch::ResolveSeals(){
    auto* S=State();
    if(!Extracting())return;
    const double Now=S->GetServerWorldTimeSeconds();
    if(Now<=NextTowerEvent)return;
    NextTowerEvent=S->ExtractEnds;
    // Process scheduled closes before timeout, including a hitch across both.
    for(int32 I=0;I<S->Lifts.Num();++I){
        auto& L=S->Lifts[I];if(!L.SealAt)continue;
        if(!OperatorTower::Due(L.SealAt,Now,S->ExtractEnds)){
            NextTowerEvent=FMath::Min(NextTowerEvent,L.SealAt);continue;
        }
        for(const auto& Entry:Boarding[I]){
            auto* C=Entry.Get();
            if(OperatorTower::Board(true,Passenger(C),SampledAt[I],L.SealAt,Now,S->ExtractEnds))
                SavePassenger(C,C->GetPlayerState<AOperatorPlayer>(),I);
        }
        Boarding[I].Reset();L.LastSealAt=L.SealAt;L.SealAt=0;S->ForceNetUpdate();
    }
    if(Now>S->ExtractEnds)FinishExtraction();
}

void AOperatorMatch::TickExtraction(){
    auto* S=State();
    const double Now=S->GetServerWorldTimeSeconds();
    ResolveSeals();if(!Extracting())return;
    if(!Kits.IsEmpty()&&Now>=NextTick){NextTick=float(Now)+.1f;TickKits();}
    for(int32 I=0;I<S->Lifts.Num();++I){
        const auto& L=S->Lifts[I];if(!L.SealAt)continue;
        auto& Group=Boarding[I];Group.Reset();SampledAt[I]=Now;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)
            if(Passenger(*It)&&AtLift(*It,L))Group.Add(*It);
    }
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(Passenger(*It))return;
    FinishExtraction();
}

void AOperatorMatch::FinishExtraction(){
    auto* S=State();
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* PS=It->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0)continue;
        if(PS->Transfer.Outcome==EOperatorExit::Active)PS->Transfer.Outcome=EOperatorExit::Stranded;
        It->bFrozen=true;It->Gun->Halt();It->ForceNetUpdate();PS->ForceNetUpdate();
        TraceExit(TEXT("transfer"),*It,PS);
    }
    for(auto& Pad:S->Lifts)Pad.SealAt=0;
    for(auto& Group:Boarding)Group.Reset();
    if(bEconomy)EconomyEnd(false);
    SetPhase(EOperatorPhase::Over,1.5f);
}
