// What contract people bring along, the fuse boxes, and everything teammates and contract people say.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGrenade.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorSentry.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace OC=OperatorContracts;

// --- Gifts -----------------------------------------------------------------------------
void AOperatorMatch::GiveGifts(){
    auto* S=State();if(Turret)Turret->Destroy();Turret=nullptr;
    bTrap[0]=bTrap[1]=HasGift(1,OC::SmokeTrap);SpotAt=OC::SpotEvery*.7f;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* C=*It;auto* PS=C->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0||!C->IsAlive())continue;
        auto Nades=[&](int32 A,int32 B){for(const int32 K:{A,B}){PS->Nade[K]=uint8(FMath::Min<int32>(PS->Nade[K]+1,OperatorArmory::Nade(K).Most));C->Nades[K]=PS->Nade[K];}};
        if(!SideOf(C->Team)){
            using G=AOperatorGrenade;
            if(HasGift(0,OC::QuickFeet))C->bQuick=true;
            if(HasGift(0,OC::Fireworks))Nades(G::Frag,G::Fire);
            if(HasGift(0,OC::OpenDoors))Nades(G::Smoke,G::Flash);
            if(HasGift(0,OC::SuitedUp)&&Vip.Get()==C){C->Armor=100;C->bHelmet=true;if(!C->bKit){C->bKit=true;PS->bKitNew=false;}}
        }else if(HasGift(1,OC::Plated)){C->Armor=100;C->bHelmet=true;}
        C->ForceNetUpdate();
    }
    if(!HasGift(1,OC::Sentry))return;
    // On the strong site, where it can see the ring. Failing that, wherever the first defender would stand.
    const int32 I=OC::GoalIndex(Job[1],0);const auto& All=Layout(I).Posts;const FVector Ring=Site(I)+FVector(0,0,90);FVector At=Grid.Snap(OC::Place(I,Sites[I],All[0].X,All[0].Y,All[0].Z));float Yaw=180;
    for(const auto& P:All){
        const FVector Q=Grid.Snap(OC::Place(I,Sites[I],P.X,P.Y,P.Z));
        if(!GetWorld()->LineTraceTestByObjectType(Q+FVector(0,0,112),Ring,FCollisionObjectQueryParams(ECC_WorldStatic))){At=Q;Yaw=OC::Flipped(I,Sites[I])?-P.Yaw:P.Yaw;break;}
    }
    Turret=GetWorld()->SpawnActor<AOperatorSentry>(At,FRotator(0,Yaw,0));if(Turret)Turret->Team=int8(1-S->Attack);
}
void AOperatorMatch::OnSentryDown(const AOperatorCharacter* By){
    const auto* PS=By?By->GetPlayerState():nullptr;Tell(State()->Attack,PS?PS->GetPlayerName()+TEXT(" destroyed the sentry gun"):FString(TEXT("Sentry gun destroyed")));Tell(1-State()->Attack,TEXT("The sentry gun is down"));
}

// --- Fuse boxes ------------------------------------------------------------------------
bool AOperatorMatch::PlaceBoxes(){
    for(int32 I=0;I<2;++I){
        Fell[I]=0;bPatched[I]=false;SeekAt=0;Sighted.Reset();LostAt[I]=-99;const float First=FMath::FRandRange(0.f,360.f);TArray<FVector> Used;
        for(int32 N=0;N<OC::Boxes;++N){
            auto& B=Boxes[I*OC::Boxes+N];if(!B)B=GetWorld()->SpawnActor<AOperatorItem>();
            // Spread round the site, against whatever is there.
            FVector At=Site(I);bool Found=false;
            for(int32 Try=0;Try<40&&!Found;++Try){
                const float A=First+N*120+(Try%8-3.5f)*13,R=560-Try/8*70;const FVector P=Sites[I]+FRotator(0,A,0).Vector()*R;
                if(!Grid.Free(P)||Used.ContainsByPredicate([&](const FVector& U){return FVector::Dist2D(U,P)<260;}))continue;
                At=Grid.Snap(P);Found=true;
            }
            // The random sector may be enclosed. Sample the entire site instead
            // of stacking devices at an unchecked centre point.
            for(int32 Ring=6;Ring>=2&&!Found;--Ring)for(int32 K=0;K<36&&!Found;++K){
                const FVector P=Sites[I]+FRotator(0,10*K,0).Vector()*(Ring*100);
                if(!Grid.Free(P)||Used.ContainsByPredicate([&](const FVector& U){return FVector::Dist2D(U,P)<260;}))continue;
                At=Grid.Snap(P);Found=true;
            }
            if(!Found||!B)return false;
            Used.Add(At);B->bOpen=true;B->Facing=FMath::RadiansToDegrees(FMath::Atan2(Sites[I].Y-At.Y,Sites[I].X-At.X));B->Place(AOperatorItem::FuseBox,uint8(I),At);B->ForceNetUpdate();
        }
    }
    return true;
}
int32 AOperatorMatch::CutAt(int32 I) const{int32 N=0;for(int32 K=0;K<OC::Boxes;++K)N+=Boxes[I*OC::Boxes+K]&&!Boxes[I*OC::Boxes+K]->bOpen;return N;}

// --- Talking ---------------------------------------------------------------------------
void AOperatorPlayer::ClientRadio_Implementation(const FString& Who,const FString& Text,bool bBoss){
    Radio.Add({Who,Text,GetWorld()->GetTimeSeconds(),bBoss});while(Radio.Num()>4)Radio.RemoveAt(0);
}
void AOperatorMatch::Say(int32 Team,const FString& Who,const FString& Text,bool bBoss) const{EachPlayer([&](AOperatorPlayer& P){if(P.Team==Team)P.ClientRadio(Who,Text,bBoss);});}
void AOperatorMatch::BossSays(int32 Team,const TCHAR* Text) const{const int32 Side=SideOf(Team);Say(Team,OC::Broker(Side,OC::Person(Job[Side])).Name,Text,true);}
FString AOperatorMatch::PlaceName(const FVector& At) const{
    for(int32 I=0;I<2;++I)if(FVector::Dist2D(At,Sites[I])<950)return I?TEXT("B"):TEXT("A");
    // Mid is the ground from where goods are handed over there, most of the way to a point between the sites.
    const FVector Far=FMath::Lerp(Exits[1],(Sites[0]+Sites[1])/2,.7f),Flat(At.X,At.Y,0);if(FMath::PointDistToSegment(Flat,Exits[1]*FVector(1,1,0),Far*FVector(1,1,0))<900)return TEXT("mid");
    const float Out=FVector::Dist2D(At,Starts[0][0].GetLocation()),In=FVector::Dist2D(At,Starts[1][0].GetLocation());
    if(FMath::Min(Out,In)<1100)return Out<In?TEXT("the attackers' start"):TEXT("the defenders' start");
    return FVector::Dist2D(At,Sites[0])<FVector::Dist2D(At,Sites[1])?TEXT("the way to A"):TEXT("the way to B");
}
void AOperatorMatch::Report(AOperatorCharacter* Seen){
    if(!Seen||Seen->Team!=State()->Attack)return;
    for(int32 I=0;I<2;++I)if(FVector::Dist2D(Seen->GetActorLocation(),Sites[I])<1900)Sighted.Add(Seen,{I,GetWorld()->GetTimeSeconds()});
}
bool AOperatorMatch::Pressed(int32 I) const{
    // On the big maps two seen there is enough: waiting for a third gets the others there too late. A lost defender keeps the report fresh for longer.
    const float Now=GetWorld()->GetTimeSeconds(),Fresh=Now-LostAt[I]<5?8.f:5.f;int32 N=0;
    for(const auto& P:Sighted)N+=P.Key.IsValid()&&P.Key->IsAlive()&&P.Value.Key==I&&Now-P.Value.Value<Fresh;
    return N>=(FarApart()?2:3);
}
void AOperatorMatch::Warn(const AOperatorCharacter* Who,uint8 Kind,const FVector& Aim,bool bShort){
    const auto* PS=Who->GetPlayerState<AOperatorPlayer>();const float Now=GetWorld()->GetTimeSeconds();if(!PS||PS->Team<0||State()->Phase!=EOperatorPhase::Live||Now<WarnAt[PS->Team])return;
    WarnAt[PS->Team]=Now+.7f;FVector P,V;bool Ground=false,Hit=false;AOperatorGrenade::Launch(Who,Aim,P,V,bShort);
    for(int32 I=0;I<130&&!Ground;++I)AOperatorGrenade::Step(GetWorld(),P,V,Ground,Hit);
    static const TCHAR* Names[]={TEXT("Flash"),TEXT("Smoke"),TEXT("Frag"),TEXT("Fire")};const FString Place=PlaceName(P);
    Say(PS->Team,PS->GetPlayerName(),FString::Printf(TEXT("%s %s %s"),Names[Kind&3],Place.StartsWith(TEXT("the way"))?TEXT("on"):TEXT("at"),*Place));
}
void AOperatorMatch::Callout(const AOperatorBot* Bot,const FVector& Where){
    const auto* PS=Bot->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0||State()->Phase!=EOperatorPhase::Live)return;
    const int32 T=PS->Team;const float Now=GetWorld()->GetTimeSeconds();const FString Place=PlaceName(Where);
    if(Now<CallAt[T]||(Place==LastPlace[T]&&Now<SamePlace[T]))return;
    CallAt[T]=Now+3;SamePlace[T]=Now+9;LastPlace[T]=Place;
    static const TCHAR* Lines[]={TEXT("Contact, %s"),TEXT("One at %s"),TEXT("I see one, %s"),TEXT("Enemy, %s"),TEXT("They're at %s")};
    FString Line=Lines[FMath::RandRange(0,4)];Say(T,PS->GetPlayerName(),Line.Replace(TEXT("%s"),*Place));
}
