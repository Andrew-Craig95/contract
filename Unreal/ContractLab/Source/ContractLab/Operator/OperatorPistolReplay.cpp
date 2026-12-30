// Bot-only capture and replay. Rebuild fresh pawns in each process, then
// import the round boundary before any round-two planning or shopping.
#include "OperatorMatch.h"
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorPistolOpening.h"
#include "Engine/World.h"

void AOperatorMatch::PistolRandom(int32 PhaseId) const{
    if(PistolOpening.IsEmpty())return;
    // Separate the two shops and the next live round from policy-dependent
    // draws, including the variable number of weighted force purchases.
    const int32 StreamSeed=PistolSeed*100+State()->Round*10+PhaseId;
    FMath::RandInit(StreamSeed);
    FMath::SRandInit(StreamSeed);
}

bool AOperatorMatch::PistolBoundary(){
    static_assert(OperatorArmory::Mac10==5&&OperatorArmory::Guns==15&&OperatorArmory::None==255);
    auto* S=State();
    OperatorPistol::Opening Frame;
    const bool Load=!PistolOpening.IsEmpty();
    if(Load){
        if(!Frame.Decode(TCHAR_TO_UTF8(*PistolOpening),PistolSeed,Level))return false;
        S->Orange=Frame.mark&1;S->Blue=1-S->Orange;
        S->History.Add(uint8(Frame.mark));
    }else{
        if(S->History.Num()!=1)return false;
        Frame.mark=S->History[0];Frame.seed=PistolSeed;Frame.level=Level;
    }
    for(int32 T=0;T<2;++T){
        auto& SideData=Frame.teams[T];
        if(Load){
            Bank[T]=SideData.cash;
            Losses[T]=(Frame.mark&1)==T?0:1;S->LossRow[T]=uint8(Losses[T]);
            Job[T]=uint8(SideData.job);
            Rested[T][OperatorContracts::Person(Job[T])]=2;
            for(int32 I=0;I<4;++I)Offer[T][I]=uint8(SideData.offers[I]);
            for(int32 I=0;I<2;++I)Bets[T].Offer[I]=uint8(SideData.clauses[I]);
        }else{
            SideData.cash=Bank[T];SideData.job=Job[T];
            for(int32 I=0;I<4;++I)SideData.offers[I]=Offer[T][I];
            for(int32 I=0;I<2;++I)SideData.clauses[I]=Bets[T].Offer[I];
        }
    }
    bool SeenSeat[2][5]={};
    if(Bots.Num()!=10)return false;
    for(auto& Bot:Bots){
        auto* PS=Bot?Bot->GetPlayerState<AOperatorPlayer>():nullptr;
        auto* C=Bot?Cast<AOperatorCharacter>(Bot->GetPawn()):nullptr;
        if(!PS||!C||PS->Team<0||PS->Team>1||C->Seat>=5||SeenSeat[PS->Team][C->Seat])return false;
        SeenSeat[PS->Team][C->Seat]=true;
        auto& Gear=Frame.teams[PS->Team].seats[C->Seat];
        if(Load){
            PS->Own[0]=uint8(Gear.primary);PS->Own[1]=uint8(Gear.pistol);
            C->Armor=uint8(Gear.armour);C->bHelmet=Gear.helmet!=0;C->bKit=Gear.kit!=0;
            for(int32 I=0;I<4;++I)PS->Nade[I]=uint8(Gear.nades[I]);
            Equip(PS,C);
            const FVector Pos=C->GetActorLocation();
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_REPLAY_SPAWN team=%d seat=%d x=%.2f y=%.2f z=%.2f yaw=%.2f"),
                PS->Team,C->Seat,Pos.X,Pos.Y,Pos.Z,Bot->GetControlRotation().Yaw);
        }else{
            Gear.primary=PS->Own[0];Gear.pistol=PS->Own[1];
            Gear.armour=C->Armor;Gear.helmet=C->bHelmet;Gear.kit=C->bKit;
            for(int32 I=0;I<4;++I)Gear.nades[I]=PS->Nade[I];
        }
    }
    const auto Encoded=Frame.Encode();
    OperatorPistol::Opening Verify;
    if(!Verify.Decode(Encoded,PistolSeed,Level))return false;
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_PISTOL_BOUNDARY map=%s seed=%d level=%d loaded=%d state=%s"),
        *GetWorld()->GetMapName(),PistolSeed,Level,int32(Load),UTF8_TO_TCHAR(Encoded.c_str()));
    return true;
}
