#include "OperatorRetreat.h"
#include "OperatorMatch.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorItem.h"
#include "Engine/World.h"

namespace {
// Pick once, using navigation distance rather than a straight line through a
// wall. A bot already outside stays out. No opponent information or RNG.
FVector ExitFromBlast(const FOperatorGrid& Grid,const FVector& Here,const FVector& Device,int32 Seat){
    const double Initial=FVector::Dist2D(Here,Device);
    if(Initial>=OperatorContracts::BlastRadius)return Here;
    FVector Best=Here;
    double Shortest=1.e30;
    TArray<FVector> Path;
    const double Yaw=(Here-Device).Rotation().Yaw;
    for(int32 I=0;I<12;++I){
        const FVector Out=FRotator(0,Yaw+30*I,0).Vector();
        const FVector End=Grid.Snap(Device+Out*(OperatorContracts::BlastRadius+160));
        if(FVector::Dist2D(End,Device)<OperatorContracts::BlastRadius+60||
           !Grid.Route(Here,End,uint32(Seat),Path))continue;
        double Length=0;
        FVector Previous=Here;
        for(const FVector& Corner:Path){Length+=FVector::Dist(Previous,Corner);Previous=Corner;}
        Length+=FVector::Dist(Previous,End);
        if(Length<Shortest){Shortest=Length;Best=End;}
    }
    return Best;
}
}

// Only for the standalone simulation. Share a defuse assignment on the
// defending team, never the enemy's position or progress with attackers.
const AOperatorCharacter* AOperatorMatch::HoldingDefuser() const{
    const auto* S=State();
    const AOperatorCharacter* Best=nullptr;
    double Earliest=S->FuseEnds;
    for(const auto& H:Hands){
        const auto* C=H.Key.Get();const auto& Work=H.Value;
        if(!C||!C->IsAlive()||C->Team!=1-S->Attack||!C->IsUsing()||
           Work.What!=EOperatorUse::Defuse||Work.Target.Get()!=Bomb.Get())continue;
        const double Finish=Work.Since+Work.Duration;
        if(!OperatorRetreat::KeepHold(Finish,S->FuseEnds))continue;
        if(Finish<Earliest||(Finish==Earliest&&Best&&C->Seat<Best->Seat)){Best=C;Earliest=Finish;}
    }
    return Best;
}

// A rear guard watches the device from outside the blast. Use only static
// geometry, friendly numbers and the known plant location. No enemy queries.
bool AOperatorMatch::ClaimPlantPost(const AOperatorCharacter* C,FVector& Where,float& Yaw){
    if(!bSimPosts||!C||!Bomb||!Bomb->bPlanted||C->Team!=State()->Attack)return false;
    int32 Living=0;
    for(const auto& B:Bots)if(B)if(const auto* Friend=Cast<AOperatorCharacter>(B->GetPawn());
        Friend&&Friend->Team==C->Team&&Friend->IsAlive())++Living;
    if(PlantPosts.Contains(C->Seat)||PlantPosts.Num()>=OperatorRetreat::GuardLimit(Living))return false;

    const FVector Device=Bomb->At,Here=Feet(C);
    const double StartAngle=(Here-Device).Rotation().Yaw;
    const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
    double Shortest=1601;
    FVector Best=Here;
    TArray<FVector> Path;
    for(int32 I=0;I<16;++I){
        const FVector Out=FRotator(0,StartAngle+22.5*I,0).Vector();
        const FVector Point=Grid.Snap(Device+Out*(OperatorContracts::BlastRadius+250));
        const double Range=FVector::Dist2D(Point,Device);
        double Alignment=-1;
        for(const auto& Taken:PlantPosts)
            Alignment=FMath::Max(Alignment,FVector::DotProduct((Taken.Value-Device).GetSafeNormal2D(),(Point-Device).GetSafeNormal2D()));
        const double Direct=FVector::Dist(Here,Point);
        if(Direct>=Shortest||!OperatorRetreat::Watchable(Range,OperatorContracts::BlastRadius,Alignment,Direct))continue;
        if(GetWorld()->LineTraceTestByObjectType(Point+FVector(0,0,155),Device+FVector(0,0,85),Walls)||
           !Grid.Route(Here,Point,uint32(C->Seat),Path))continue;
        double Walk=0;FVector Last=Here;
        for(const auto& P:Path){Walk+=FVector::Dist(Last,P);Last=P;}
        Walk+=FVector::Dist(Last,Point);
        if(Walk<Shortest&&OperatorRetreat::Watchable(Range,OperatorContracts::BlastRadius,Alignment,Walk)){
            Shortest=Walk;Best=Point;
        }
    }
    if(Shortest>1600)return false;
    PlantPosts.Add(C->Seat,Best);Where=Best;Yaw=float((Device-Best).Rotation().Yaw);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_RETREAT_POST round=%d seat=%d route=%d"),int32(State()->Round),int32(C->Seat%5),int32(Shortest));
    return true;
}

void AOperatorMatch::CheckRetreat(){
    const auto* S=State();
    if(bRetreatChecked||Job[0]!=OperatorRetreat::Job||Decoy||S->RelaySite>=0||!Bomb||!Bomb->bPlanted)return;
    const int32 AttackScore=S->Attack?S->Orange:S->Blue,DefenceScore=S->Attack?S->Blue:S->Orange;
    if(!OperatorRetreat::CanCarry(S->Round,SimRounds,AttackScore,DefenceScore))return;
    const double Now=S->GetServerWorldTimeSeconds(),Fuse=S->FuseEnds;
    // A ten-second bare defuse begun earlier can still finish in the last five.
    // Revisit if interrupted. Never pull the covering bots off a viable hold.
    bool Viable=false;
    for(const auto& H:Hands){
        const auto& Work=H.Value;
        if(Work.What==EOperatorUse::Defuse&&Work.Target.Get()==Bomb.Get()&&H.Key.IsValid()&&H.Key->IsAlive()
            &&OperatorRules::BeforeFuse(Work.Since+Work.Duration,Fuse)){Viable=true;break;}
    }
    if(!OperatorRetreat::TooLate(Now,Fuse,OperatorContracts::DefuseKit,Viable))return;
    bRetreatChecked=true;
    int32 Observations=0;
    for(const auto& B:Bots)if(B){
        const auto* C=Cast<AOperatorCharacter>(B->GetPawn());
        if(!C||!C->IsAlive()||C->Team!=1-S->Attack)continue;
        ++Observations;
        const FVector Here=Feet(C),Device=Bomb->At;
        const FVector To=ExitFromBlast(Grid,Here,Device,C->Seat);
        if(bSimRetreat)RetreatGoals.Add(C->Seat,To);
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_RETREAT round=%d team=%d seat=%d active=%d left=%.4f inside=%d exit=%d %s"),
            int32(S->Round),int32(C->Team),int32(C->Seat),int32(bSimRetreat),Fuse-Now,
            int32(FVector::Dist2D(Here,Device)<OperatorContracts::BlastRadius),
            int32(FVector::Dist2D(To,Device)>=OperatorContracts::BlastRadius),*GearOf(C->GetPlayerState<AOperatorPlayer>()));
    }
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_RETREAT_WINDOW round=%d defenders=%d"),int32(S->Round),Observations);
}
