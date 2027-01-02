// Rows for economy studies, off unless the server runs with -OperatorEconomy. Teams, seats and gear, never names.
// Nothing here changes the match or draws a random number. Tools/economy_rows.py checks that the money adds up and reports.
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorMatch.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

namespace OC=OperatorContracts;

FString AOperatorMatch::GearOf(const AOperatorPlayer* Who) const{
    const auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;if(!C)return TEXT("main=- side=- armour=0 helmet=0 kit=0 nades=0-0-0-0");
    auto Name=[](uint8 I){return I<OperatorArmory::Guns?OperatorArmory::NameOf(I):FString(TEXT("-"));};
    return FString::Printf(TEXT("main=%s side=%s armour=%d helmet=%d kit=%d nades=%d-%d-%d-%d"),*Name(Who->Own[0]),*Name(Who->Own[1]),FMath::RoundToInt(float(C->Armor)),int32(C->bHelmet),int32(C->bKit),C->Nades[0],C->Nades[1],C->Nades[2],C->Nades[3]);
}
template<class F> static void Seats(const AGameStateBase* S,F Do){
    for(APlayerState* P:S->PlayerArray)if(const auto* O=Cast<AOperatorPlayer>(P);O&&O->Team>=0)if(const auto* C=Cast<AOperatorCharacter>(O->GetPawn()))Do(*O,*C);
}
void AOperatorMatch::EconomyStart(){
    const auto* S=State();Economy=FEconomy();
    for(int32 T=0;T<2;++T){Economy.Start[T]=Bank[T];UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_START round=%d team=%d attack=%d bank=%d streak=%d"),S->Round,T,int32(T==S->Attack),Bank[T],Losses[T]);}
    Seats(S,[&](const AOperatorPlayer& P,const AOperatorCharacter& C){UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_CARRY round=%d team=%d seat=%d %s"),S->Round,P.Team,C.Seat%5,*GearOf(&P));});
}
void AOperatorMatch::EconomyOpen(){for(int32 T=0;T<2;++T){Economy.Open[T]=Bank[T];for(int32 I=0;I<Size;++I)Economy.Purse[T][I]=Purse[T][I];}}
void AOperatorMatch::EconomySpend(int32 Team,int32 Seat,uint8 Item,int32 Cost){
    Economy.Spent[Team][Seat][Item<OperatorArmory::Guns?0:Item<OperatorArmory::Flash?1:2]+=Cost;   // Guns, armour, then grenades and kits.
}
void AOperatorMatch::EconomyClose() const{
    const auto* S=State();
    for(int32 T=0;T<2;++T)UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_SHOP round=%d team=%d open=%d close=%d services=%d org=%d deal=%d perk=%d share=%d held=%d"),S->Round,T,Economy.Open[T],Bank[T],ServicesBought[T],
        Orgs[T].What==OC::None?0:OC::Org(Orgs[T].What).Price[Orgs[T].Kit],Deal[T],Deal[T]==1?OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)])).Perk.Price:0,ShopShare[T],Economy.Held[T]);
    Seats(S,[&](const AOperatorPlayer& P,const AOperatorCharacter& C){
        const int32 T=P.Team,I=C.Seat%5;const auto& Spent=Economy.Spent[T][I];
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_SEAT round=%d team=%d seat=%d bot=%d open=%d left=%d gun=%d plate=%d utility=%d %s"),S->Round,T,I,int32(!C.IsPlayerControlled()),Economy.Purse[T][I],Purse[T][I],Spent[0],Spent[1],Spent[2],*GearOf(&P));
    });
}
void AOperatorMatch::EconomyTick(){
    const auto* S=State();if(S->Phase!=EOperatorPhase::Live||Economy.FirstSite>=0)return;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==S->Attack)
        for(const FVector& At:Sites)if(FVector::Dist2D(It->GetActorLocation(),At)<OnSite){Economy.FirstSite=LiveFor();return;}
}
void AOperatorMatch::EconomyEnd(bool bOver) const{
    const auto* S=State();const bool Carries=!bOver&&S->Round!=ContractMatch::MaxRounds/2;   // Gear and money start again at halftime.
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_TIMES round=%d length=%.2f contact=%.2f down0=%.2f down1=%.2f site=%.2f attack=%d"),S->Round,Extracting()?Lengths.Last():LiveFor(),FirstContact,Economy.FirstDown[0],Economy.FirstDown[1],Economy.FirstSite,S->Attack);
    Seats(S,[&](const AOperatorPlayer& P,const AOperatorCharacter& C){if(Extracting()?P.Transfer.Outcome==EOperatorExit::Saved:C.IsAlive())UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_KEEP round=%d team=%d seat=%d carries=%d %s"),S->Round,P.Team,C.Seat%5,int32(Carries),*GearOf(&P));});
    for(int32 T=0;T<2;++T)UE_LOG(LogTemp,Display,TEXT("OPERATOR_ECO_END round=%d team=%d won=%d clause=%s done=%d income=%d pay=%d capped=%d owed=%d bank=%d carries=%d"),S->Round,T,int32(T==S->Winner),
        *FString(Clause(T).Name).Replace(TEXT(" "),TEXT("_")),int32(Bets[T].State==2),Economy.Clause[T],Economy.Pay[T],FMath::Max(0,Economy.Before[T]+Economy.Pay[T]-40000),Economy.Owed[T],Bank[T],int32(Carries));
}
