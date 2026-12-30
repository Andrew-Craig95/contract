#include "OperatorFalseFlag.h"
#include "OperatorMatch.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorItem.h"
#include "Engine/World.h"

double AOperatorMatch::RealFuse() const{
    return Decoy?Signals.Fuse():State()->FuseEnds;
}

void AOperatorMatch::PublishSignals(){
    auto* S=State();
    for(int32 I=0;I<2;++I)S->SignalUntil[I]=Signals.Until[I];
    S->bDecoyGone=Signals.Spent;
    S->ForceNetUpdate();
}

/** For simulations and checks: which device it was. Server only, and left out of shipping builds. */
void AOperatorMatch::DeviceLog(const TCHAR* What,const AOperatorItem* Device) const{
#if !UE_BUILD_SHIPPING
    if(!Decoy||(Device!=Decoy.Get()&&Device!=Bomb.Get()))return;
    int32 Count[2];Alive(Count);
    UE_LOG(LogTemp,Verbose,TEXT("OPERATOR_DEVICE %s %s at=%.1f site=%d attackers=%d defenders=%d"),What,Device==Decoy.Get()?TEXT("fake"):TEXT("real"),
        LiveFor(),Device->bPlanted?int32(Device->Site):-1,Count[State()->Attack],Count[1-State()->Attack]);
#endif
}

void AOperatorMatch::AssignDevices(TArray<AOperatorCharacter*> Team){
    // Never let spawn order, actor names or who is human encode the answer.
    if(FMath::RandBool())Swap(Bomb,Decoy);
    auto Draw=[&]()->AOperatorCharacter*{
        if(Team.IsEmpty())return nullptr;
        const int32 Pick=FMath::RandRange(0,Team.Num()-1);
        auto* Carrier=Team[Pick];
        Team.RemoveAtSwap(Pick);
        return Carrier;
    };
    // Prefer people for the two interesting roles when possible.
    TArray<AOperatorCharacter*> People;
    for(auto* C:Team)if(C->IsPlayerControlled())People.Add(C);
    if(People.Num()>=2)Team=MoveTemp(People);
    else if(People.Num()==1&&Team.Num()>1){
        Team.Remove(People[0]);
        auto* Partner=Draw();
        Team={People[0],Partner};
    }
    Bomb->Carrier=Draw();
    Decoy->Carrier=Draw();
    for(auto* Device:{Bomb.Get(),Decoy.Get()})Device->ForceNetUpdate();
    EachPlayer([&](AOperatorPlayer& P){
        P.Plan.DecoyDevice=P.Team==State()->Attack?Decoy.Get():nullptr;
        P.ForceNetUpdate();
    });
}

void AOperatorMatch::ClearDecoy(){
    const int32 SiteIndex=Signals.Fake;
    if(SiteIndex<0)return;
    DeviceLog(State()->GetServerWorldTimeSeconds()<Signals.Until[SiteIndex]?TEXT("cleared"):TEXT("expired"),Decoy.Get());
    Signals.ClearDecoy();
    Decoy->bPlanted=false;
    Decoy->At=FVector(0,0,-2000);
    Decoy->ForceNetUpdate();
    PublishSignals();
    const FString Message=FString::Printf(TEXT("Decoy cleared at %s. %s"),SiteIndex?TEXT("B"):TEXT("A"),
        Signals.Real>=0?TEXT("The other device is real."):TEXT("The real bomb is still in play."));
    Tell(0,Message);Tell(1,Message);
}

bool AOperatorMatch::DeviceErrand(const AOperatorCharacter* C,FVector& Where,bool& bUse) const{
    const auto* S=State();
    const FVector Me=Feet(C);
    if(C->Team==S->Attack){
        // Recover the real bomb even if the last attacker is carrying the fake.
        const bool RealDown=!Bomb->Carrier&&!Bomb->bPlanted;
        const bool FakeDown=!Decoy->Carrier&&!Decoy->bPlanted&&!Signals.Spent;
        if(RealDown||(FakeDown&&!Bomb->bPlanted&&Bomb->Carrier!=C)){
            const FVector Place=(RealDown?Bomb.Get():Decoy.Get())->Where();
            bool Closest=true;
            for(const auto& Bot:Bots)if(Bot)if(const auto* Other=Cast<AOperatorCharacter>(Bot->GetPawn());
                Other&&Other!=C&&Other->IsAlive()&&C->IsFriend(Other)&&(RealDown||Other!=Bomb->Carrier.Get())&&
                FVector::DistSquared(Feet(Other),Place)<FVector::DistSquared(Me,Place))Closest=false;
            if(Closest){Where=Grid.Snap(Place);return true;}
        }
        const bool Fake=Decoy->Carrier==C;
        if(!Fake&&Bomb->Carrier!=C)return false;
        // The decoy sets off while the others still gather. Arriving with them, or after, it would draw nobody away.
        if(!Going()&&!(Fake&&Gathering())&&Signals.Real<0&&Signals.Fake<0)return false;
        const int32 OtherSite=Fake?Signals.Real:Signals.Fake;
        const int32 AimSite=OtherSite>=0?1-OtherSite:Fake?1-Target:Target;
        bUse=FVector::Dist2D(Me,Site(AimSite))<Radius(AimSite)&&CanUse(C)==EOperatorUse::PlantBomb;
        Where=bUse?Me:Grid.Snap(Site(AimSite)+(Me-Site(AimSite)).GetSafeNormal2D()*Radius(AimSite)*.6f);
        return true;
    }

    // Defender choices use only the visible devices and their public deadlines.
    // Reserve one bot per alarm, earliest first. A lone bot tries the first one.
    const int32 First=OperatorFalseFlag::FirstAlarm(S->SignalUntil[0],S->SignalUntil[1]);
    if(First<0)return false;
    const AOperatorCharacter* Reserved=nullptr;
    for(const int32 I:{First,1-First}){
        if(!S->SignalUntil[I])continue;
        const AOperatorItem* Device=Bomb->bPlanted&&Bomb->Site==I?Bomb.Get():Decoy.Get();
        const FVector Place=Device->Where();
        const AOperatorCharacter* Best=nullptr;
        double Least=0;
        for(const auto& Bot:Bots)if(Bot){
            const auto* Other=Cast<AOperatorCharacter>(Bot->GetPawn());
            if(!Other||Other==Reserved||!Other->IsAlive()||!C->IsFriend(Other))continue;
            const double Cost=FVector::Dist(Feet(Other),Place)-(Other->bKit?2000:0);
            if(!Best||Cost<Least){Best=Other;Least=Cost;}
        }
        if(Best==C){
            bUse=CanUse(C)==EOperatorUse::Defuse;
            Where=bUse?Me:Grid.Snap(Place+(Me-Place).GetSafeNormal2D()*85);
            return true;
        }
        Reserved=Best;
    }
    return false;
}
