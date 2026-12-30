#include "OperatorDoubleCross.h"
#include "OperatorMatch.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorItem.h"

// Called after TickHands removes interrupted actions. Publishing a deadline
// gives both teams the same countdown without streaming the defender's pose.
void AOperatorMatch::UpdateRelay(){
    auto* S=State();
    double First=0;
    for(const auto& H:Hands){
        if(H.Value.What!=EOperatorUse::RemoteDefuse||H.Value.Target.Get()!=Bomb.Get()||
           !H.Key.IsValid()||!H.Key->IsAlive()||!H.Key->Controller||H.Key->Team!=1-S->Attack)continue;
        First=OperatorDoubleCross::Earliest(First,H.Value.Since,S->FuseEnds);
    }
    if(First==S->RelayEnds)return;
    S->RelayEnds=First;
    S->ForceNetUpdate();
    if(SimRounds>0)UE_LOG(LogTemp,Display,TEXT("OPERATOR_RELAY site=%d active=%d at=%.2f"),
        int32(S->RelaySite),int32(First>0),LiveFor());
}

// Give a defender already on the far side a choice. Keep a direct defuser
// available whenever there is a second bot. Do not send help to a hidden player.
const AOperatorCharacter* AOperatorMatch::RelayBot() const{
    const auto* S=State();
    if(S->RelaySite<0||!Bomb->bPlanted)return nullptr;
    for(const auto& H:Hands)if(H.Value.What==EOperatorUse::RemoteDefuse&&H.Key.IsValid()&&H.Key->IsAlive())
        return H.Key.Get();
    const double Left=S->FuseEnds-S->GetServerWorldTimeSeconds();
    const auto Centre=Site(S->RelaySite);
    const AOperatorCharacter* Best=nullptr;
    double BestDistance=0;
    for(const auto& Bot:Bots)if(Bot){
        auto* Candidate=Cast<AOperatorCharacter>(Bot->GetPawn());
        if(!Candidate||!Candidate->IsAlive()||Candidate->Team!=1-S->Attack)continue;
        const auto* Active=Hands.Find(Candidate);
        if(Active&&Active->What==EOperatorUse::Defuse)continue;
        const FVector Here=Feet(Candidate);
        const double D=FVector::Dist2D(Here,Centre);
        // Allow for corners on the approach. Kits speed up only the direct route.
        if(Left<=OperatorDoubleCross::Shutdown+FMath::Max(0.,D-Radius(S->RelaySite))/350.)continue;
        if(D+(Candidate->bKit?2200.:1400.)>=FVector::Dist2D(Here,Bomb->At))continue;
        if(!Best||D<BestDistance){Best=Candidate;BestDistance=D;}
    }
    return Best;
}
