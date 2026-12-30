// Opt-in bot simulation only. Reuse the normal server shop and its telemetry.
#include "OperatorMatch.h"
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorBuyPlan.h"
#include "OperatorCharacter.h"
#include "Engine/World.h"

int32 AOperatorMatch::BotReserve(int32 Team) const{
    return OperatorBuyPlan::Reserve(bReserveTrial,State()->Round,Losses[Team],LastTargetEach[Team]);
}

bool AOperatorMatch::AllowBotExpense(int32 Team,int32 Price,const TCHAR* Kind) const{
    if(!bReserveTrial||OperatorBuyPlan::CanPlan(Bank[Team],Price,BotReserve(Team)))return true;
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_RESERVE_SKIP round=%d team=%d kind=%s bank=%d price=%d"),
        State()->Round,Team,Kind,Bank[Team],Price);
    return false;
}

bool AOperatorMatch::TryBotBudget(int32 Team){
    namespace BP=OperatorBuyPlan;
    namespace Shop=OperatorArmory;
    const auto* S=State();
    if(!bBudgetTrial||SimRounds<=0||Size!=BP::Seats||!S)return false;
    BP::Input In;
    In.round=S->Round;In.rounds=SimRounds;
    In.us=Team?S->Orange:S->Blue;In.them=Team?S->Blue:S->Orange;
    In.bank=Bank[Team];In.losses=Losses[Team];In.previous=LastTargetEach[Team]>0;
    if(bReserveTrial){
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_RESERVE round=%d team=%d floor=%d"),In.round,Team,BotReserve(Team));
    }
    LastTargetEach[Team]=0;
    const int32 Side=SideOf(Team);
    if(Deal[Team]==2)In.debt=OperatorContracts::Broker(Side,OperatorContracts::Person(Job[Side])).Perk.IfLost();

    AOperatorPlayer* Players[BP::Seats]={};
    const uint8 Items[BP::Count]={Shop::P250,Shop::Smoke,Shop::Flash,Shop::Vest};
    for(const auto& Bot:Bots){
        if(!Bot)continue;
        auto* PS=Bot->GetPlayerState<AOperatorPlayer>();
        if(!PS||PS->Team!=Team)continue;
        auto* C=Cast<AOperatorCharacter>(Bot->GetPawn());
        if(!C||!C->IsAlive()||C->Seat>=BP::Seats||Players[C->Seat])return false;
        const int32 Slot=C->Seat;
        Players[Slot]=PS;
        auto& SeatPlan=In.player[Slot];
        SeatPlan.wallet=Purse[Team][Slot];
        const int32 PremiumPrice=PriceFor(C,Shop::Ak),BasicPrice=PriceFor(C,Shop::G36c);
        if(PremiumPrice<=0||BasicPrice<=0)return false;
        In.premium=PremiumPrice+Shop::VestPrice+Shop::HelmetPrice;
        In.basic=BasicPrice+Shop::VestPrice+Shop::HelmetPrice;
        const bool HasRifle=PS->Own[0]!=Shop::None&&PS->Own[0]>=Shop::G36c;
        SeatPlan.rifleKit=PriceFor(C,Shop::FullArmour)+(HasRifle?0:BasicPrice);
        if(PS->Own[0]==Shop::None&&PS->Own[1]==Shop::Free(Side==0)&&Banned[Team]!=Shop::P250)
            SeatPlan.cost[BP::Pistol]=PriceFor(C,Shop::P250);
        if(!PS->Nade[Shop::Smoke-Shop::Flash])SeatPlan.cost[BP::Smoke]=PriceFor(C,Shop::Smoke);
        if(!PS->Nade[0])SeatPlan.cost[BP::Flash]=PriceFor(C,Shop::Flash);
        if(!C->Armor)SeatPlan.cost[BP::Vest]=PriceFor(C,Shop::Vest);
    }
    for(const auto* Player:Players)if(!Player)return false;
    auto Plan=BP::Choose(In);
    if(!PistolTrial.IsEmpty()&&In.round==2&&In.losses==1){
        const BP::PistolPolicy Policy=PistolTrial==TEXT("force")?BP::PistolPolicy::Force:
            PistolTrial==TEXT("eco")?BP::PistolPolicy::Eco:BP::PistolPolicy::Reserve;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_PISTOL_TEST map=%s seed=%d level=%d policy=%s team=%d target=%d planned=%d job=%d setup=%d"),
            *GetWorld()->GetMapName(),PistolSeed,Level,*PistolTrial,Team,Plan.target,Plan.spent,int32(Job[0]),int32(Job[1]));
        Plan=BP::PistolResponse(In,Plan,Policy);
    }
    LastTargetEach[Team]=Plan.target;
    if(!Plan.Protected()){
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_BUDGET round=%d team=%d mode=%s bank=%d debt=%d"),
            In.round,Team,Plan.mode==BP::Mode::Full?TEXT("full"):TEXT("force"),In.bank,In.debt);
        return false; // original weighted shopping, without the old parity rule
    }
    if(bEconomy)Economy.Held[Team]=Size;
    int32 Refused=0;
    for(int32 I=0;I<BP::Seats;++I)for(int32 K=0;K<BP::Count;++K){
        if(Plan.take[I][K]&&!Purchase(Players[I],Items[K]))++Refused;
    }
    const int32 Next=OperatorRules::AfterLoss(Bank[Team],In.losses,In.debt,Size,false,false);
    UE_LOG(LogTemp,Display,TEXT("OPERATOR_BUDGET round=%d team=%d mode=%s bank=%d debt=%d limit=%d planned=%d spent=%d targetEach=%d nextEach=%d refused=%d"),
        In.round,Team,Plan.mode==BP::Mode::Light?TEXT("light"):TEXT("eco"),In.bank,In.debt,Plan.limit,
        Plan.spent,In.bank-Bank[Team],Plan.target,Next,Refused);
    return true; // no uncapped second shop, even if a purchase was refused
}
