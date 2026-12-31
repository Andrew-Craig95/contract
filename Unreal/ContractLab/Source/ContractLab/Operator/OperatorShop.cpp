// Buying: the rules on the server, how bots spend, and the screen both sides share.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorRules.h"
#include "OperatorShopRules.h"
#include "OperatorBuyGuide.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OperatorGrenade.h"
#include "OperatorPen.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace Shop=OperatorArmory;namespace OC=OperatorContracts;

// --- Rules -----------------------------------------------------------------------------
void AOperatorMatch::ClearRequest(int32 Team){
    Requests[Team]=FSpendRequest{};
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==Team){P.Plan.RequestId=0;P.Plan.RequestText.Reset();}});
}
bool AOperatorMatch::Authorize(AOperatorPlayer* Who,int32 Key,const FString& Label,int32 Cost){
    const int32 T=Who->Team;
    int32 People=0;EachPlayer([&](AOperatorPlayer& P){People+=P.Team==T;});
    if(People<2){ClearRequest(T);return true;}
    FString Quote=Label+FString::Printf(TEXT("   |   Bank $%d   |   Wallets after"),Bank[T]-Cost);
    for(int32 I=0;I<Size;++I){
        const int32 Cash=State()->bLocked?Purse[T][I]-OperatorRules::Share(Cost,Size,I):(Bank[T]-Cost)/Size;
        Quote+=FString::Printf(TEXT("  $%d"),Cash);
    }
    auto& R=Requests[T];
    if(Approving&&Approving==R.Id&&R.Key==Key&&R.Owner.IsValid()&&R.Owner.Get()!=Who&&R.Quote==Quote){
        ClearRequest(T);return true;
    }
    if(Approving){ClearRequest(T);Tell(T,TEXT("Wallets changed. Request again."));return false;}
    if(R.Id&&R.Owner.IsValid()&&R.Owner.Get()!=Who){Who->ClientNote(TEXT("A teammate already has a request open"));return false;}
    R.Expires=GetWorld()->GetTimeSeconds()+6;R.Owner=Who;R.Id=++NextRequest;R.Key=Key;R.Quote=Quote;
    EachPlayer([&](AOperatorPlayer& P){
        if(P.Team!=T)return;
        P.Plan.RequestId=R.Id;
        P.Plan.RequestText=Who->GetPlayerName().Left(14)+TEXT("   /   ")+Quote+(&P==Who?TEXT("    [Y] Cancel"):TEXT("    [Y] Approve"));
        P.ForceNetUpdate();
    });
    return false;
}
void AOperatorMatch::Respond(AOperatorPlayer* Who,int32 Id){
    if(!Who||Who->Team<0||Id<=0||State()->Phase!=EOperatorPhase::Ready)return;
    const int32 T=Who->Team;const auto& R=Requests[T];
    if(R.Id!=Id)return;
    if(GetWorld()->GetTimeSeconds()>=R.Expires||!R.Owner.IsValid()||R.Owner.Get()==Who){ClearRequest(T);return;}
    // Re-run the original transaction including phase, funds and quote validation.
    const int32 Key=R.Key;
    TGuardValue<int32> Guard(Approving,Id);
    if(Key<OC::Services)Buy(Who,Key);
    else if(Key>=10&&Key<10+3*OC::Orgs)TakeOrg(Who,(Key-10)/3,(Key-10)%3);
    else if(Key==30||Key==31)TakePerk(Who,Key==31);
    if(R.Id==Id)ClearRequest(T);
}
void AOperatorController::ServerBuyCall_Implementation(uint8 Choice,int32 ForRound){
    if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())
        M->SetBuyCall(GetPlayerState<AOperatorPlayer>(),Choice,ForRound);
}
void AOperatorMatch::SetBuyCall(AOperatorPlayer* Who,uint8 Choice,int32 ForRound){
    const auto* S=State();
    if(!Who||!S||!Who->Plan.bBuyGuide||Who->Team<0||Who->Team>1||
       !S->bLocked||S->Phase!=EOperatorPhase::Ready||!Who->GetPawn()||
       !OperatorBuyGuide::Valid(Choice,ForRound,S->Round)||Who->Plan.BuyCall==Choice)return;
    Who->Plan.BuyCall=Choice;
    RefreshBuyCalls(Who->Team);
}
void AOperatorMatch::RefreshBuyCalls(int32 Team){
    uint8 Counts[4]={};
    EachPlayer([&](AOperatorPlayer& P){
        if(P.Team==Team&&P.Plan.BuyCall>=1&&P.Plan.BuyCall<=4)++Counts[P.Plan.BuyCall-1];
    });
    EachPlayer([&](AOperatorPlayer& P){
        if(P.Team!=Team)return;
        for(int32 I=0;I<4;++I)P.Plan.BuyCounts[I]=Counts[I];
        P.ForceNetUpdate();
    });
}
void AOperatorMatch::OpenShop(){
    // MakeOffers resets the entire owner-only plan on each new round.
    if(SimRounds==0&&FParse::Param(FCommandLine::Get(),TEXT("OperatorBuyGuide")))
        EachPlayer([](AOperatorPlayer& P){P.Plan.bBuyGuide=true;});
    // The bank is split evenly. What a team can't cover, it owes, and nobody has anything to spend.
    for(int32 T=0;T<2;++T)for(int32& P:Purse[T])P=FMath::Max(0,Bank[T])/Size;
    for(APlayerState* P:State()->PlayerArray)if(auto* O=Cast<AOperatorPlayer>(P)){for(int32 I=0;I<2;++I)O->Paid[I]=0;for(uint8& N:O->NadeNew)N=0;O->bKitNew=false;}
    for(int32 T=0;T<2;++T){FString Each;for(int32 I=0;I<Size;++I)Each+=FString::Printf(TEXT(" %d"),Purse[T][I]);UE_LOG(LogTemp,Display,TEXT("OPERATOR_WALLETS round=%d team=%d bank=%d each=%s"),State()->Round,T,Bank[T],*Each);}
    if(bEconomy)EconomyOpen();
    // Bots wait a moment when there are people on their team, so the perk can come out of the bank first.
    for(int32 T=0;T<2;++T){
        Deal[T]=0;bBotsShop[T]=true;bool Human=false;EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){Human=true;P.Plan.Deal=0;P.Plan.Collected=0;P.Plan.bCredit=HasCredit(T);}});
        if(Human)continue;
        const auto& Perk=OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)])).Perk;
        if(Bank[T]>=Perk.Price+13000&&FMath::FRand()<.45f)Settle(T,false);else if(Bank[T]<13000&&FMath::FRand()<.3f)Settle(T,true);
        SendBotsShopping(T);
    }
    BotsShopAt=GetWorld()->GetTimeSeconds()+FMath::Min(5.f,LockTime*.4f);
    ShowMoney();
}
void AOperatorMatch::SendBotsShopping(int32 Team){
    if(!bBotsShop[Team])return;
    ShopShare[Team]=FMath::Max(0,Bank[Team])/Size;
    bBotsShop[Team]=false;
    if(bBudgetTrial&&TryBotBudget(Team)){ShowMoney();return;}
    for(auto& B:Bots)if(B)if(const auto* PS=B->GetPlayerState<AOperatorPlayer>();PS&&PS->Team==Team)BotShop(B);
    ShowMoney();
}
bool AOperatorMatch::HasPerk(int32 Side,int32 Person) const{return Deal[Side?1-State()->Attack:State()->Attack]&&OC::Person(Job[Side])==Person;}
bool AOperatorMatch::HasCredit(int32 Team) const{
    // Not when the bank is about to be reset, or the loan would be free.
    const int32 R=State()->Round;return Bank[Team]>OC::CreditFloor&&R!=ContractMatch::MaxRounds/2&&R<ContractMatch::MaxRounds;
}
bool AOperatorMatch::Settle(int32 T,bool bLater){
    const int32 Side=SideOf(T);const auto& Perk=OC::Broker(Side,OC::Person(Job[Side])).Perk;
    if(Deal[T])return false;
    if(bLater){if(!HasCredit(T))return false;}
    else{
        for(int32 I=0;I<Size;++I)if(Purse[T][I]<OperatorRules::Share(Perk.Price,Size,I))return false;
        for(int32 I=0;I<Size;++I)Purse[T][I]-=OperatorRules::Share(Perk.Price,Size,I);
        Bank[T]-=Perk.Price;
    }
    Deal[T]=bLater?2:1;auto& Use=PerkUse[Side*4+OC::Person(Job[Side])];++Use[0];Use[2]+=bLater;
    if(!Side&&HasPerk(0,OC::LightFingers))for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==T){It->bLight=true;It->ForceNetUpdate();}
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)P.Plan.Deal=Deal[T];});
    return true;
}
bool AOperatorMatch::TakePerk(AOperatorPlayer* Who,bool bLater){
    auto* S=State();if(!Who||Who->Team<0||S->Phase!=EOperatorPhase::Ready||!S->bLocked||Deal[Who->Team]||(bLater&&!HasCredit(Who->Team)))return false;
    const int32 T=Who->Team;const auto& Man=OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)]));
    if(!bLater)for(int32 I=0;I<Size;++I)if(Purse[T][I]<OperatorRules::Share(Man.Perk.Price,Size,I)){
        Who->ClientNote(TEXT("Each player needs their share. Refund or transfer funds first."));return false;
    }
    const FString Label=FString(Man.Perk.Name)+(bLater?FString::Printf(TEXT(" credit (win $%d / loss $%d)"),Man.Perk.IfWon(),Man.Perk.IfLost()):FString(TEXT(" now")));
    if(!Authorize(Who,bLater?31:30,Label,bLater?0:Man.Perk.Price)||!Settle(T,bLater))return false;
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T&&&P!=Who)P.ClientNote(FString::Printf(TEXT("%s took %s %s"),*Who->GetPlayerName(),Man.Perk.Name,bLater?TEXT("on credit"):TEXT("and paid")));});
    SendBotsShopping(T);ShowMoney();return true;
}
void AOperatorMatch::ShowMoney(){
    EachPlayer([&](AOperatorPlayer& P){
        const auto* C=Cast<AOperatorCharacter>(P.GetPawn());
        if(Requests[P.Team].Id){
            for(int32 I=0;I<Size;++I)if(!P.Plan.Purse.IsValidIndex(I)||P.Plan.Purse[I]!=Purse[P.Team][I]){
                ClearRequest(P.Team);Tell(P.Team,TEXT("Wallets changed. Request again."));break;
            }
        }
        P.Plan.Bank=Bank[P.Team];P.Plan.Purse.SetNum(5);for(int32 I=0;I<5;++I)P.Plan.Purse[I]=I<Size?Purse[P.Team][I]:-1;
        P.Plan.Wallet=C?Purse[P.Team][C->Seat%5]:0;
    });
}
void AOperatorMatch::Equip(const AOperatorPlayer* Who,AOperatorCharacter* C) const{
    C->Gun->Give(Who->Own[0],Who->Own[1]);for(int32 K=0;K<4;++K)C->Nades[K]=Who->Nade[K];C->ForceNetUpdate();
}
int32 AOperatorMatch::PriceFor(const AOperatorCharacter* C,uint8 Item){
    if(Item<Shop::Guns){const auto* W=Shop::Gun(Item);return W?W->Price:0;}
    if(Item==Shop::Toolkit)return C->bKit?0:Shop::KitPrice;
    if(Item>=Shop::Flash)return Shop::Nade(Item-Shop::Flash).Price;
    const int32 Plate=C->Armor<100?Shop::VestPrice:0;return Item==Shop::Vest?Plate:Plate+(C->bHelmet?0:Shop::HelmetPrice);
}
namespace BudgetRules=OperatorShopRules;
static BudgetRules::Quote ShopQuote(const AOperatorPlayer* Who,const AOperatorCharacter* C,uint8 Item,int32 Price,bool Banned){
    using Action=BudgetRules::Action;
    if(Item<Shop::Guns){
        const int32 Slot=Shop::SlotOf(Item);
        const uint8 Held=Who->HasAuthority()?Who->Own[Slot]:C->Gun->Held(Slot);
        return BudgetRules::Gun(Price,Who->Paid[Slot],Held==Item,Banned);
    }
    if(Item==Shop::Toolkit)return BudgetRules::Stack(Shop::KitPrice,C->bKit,Who->bKitNew,1);
    if(Item>=Shop::Flash){
        const int32 K=Item-Shop::Flash;
        return BudgetRules::Stack(Price,Who->HasAuthority()?Who->Nade[K]:C->Nades[K],Who->NadeNew[K],Shop::Nade(K).Most);
    }
    return {Price>0?Action::Buy:Action::Kept,Price};
}
bool AOperatorMatch::Purchase(AOperatorPlayer* Who,uint8 Item){
    auto* S=State();auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;
    if(!C||Item>=Shop::Items||S->Phase!=EOperatorPhase::Ready||!S->bLocked||Who->Team<0||!C->IsAlive())return false;
    const int32 T=Who->Team;int32& Cash=Purse[T][C->Seat%5];const int32 Price=PriceFor(C,Item);
    const auto Quote=ShopQuote(Who,C,Item,Price,Item==Banned[T]);
    if(Quote.What==BudgetRules::Action::Banned)Who->ClientNote(TEXT("They paid to keep that one off the market this round"));
    if(!Quote.Fits(Cash))return false;
    Cash-=Quote.Cost;Bank[T]-=Quote.Cost;if(bEconomy)EconomySpend(T,C->Seat%5,Item,Quote.Cost);
    const bool Refund=Quote.What==BudgetRules::Action::Refund;
    if(Item==Shop::Toolkit){
        Sold[Item]+=Refund?-1:1;
        C->bKit=Who->bKitNew=!Refund;C->ForceNetUpdate();
    }else if(Item>=Shop::Flash){
        const int32 K=Item-Shop::Flash;
        uint8 &Has=Who->Nade[K],&New=Who->NadeNew[K];
        if(Refund){Has-=New;Sold[Item]-=New;New=0;}
        else{++Has;++New;++Sold[Item];}
        C->Nades[K]=Has;C->ForceNetUpdate();
    }else if(Item>=Shop::Guns){
        C->Armor=100;if(Item==Shop::FullArmour)C->bHelmet=true;++Sold[Item];C->ForceNetUpdate();
    }else{
        const int32 I=Shop::SlotOf(Item);
        if(Refund){Who->Own[I]=Who->Before[I];Who->Paid[I]=0;--Sold[Item];}
        else{
            if(!Who->Paid[I])Who->Before[I]=Who->Own[I];else --Sold[Who->Own[I]];
            Who->Paid[I]=Price;Who->Own[I]=Item;++Sold[Item];
        }
        Equip(Who,C);
    }
    Who->ForceNetUpdate();ShowMoney();return true;
}
void AOperatorMatch::GiveMoney(AOperatorPlayer* Who,int32 Seat){
    auto* S=State();const auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;
    if(!C||S->Phase!=EOperatorPhase::Ready||!S->bLocked||Who->Team<0||Seat<0||Seat>=Size||Seat==C->Seat)return;
    int32& From=Purse[Who->Team][C->Seat%5];const int32 Sum=FMath::Min(From,Shop::GiveStep);if(Sum<=0)return;
    From-=Sum;Purse[Who->Team][Seat]+=Sum;
    for(auto& B:Bots)if(B&&!bBotsShop[Who->Team])if(const auto* O=Cast<AOperatorCharacter>(B->GetPawn());O&&O->Team==Who->Team&&O->Seat==Seat)BotShop(B);
    EachPlayer([&](AOperatorPlayer& P){if(const auto* O=Cast<AOperatorCharacter>(P.GetPawn());O&&P.Team==Who->Team&&O->Seat==Seat)P.ClientNote(FString::Printf(TEXT("%s gave you $%d"),*Who->GetPlayerName(),Sum));});
    ShowMoney();
}
void AOperatorMatch::Ready(AOperatorPlayer* Who){
    // Three waits end early once everyone says so: the rules, the vote and the shop.
    auto* S=State();if(!Who||Who->Team<0)return;
    if(S->Phase==EOperatorPhase::Waiting&&S->bLobby&&bReady){
        const auto* PC=Cast<APlayerController>(Who->GetOwner());
        if(PC&&PC->IsLocalController()&&GetNetMode()!=NM_DedicatedServer)StartRound();
        return;
    }
    if(S->Phase!=EOperatorPhase::Ready||(!S->bBriefing&&!S->bLocked&&Who->Plan.Mine>3))return;
    Who->bReady=true;bool All=true;EachPlayer([&](AOperatorPlayer& P){All&=P.bReady;});if(!All)return;
    const float Rest=S->bBriefing?0:S->bLocked?2:LockTime;if(S->Left()>Rest){S->EndsAt=S->GetServerWorldTimeSeconds()+Rest;S->ForceNetUpdate();}
}
void AOperatorMatch::BotShop(AOperatorBot* Bot){
    auto* PS=Bot->GetPlayerState<AOperatorPlayer>();auto* C=Cast<AOperatorCharacter>(Bot->GetPawn());if(!PS||!C||PS->Team<0)return;
    auto Cash=[&]{return Purse[PS->Team][C->Seat%5];};
    auto Try=[&](std::initializer_list<TPair<uint8,int32>> List,int32 Keep){   // Picks by weight among what it can pay for.
        int32 Sum=0;for(const auto& P:List)if(P.Key!=Banned[PS->Team]&&PriceFor(C,P.Key)+Keep<=Cash())Sum+=P.Value;
        if(!Sum)return false;int32 Roll=FMath::RandRange(1,Sum);
        for(const auto& P:List)if(P.Key!=Banned[PS->Team]&&PriceFor(C,P.Key)+Keep<=Cash()&&(Roll-=P.Value)<=0)return Purchase(PS,P.Key);
        return false;
    };
    const bool Attacks=!SideOf(PS->Team);
    if(PS->Own[0]==Shop::None||(PS->Own[0]<=Shop::P90&&Cash()>4500)){
        using namespace OperatorArmory;
        // On a thin round a team holds back together, so that the next one is worth something.
        const int32 Even=ShopShare[PS->Team];const bool Save=!bBudgetTrial&&Even<1700&&Losses[PS->Team]>0&&State()->Round%2==0;
        if(Save)++Economy.Held[PS->Team];
        const bool Long=FMath::FRand()<.1f;
        if(!Save&&!(Long&&Try({{Scout,1}},700))&&!Try({{Ak,Attacks?6:2},{M4,Attacks?2:6},{Fal,1},{M249,1},{G36c,2},{P90,1}},1000)&&!Try({{G36c,5},{Ak,1},{Ump,2},{Mp5,2},{Mac10,2}},700)&&!Try({{Ump,3},{Mp5,3},{Mac10,3}},700)&&FMath::FRand()<.5f)
            Try({{P250,3},{Deagle,2},{Revolver,1}},Cash()>=1400?700:0);
    }
    if(!Purchase(PS,Shop::FullArmour))Purchase(PS,Shop::Vest);
    if(!C->bKit&&FMath::FRand()<(Attacks?.25f:.5f))Purchase(PS,Shop::Toolkit);
    for(int32 I=0;I<3;++I){const int32 K=I||FMath::FRand()<.25f?FMath::RandRange(0,3):int32(AOperatorGrenade::Smoke);   // Smoke first, as a rule.
        if(PS->Nade[K]<Shop::Nade(K).Most&&Cash()>=Shop::Nade(K).Price+200&&FMath::FRand()<.6f)Purchase(PS,uint8(Shop::Flash+K));}
}

// --- Keys ------------------------------------------------------------------------------
bool AOperatorController::CanShop() const{
    const auto* C=Cast<AOperatorCharacter>(GetPawn());if(!C||!C->IsAlive()||bSettingsOpen||bScoreboard)return false;
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();return !GS||(GS->Phase==EOperatorPhase::Ready&&GS->bLocked);
}
bool AOperatorController::WantsCursor() const{
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();
    return bShopOpen||bSettingsOpen||IsPlanning()||bGuide||(GS&&GS->bBriefing);
}
void AOperatorController::ShopTick(){
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();
    const bool Now=CanShop();if(GS&&Now&&!bCouldShop){bShopOpen=true;ShopColumn=-1;}   // Opens by itself in a match.
    bCouldShop=Now;if(!Now&&bShopOpen){bShopOpen=false;ShopColumn=-1;}
    const bool Show=WantsCursor();if(Show==bShowMouseCursor&&bEnableClickEvents==bSettingsOpen)return;
    bEnableClickEvents=bSettingsOpen;if(Show==bShowMouseCursor)return;   // Only the settings use click events.
    bShowMouseCursor=Show;
    if(Show){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);SetInputMode(Mode);int32 X=0,Y=0;GetViewportSize(X,Y);if(!GetWorld()->IsNetMode(NM_DedicatedServer)&&X>0&&!IsScripted())SetMouseLocation(X/2,int32(Y*.6f));}
    else SetInputMode(FInputModeGameOnly());
}
void AOperatorController::ShopKey(int32 N){
    if(!bShopOpen)return;
    if(ShopColumn<0){if(N<Shop::Columns)ShopColumn=N;return;}
    const auto& Col=Shop::Column(ShopColumn);if(N<Col.Num)ServerShop(uint8(Col.First+N));
    ShopColumn=-1;
}
void AOperatorController::ShopClick(){
    if(bGuide){bGuide=false;return;}
    if(const auto* GS=GetWorld()->GetGameState<AOperatorState>();GS&&GS->bBriefing){if(!bSettingsOpen)ServerReady();return;}
    float X=0,Y=0;bool Mouse=GetMousePosition(X,Y);
#if !UE_BUILD_SHIPPING
    if(ClickForCheck>=0){Mouse=false;for(const auto& Z:ShopZones)if(Z.Value==ClickForCheck){const FVector2D At=Z.Key.GetCenter();X=float(At.X);Y=float(At.Y);Mouse=true;break;}}
#endif
    if((!bShopOpen&&!IsPlanning())||!Mouse)return;
    for(const auto& Z:ShopZones)if(Z.Key.IsInsideOrOn(FVector2D(X,Y))){
        if(Z.Value>=OperatorBuyGuide::ZoneBase){
            const auto* S=GetWorld()->GetGameState<AOperatorState>();
            const auto* PS=GetPlayerState<AOperatorPlayer>();
            if(!S||!PS||!PS->Plan.bBuyGuide||!bShopOpen||!CanShop())return;
            if(Z.Value==OperatorBuyGuide::NextKit)BuyGuideKit=(BuyGuideKit+1)%3;
            else if(Z.Value<OperatorBuyGuide::NextKit){
                const uint8 Pick=uint8(Z.Value-OperatorBuyGuide::ZoneBase);
                ServerBuyCall(PS->Plan.BuyCall==Pick?0:Pick,S->Round);
            }
            return;
        }
        if(Z.Value>=500){if(PoolShown.IsValidIndex(Z.Value-500)&&PoolShown[Z.Value-500].IsValid())ServerPool(PoolShown[Z.Value-500].Get());}else if(Z.Value==400)ServerReady();else if(Z.Value>=300)PlanKey(Z.Value);else if(Z.Value<100)ServerShop(uint8(Z.Value));else if(Z.Value<200)ServerGive(uint8(Z.Value-100));else if(Z.Value>200)ServerPerk(Z.Value==202);else {bShopOpen=false;ServerReady();}
        return;
    }
}
void AOperatorController::ServerShop_Implementation(uint8 Item){
    if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Purchase(GetPlayerState<AOperatorPlayer>(),Item);
    else if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&GetWorld()->GetAuthGameMode<AOperatorRange>()&&Item<Shop::Guns){   // Free at the range.
        const bool Side=Shop::SlotOf(Item)==1;C->Gun->Give(Side?C->Gun->Held(0):Item,Side?Item:C->Gun->Held(1));if(Side)C->Gun->Swap(1);
    }
}
void AOperatorController::ServerGive_Implementation(uint8 Seat){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->GiveMoney(GetPlayerState<AOperatorPlayer>(),Seat);}
void AOperatorController::ServerPerk_Implementation(bool bLater){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->TakePerk(GetPlayerState<AOperatorPlayer>(),bLater);}
void AOperatorController::ServerReady_Implementation(){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Ready(GetPlayerState<AOperatorPlayer>());}

/** Dropped before the round: it lies at your feet and shows in the team's shop, free for whoever wants it. */
bool AOperatorMatch::PutInPool(AOperatorPlayer* Who){
    auto* S=State();auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;if(!C||S->Phase!=EOperatorPhase::Ready||S->bBriefing||!C->IsAlive()||Who->Team<0)return false;
    const int32 I=C->Gun->HasMain()?0:1;const uint8 Item=Who->Own[I],Spare=Shop::Free(!SideOf(C->Team));if(Item==Shop::None||(I&&Item==Spare))return false;
    // Never at the cost of a gun that was left for somebody.
    if(Guns.Num()>=PoolLimit){Who->ClientNote(TEXT("There is no room for another gun on the ground"));return false;}
    auto* G=Leave(C,I,Feet(C)+C->GetActorForwardVector()*70+C->GetActorRightVector()*FMath::FRandRange(-35.f,35.f));G->Pool=C->Team;G->ForceNetUpdate();
    Who->Own[I]=I?Spare:uint8(Shop::None);Who->Paid[I]=0;Equip(Who,C);Who->ForceNetUpdate();
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team)P.ClientNote(&P==Who?Shop::NameOf(Item)+TEXT(" is in the team pool"):Who->GetPlayerName()+TEXT(" left a free ")+Shop::NameOf(Item)+TEXT(" in the shop"));});
    return true;
}
bool AOperatorMatch::TakeFromPool(AOperatorPlayer* Who,AOperatorItem* G){
    auto* S=State();auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;
    if(!C||!G||!Guns.Contains(G)||G->Pool!=Who->Team||S->Phase!=EOperatorPhase::Ready||!C->IsAlive())return false;
    const uint8 Item=G->Site;const int32 I=Shop::SlotOf(Item);if(Who->Own[I]==Item)return false;
    // What was in that hand takes its place. Off the list first, or a full list would drop somebody else's gun to make room.
    Guns.Remove(G);
    if(Who->Own[I]!=Shop::None&&!(I&&Who->Own[I]==Shop::Free(!SideOf(C->Team)))){auto* Back=Leave(C,I,FVector(G->At));Back->Pool=C->Team;Back->ForceNetUpdate();}
    G->Destroy();Who->Own[I]=Item;Who->Paid[I]=0;Equip(Who,C);Who->ForceNetUpdate();
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team&&&P!=Who)P.ClientNote(Who->GetPlayerName()+TEXT(" took the ")+Shop::NameOf(Item));});return true;
}
void AOperatorController::ServerPool_Implementation(AOperatorItem* Gun){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->TakeFromPool(GetPlayerState<AOperatorPlayer>(),Gun);}

// --- Screen ----------------------------------------------------------------------------
void AOperatorHUD::DrawShop(const FOperatorPen& Pen,AOperatorController* PC,const AOperatorState* GS){
    using FPen=FOperatorPen;const FLinearColor Cash(.42f,.92f,.52f);
    auto Fade=[](FLinearColor C,float A){C.A*=A;return C;};auto Money=[](int32 V){return (V<0?TEXT("-$"):TEXT("$"))+FText::AsNumber(FMath::Abs(V)).ToString();};
    const auto* C=Cast<AOperatorCharacter>(PC->GetPawn());if(!C)return;
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const auto* Known=PS&&GS?&PS->Plan:nullptr;const int32 Wallet=Known?Known->Wallet:99999;
    const FLinearColor Tint=Known?FPen::Team(PS->Team):FPen::Ink();
    const float Gap=10,Wide=206,High=106,All=6*Wide+5*Gap,X0=Pen.W/2-All/2+(GS?92:0),Y0=300;
    FVector2D Mouse(-1,-1);{float MX=0,MY=0;if(PC->GetMousePosition(MX,MY))Mouse=FVector2D(MX,MY)/Pen.S;}
    PC->ShopZones.Reset();
    auto Zone=[&](float X,float Y,float W,float H,int32 Id){PC->ShopZones.Add({FBox2D(FVector2D(X,Y)*Pen.S,FVector2D(X+W,Y+H)*Pen.S),Id});
#if !UE_BUILD_SHIPPING
        if(PC->HoverForCheck>=0)return PC->HoverForCheck==Id;
#endif
        return Mouse.X>=X&&Mouse.X<=X+W&&Mouse.Y>=Y&&Mouse.Y<=Y+H;};
    using EQuoteAction=BudgetRules::Action;
    const int32 Owed=Known&&Known->Deal==2&&Known->Job!=OC::None?OC::Broker(PS->Team==GS->Attack?0:1,OC::Person(Known->Job)).Perk.IfLost():0;
    const BudgetRules::Budget Current{Wallet,Known?Known->Bank:0,Owed};
    auto Preview=Current;
    FString Title=Known?TEXT("Your share of the team bank"):TEXT("Free guns at the range");
    FString Hint=TEXT("Hover for details   /   Column then row   /   B closes");
    auto Fit=[&](const FString& V,float Size,float Width,bool Bold=true){
        const float Measured=Pen.Measure(V,Size,Bold);
        return Measured>Width?Size*Width/Measured:Size;
    };
    // Draw once the hovered card, transfer or perk is known. No local spending.
    auto DrawBudget=[&](){
        Pen.Box(X0,Y0-92,All,78,FPen::Plate(.9f));Pen.Box(X0,Y0-92,All,4,Tint);
        Pen.Text(TEXT("BUY"),X0+16,Y0-82,50,Tint);
        Pen.Text(Title,X0+130,Y0-83,Fit(Title,30,402),FPen::Ink());
        Pen.Text(Hint,X0+130,Y0-47,Fit(Hint,21,402,false),FPen::Soft(),0,false);
        if(!Known)return;
        const bool Reset=GS->Round==ContractMatch::RoundsPerHalf;
        const bool Last=OperatorRules::LastRoundOnLoss(GS->Round,PS->Team?GS->Orange:GS->Blue,PS->Team?GS->Blue:GS->Orange,ContractMatch::MaxRounds,ContractMatch::WinScore);
        auto Next=[&](const BudgetRules::Budget& B){
            return B.Next(GS->LossRow[PS->Team&1],GS->SeatsPerTeam,Reset,GS->Round>=ContractMatch::MaxRounds);
        };
        auto Cell=[&](float Right,const TCHAR* Label,int32 Before,int32 After,bool Ends=false){
            Pen.Box(Right-228,Y0-79,1,52,FLinearColor(1,1,1,.15f));
            Pen.Text(Label,Right,Y0-83,18,FPen::Soft(),1);
            if(Ends){Pen.Text(TEXT("Match ends"),Right,Y0-62,30,FPen::Ink(),1);return;}
            const auto Colour=After<0||After<Before?FPen::Warn():After>Before?Cash:FPen::Ink();
            const float Used=Pen.Text(Money(After),Right,Y0-65,Fit(Money(After),36,126),Colour,1);
            if(Before!=After){
                const FString From=Money(Before)+TEXT("  to");
                Pen.Text(From,Right-Used-8,Y0-53,Fit(From,20,208-Used,false),FPen::Soft(),1,false);
            }
        };
        Cell(X0+All-506,Reset?TEXT("HALFTIME / EACH"):TEXT("IF YOU LOSE / EACH"),Next(Current),Next(Preview),Last);
        Cell(X0+All-262,TEXT("TEAM BANK"),Current.Bank,Preview.Bank);
        Cell(X0+All-18,TEXT("YOUR WALLET"),Current.Wallet,Preview.Wallet);
    };
    int32 Over=-1;
    for(int32 K=0;K<Shop::Columns;++K){
        const auto& Col=Shop::Column(K);const float X=X0+K*(Wide+Gap);const bool Picked=PC->ShopColumn==K;
        Pen.Box(X,Y0,Wide,38,Picked?Fade(Tint,.8f):FPen::Plate(.86f));Pen.Text(FString::FromInt(K+1),X+18,Y0+3,28,FPen::Ink(),.5f);Pen.Text(Col.Name,X+38,Y0+3,28,FPen::Ink());
        for(int32 R=0;R<Col.Num;++R){
            const uint8 Item=uint8(Col.First+R);const float Y=Y0+44+R*(High+6);const bool Gear=Item>=Shop::Guns;const auto* W=Gear?nullptr:Shop::Gun(Item);
            const int32 Price=AOperatorMatch::PriceFor(C,Item);const int32 Kind=Item==Shop::Toolkit?-1:int32(Item)-Shop::Flash,Count=Kind>=0?C->Nades[Kind]:0;const bool Own=Kind>=0?Count>=Shop::Nade(Kind).Most:Gear?!Price:C->Gun->Held(Shop::SlotOf(Item))==Item;
            const auto Quote=Known?ShopQuote(PS,C,Item,Price,Known->Banned==Item):
                BudgetRules::Quote{Gear?EQuoteAction::Unavailable:EQuoteAction::Buy,0};
            const bool Can=Quote.Fits(Wallet),On=Zone(X,Y,Wide,High,Item);
            const FString Name=Shop::NameOf(Item);
            FString Tag;
            if(!Known)Tag=Gear?TEXT(""):Own?TEXT("YOURS"):TEXT("FREE");
            else if(Quote.What==EQuoteAction::Banned)Tag=TEXT("BANNED");
            else if(Quote.What==EQuoteAction::Kept)Tag=TEXT("YOURS");
            else if(!Quote.Available())Tag=TEXT("N/A");
            else Tag=Quote.Cost<0?TEXT("+")+Money(-Quote.Cost):Money(Quote.Cost);
            if(On)Over=Item;
            if(On&&Known){
                Title=Name;
                if(!Quote.Available()){
                    Hint=Quote.What==EQuoteAction::Kept?TEXT("Already equipped. No refund available."):
                         Quote.What==EQuoteAction::Banned?TEXT("Banned for this round."):TEXT("Unavailable");
                }else{
                    if(Can)Preview=Current.Purchase(Quote.Cost);
                    if(Quote.What==EQuoteAction::Swap){
                        Title=TEXT("Swap to ")+Name;
                        Hint=TEXT("Price ")+Money(Price)+TEXT("   /   Trade-in ")+Money(Price-Quote.Cost);
                    }else if(Quote.What==EQuoteAction::Refund){
                        Title=TEXT("Return ")+Name;
                        Hint=TEXT("Refund ")+Money(-Quote.Cost)+TEXT(" for gear bought this round");
                    }else{
                        Title=TEXT("Buy ")+Name;
                        Hint=TEXT("Cost ")+Money(Quote.Cost);
                    }
                    if(!Can)Hint+=TEXT("   /   Short ")+Money(Quote.Cost-Wallet);
                }
            }
            Pen.Box(X,Y,Wide,High,Can?FLinearColor(.055f,.072f,.088f,.96f):FLinearColor(.022f,.029f,.036f,.96f));if(On&&Can)Pen.Box(X,Y,Wide,High,FLinearColor(1,1,1,.09f));if(Own)Pen.Frame(X,Y,Wide,High,Cash,3);
            const FLinearColor Ink=Can?FPen::Ink():Fade(FPen::Soft(),.8f);
            if(W&&W->Icon){
                const float IW=170,IH=IW*.375f;FCanvasTileItem Art(FVector2D(X+Wide-IW-10,Y+36)*Pen.S,W->Icon->GetResource(),FVector2D(IW,IH)*Pen.S,Fade(Ink,Can?1.f:.55f));
                Art.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Art);
            }else if(Kind>=0){
                Pen.Grenade(X+Wide-46,Y+68,Kind,Ink,Can?1:.5f);
                Pen.Text(FString::Printf(TEXT("%d of %d"),Count,int32(Shop::Nade(Kind).Most)),X+34,Y+74,21,Count?Cash:Fade(FPen::Soft(),.8f));
            }else if(Item==Shop::Toolkit){
                Pen.Bag(X+Wide-50,Y+70,Ink);
            }else if(Gear){
                const float CX=X+Wide-62,CY=Y+66;auto Quad=[&](FVector2D A,FVector2D B,FVector2D D,FVector2D E){Pen.Triangle(A,B,D,Ink);Pen.Triangle(A,D,E,Ink);};
                Quad({CX-24,CY-20},{CX+24,CY-20},{CX+20,CY+26},{CX-20,CY+26});Pen.Box(CX-7,CY-21,14,10,FPen::Plate(1));
                if(Item==Shop::FullArmour){const float HX=CX-62;Quad({HX-20,CY+8},{HX-13,CY-14},{HX+13,CY-14},{HX+20,CY+8});Pen.Box(HX-20,CY+8,9,14,Ink);Pen.Box(HX+11,CY+8,9,14,Ink);}
            }
            Pen.Text(FString::FromInt(R+1),X+10,Y+74,22,Fade(FPen::Soft(),.8f));
            const float Used=Pen.Text(Tag,X+Wide-12,Y+7,Fit(Tag,24,85),Can||Own?Cash:FPen::Warn(),1);
            Pen.Text(Name,X+12,Y+5,Fit(Name,Gear?25:28,Wide-32-Used),Ink);
        }
    }
    // What the one under the mouse is for.
    const float DX=X0+3*(Wide+Gap),DY=Y0+44+2*(High+6)+6,DW=2*Wide+Gap;
    Pen.Box(DX,DY,DW,218,FLinearColor(.055f,.072f,.088f,.96f));Pen.Box(DX,DY,DW,3,Tint);
    const uint8 Shown=Over>=0?uint8(Over):C->Gun->Held(C->Gun->IsBlade()?(C->Gun->HasMain()?0:1):C->Gun->InHand());
    if(const auto* W=Over<Shop::Guns?Shop::Gun(Shown):nullptr){
        const FString WeaponName=W->DisplayName.ToString();
        Pen.Text(WeaponName,DX+16,DY+6,Fit(WeaponName,31,165),FPen::Ink());
        Pen.Text(TEXT("HITS TO KILL  /  100 HP"),DX+DW-16,DY+12,20,FPen::Soft(),1);
        const TCHAR* Rows[]={TEXT("Torso"),TEXT("Torso + vest"),TEXT("Head"),TEXT("Head + helmet")};
        Pen.Box(DX+8,DY+112,DW-16,1,Fade(Tint,.4f));
        for(int32 Row=0;Row<4;++Row){
            Pen.Text(Rows[Row],DX+16,DY+62+Row*25+(Row>=2?3:0),21,FPen::Soft());
        }
        for(int32 Column=0;Column<3;++Column){
            const int32 Metres=10+20*Column;
            const float Centre=DX+214+Column*78;
            Pen.Text(FString::Printf(TEXT("%d m"),Metres),Centre,DY+38,20,Tint,.5f);
            for(int32 Row=0;Row<4;++Row){
                const bool Head=Row>=2;
                const float Damage=W->DamageAt(100.f*Metres,Head?W->HeadScale:1.f);
                const int32 Hits=BudgetRules::HitsToKill(Damage,W->Pierce,Head,Row%2!=0);
                Pen.Text(Hits?FString::FromInt(Hits):FString(TEXT("-")),Centre,DY+60+Row*25+(Head?3:0),24,Hits==1?Cash:FPen::Ink(),.5f);
            }
        }
        Pen.Box(DX+8,DY+169,DW-16,41,FPen::Plate(.65f));
        const FString Handling=FString::Printf(TEXT("%.0f RPM  %s    /    %d + %d spare    /    %.2f m/s"),
            W->RoundsPerMinute,W->bAutomatic?TEXT("auto"):TEXT("semi"),W->Magazine,W->Reserve,W->RunSpeed/100.f);
        Pen.Text(Handling,DX+DW*.5f,DY+177,Fit(Handling,21,DW-32),FPen::Ink(),.5f);
    }else if(Over==Shop::Toolkit){
        const bool Defends=Known&&PS->Team!=GS->Attack;Pen.Text(TEXT("Kit"),DX+16,DY+8,34,FPen::Ink());Pen.Text(Defends?TEXT("Speeds direct defuses, not the relay"):TEXT("Speeds up planting and site work"),DX+16,DY+45,23,FPen::Alert(),0,false);
        static const TCHAR* Say[2][3]={{TEXT("Plant, lift, cut and read much faster. Holds fill 25% faster"),TEXT("Carry a trophy with less weight on you"),TEXT("Hit list: shows you the defenders on that site")},{TEXT("Defuse, fix fuse boxes and take intel twice as fast"),TEXT("Take back a held site twice as fast, reach trophies further"),TEXT("Hit list: the first of you to fall with one doesn't count")}};
        for(int32 I=0;I<3;++I)Pen.Text(Say[Defends][I],DX+16,DY+80+I*26,Fit(Say[Defends][I],21,DW-32,false),FPen::Ink(),0,false);
        Pen.Text(TEXT("Dropped when you fall. Anyone can take it."),DX+16,DY+170,21,FPen::Soft(),0,false);
    }else if(Over>=Shop::Flash){
        const auto& N=Shop::Nade(Over-Shop::Flash);Pen.Text(N.Name,DX+16,DY+8,34,FPen::Ink());Pen.Text(N.Brief,DX+16,DY+45,22,FPen::Alert(),0,false);
        Pen.Text(FString::Printf(TEXT("%s takes it out and shows where it will go."),N.Key),DX+16,DY+84,22,FPen::Ink(),0,false);Pen.Text(TEXT("Left mouse throws it, right mouse lobs it short."),DX+16,DY+110,22,FPen::Soft(),0,false);
    }else if(Over>=Shop::Guns){
        Pen.Text(Over==Shop::Vest?TEXT("Vest"):TEXT("Vest + helmet"),DX+16,DY+8,34,FPen::Ink());
        Pen.Text(Over==Shop::Vest?TEXT("Protects the torso and arms"):TEXT("Protects the torso, arms and head"),DX+16,DY+45,23,FPen::Alert(),0,false);
        Pen.Text(TEXT("Legs stay exposed. Body hits wear the vest down."),DX+16,DY+86,20,FPen::Ink(),0,false);
        Pen.Text(TEXT("A broken vest also costs you the helmet."),DX+16,DY+113,20,FPen::Ink(),0,false);
        Pen.Text(TEXT("Hover over a gun to check armour at each range."),DX+16,DY+156,20,FPen::Soft(),0,false);
    }
    if(!Known){DrawBudget();return;}
    // The contract person's offer, above the shop.
    if(Known->Job!=OC::None){
        const int32 Side=PS->Team==GS->Attack?0:1;const auto& Man=OC::Broker(Side,OC::Person(Known->Job));const auto& Perk=Man.Perk;const float PY=Y0-190,PH=88;
        bool Funded=true;
        for(int32 I=0;I<GS->SeatsPerTeam;++I)if(!Known->Purse.IsValidIndex(I)||Known->Purse[I]<OperatorRules::Share(Perk.Price,GS->SeatsPerTeam,I))Funded=false;
        Pen.Box(X0,PY,All,PH,FPen::Plate(.86f));Pen.Box(X0,PY,4,PH,FPen::Alert());
        Pen.Text(FString(Man.Name).ToUpper()+TEXT(" OFFERS"),X0+20,PY+7,18,FPen::Soft());Pen.Text(Perk.Name,X0+20,PY+23,34,FPen::Alert());Pen.Text(Perk.Brief,X0+20,PY+59,21,FPen::Ink(),0,false);
        const FString Later=FString::Printf(TEXT("Win: %s   Lose: %s"),*Money(Perk.IfWon()),*Money(Perk.IfLost()));
        if(Known->Deal){Pen.Text(Known->Deal==1?TEXT("PAID"):TEXT("ON CREDIT"),X0+All-20,PY+10,34,Cash,1);if(Known->Deal==2)Pen.Text(Later,X0+All-20,PY+50,22,FPen::Warn(),1);}
        else for(int32 I=0;I<2;++I){
            const float BW=I?330:220,BX=X0+All-10-(I?330:560);const bool Can=I?Known->bCredit:Funded,Hot=Zone(BX,PY+10,BW,PH-20,201+I)&&Can;
            if(Hot){
                Preview=Current.Perk(Perk.Price,Perk.IfLost(),GS->SeatsPerTeam,C->Seat,I!=0);
                Title=I?TEXT("Pay later if approved"):TEXT("Pay now if approved");
                Hint=I?TEXT("Team pays ")+Money(Perk.IfLost())+TEXT(" on a loss"):TEXT("Your share ")+Money(Wallet-Preview.Wallet);
            }
            Pen.Box(BX,PY+10,BW,PH-20,FLinearColor(1,1,1,Can?(Hot?.3f:.15f):.05f));const FLinearColor Ink=Can?FPen::Ink():Fade(FPen::Soft(),.6f);
            Pen.Text(I?TEXT("8  PAY LATER"):TEXT("7  PAY NOW"),BX+14,PY+15,28,Ink);
            Pen.Text(I?(Can?Later:FString(TEXT("No credit this round"))):(Funded?Money(Perk.Price)+TEXT(" shared"):FString(TEXT("Need all shares"))),BX+14,PY+48,21,Can?(I?FPen::Warn():Cash):Ink);
        }
    }
    {   // Guns the team has dropped, in the gap under the main guns.
        const float PX=X0+Wide+Gap,PY=Y0+44+4*(High+6),PW=4*Wide+3*Gap;PC->PoolShown.Reset();
        for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Gun&&It->Pool==PS->Team&&PC->PoolShown.Num()<4)PC->PoolShown.Add(*It);
        Pen.Box(PX,PY,PW,High,FPen::Plate(.7f));Pen.Box(PX,PY,4,High,PC->PoolShown.Num()?Cash:Fade(FPen::Soft(),.5f));
        Pen.Text(TEXT("TEAM POOL"),PX+16,PY+7,24,FPen::Ink());Pen.Text(TEXT("G drops your gun here"),PX+16,PY+37,20,FPen::Soft(),0,false);Pen.Text(TEXT("Anyone can take one"),PX+16,PY+61,20,FPen::Soft(),0,false);
        if(!PC->PoolShown.Num())Pen.Text(TEXT("Nothing dropped yet"),PX+230,PY+36,24,Fade(FPen::Soft(),.7f),0,false);
        for(int32 I=0;I<PC->PoolShown.Num();++I){
            const uint8 Item=PC->PoolShown[I]->Site;const auto* W=Shop::Gun(Item);const float X=PX+220+I*160;const bool Hot=Zone(X,PY+8,152,High-16,500+I);
            Pen.Box(X,PY+8,152,High-16,FLinearColor(1,1,1,Hot?.2f:.08f));Pen.Frame(X,PY+8,152,High-16,Fade(Cash,Hot?1.f:.5f),2);
            if(W&&W->Icon){FCanvasTileItem Art(FVector2D(X+10,PY+42)*Pen.S,W->Icon->GetResource(),FVector2D(130,48.75f)*Pen.S,FPen::Ink());Art.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Art);}
            Pen.Text(Shop::NameOf(Item),X+10,PY+11,23,FPen::Ink());Pen.Text(TEXT("FREE"),X+142,PY+12,21,Cash,1);
        }
    }
    namespace Guide=OperatorBuyGuide;
    const uint8 Kits[]={Shop::Ak,Shop::M4,Shop::G36c};
    const uint8 TargetGun=Kits[PC->BuyGuideKit%3];
    const int32 GunPrice=Known->bBuyGuide?AOperatorMatch::PriceFor(C,TargetGun):0;
    const int32 ArmourDue=AOperatorMatch::PriceFor(C,Shop::FullArmour);
    const bool HasPrimary=C->Gun->Held(0)!=Shop::None;
    // Do not rely on a trade-in, or on an ally returning anything, to fund a gift.
    const int32 Keep=ArmourDue+(HasPrimary?0:GunPrice);
    const float MY=Y0+44+5*(High+6)+4,MW=(All-190-4*Gap)/4;int32 N=0;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        if(It->Team!=PS->Team||*It==C||!Known->Purse.IsValidIndex(It->Seat)||Known->Purse[It->Seat]<0||N>3)continue;
        const float X=X0+N++*(MW+Gap);const bool Can=Wallet>0,On=Zone(X+MW-88,MY+10,78,32,100+It->Seat);
        Pen.Box(X,MY,MW,52,FPen::Plate(.82f));Pen.Text(It->GetPlayerState()?It->GetPlayerState()->GetPlayerName().Left(10):FString(),X+12,MY+4,22,FPen::Ink());
        const auto* W=Shop::Gun(It->Gun->Held(0)!=Shop::None?It->Gun->Held(0):It->Gun->Held(1));Pen.Text(Money(Known->Purse[It->Seat]),X+12,MY+27,19,Cash);
        if(W)Pen.Text(W->DisplayName.ToString(),X+MW-96,MY+27,18,FPen::Soft(),1);
        const int32 Gift=Can?FMath::Min(Wallet,Shop::GiveStep):0;
        const bool Funds=Known->bBuyGuide&&GunPrice>0&&Known->Banned!=TargetGun&&
            It->Gun->Held(0)==Shop::None&&Guide::Helps(Wallet,Keep,Known->Purse[It->Seat],
                GunPrice+AOperatorMatch::PriceFor(*It,Shop::FullArmour),Gift);
        if(On&&Can){
            Preview=Current.Transfer(Gift);
            Title=TEXT("Give ")+Money(Gift);
            Hint=Funds?TEXT("Covers their ")+Shop::NameOf(TargetGun)+TEXT(" and armour. They choose what to buy."):
                FString(TEXT("The transfer stays in the team bank."));
        }
        const FString GiveLabel=(Funds?TEXT("FUND "):TEXT("GIVE "))+Money(Gift);
        if(Funds)Pen.Frame(X+MW-88,MY+10,78,32,Cash,2);
        Pen.Box(X+MW-88,MY+10,78,32,Can?FLinearColor(1,1,1,On?.3f:.15f):FLinearColor(1,1,1,.05f));Pen.Text(GiveLabel,X+MW-49,MY+14,Fit(GiveLabel,19,72),Can?FPen::Ink():Fade(FPen::Soft(),.6f),.5f);
    }
    const bool On=Zone(X0+All-190,MY,190,52,200);Pen.Box(X0+All-190,MY,190,52,Fade(Tint,On?1.f:.75f));Pen.Text(PS->bReady?TEXT("WAITING"):TEXT("READY   Space"),X0+All-95,MY+9,28,FPen::Ink(),.5f);
    DrawBudget();
    if(!Known->bBuyGuide)return;

    // The last 94 units replace the match vitals only while the guide is open.
    const float Top=MY+62,Left=X0+14,GoalX=X0+476,InfoX=X0+710,InfoW=All-726;
    const auto Accent=FPen::Tone(PS->Team);
    Pen.Box(X0,Top,All,94,FPen::Plate(.97f));
    Pen.Box(X0,Top,4,94,Accent);
    Pen.Text(TEXT("TEAM CALL"),Left,Top+7,20,Accent);
    Pen.Text(TEXT("Click to share   /   Again to clear"),Left+440,Top+8,18,FPen::Soft(),1,false);
    const TCHAR* Labels[]={TEXT("FULL"),TEXT("FORCE"),TEXT("LIGHT"),TEXT("ECO")};
    int32 Focus=Known->BuyCall;
    for(int32 I=0;I<4;++I){
        const float X=Left+I*112;
        const bool Chosen=Known->BuyCall==I+1,Hot=Zone(X,Top+35,104,46,Guide::ZoneBase+1+I);
        if(Hot)Focus=I+1;
        Pen.Box(X,Top+35,104,46,Chosen?Fade(Tint,.55f):Fade(FPen::Ink(),Hot?.21f:.09f));
        if(Chosen)Pen.Box(X,Top+78,104,3,Accent);
        Pen.Text(Labels[I],X+9,Top+44,22,FPen::Ink());
        Pen.Text(FString::FromInt(Known->BuyCounts[I]),X+94,Top+44,22,Chosen?FPen::Ink():Accent,1);
    }
    const bool Cycle=Zone(GoalX,Top+8,212,73,Guide::NextKit);
    Pen.Box(GoalX,Top+8,212,73,Fade(Accent,Cycle?.22f:.09f));
    Pen.Text(TEXT("NEXT BUY   /   CHANGE"),GoalX+12,Top+14,18,Accent);
    const int32 KitPrice=GunPrice+Shop::VestPrice+Shop::HelmetPrice;
    const FString KitLabel=Shop::NameOf(TargetGun)+TEXT(" + armour   ")+Money(KitPrice);
    Pen.Text(KitLabel,GoalX+12,Top+41,Fit(KitLabel,24,188),FPen::Ink());

    const int32 Seats=GS->SeatsPerTeam;
    int32 Available=Preview.Bank-Current.Bank;
    for(int32 I=0;I<Seats;++I){
        if(!Known->Purse.IsValidIndex(I)||Known->Purse[I]<0){Available=-1;break;}
        Available+=Known->Purse[I];
    }
    const bool Ends=OperatorRules::LastRoundOnLoss(GS->Round,PS->Team?GS->Orange:GS->Blue,
        PS->Team?GS->Blue:GS->Orange,ContractMatch::MaxRounds,ContractMatch::WinScore);
    const auto Outlook=Guide::Project(Preview,Available,Seats,GS->LossRow[PS->Team&1],GunPrice?KitPrice:0,
        GS->Round==ContractMatch::RoundsPerHalf,Ends,GS->Round>=ContractMatch::MaxRounds);
    const bool Changed=Preview.Bank!=Current.Bank||Preview.DebtOnLoss!=Current.DebtOnLoss||Preview.Wallet!=Wallet;
    FString Line,Detail;
    auto Colour=FPen::Ink();
    using Status=Guide::Status;
    switch(Outlook.status){
    case Status::Finished:
        Line=TEXT("A loss ends the match");Detail=TEXT("No next-round reserve needed on a loss.");break;
    case Status::Halftime:
        Line=TEXT("Halftime resets cash and gear");Detail=TEXT("Spend for this round. Nothing carries over.");break;
    case Status::Overtime:
        Line=TEXT("Overtime floor covers this set");Detail=TEXT("Before next round's services and perks.");break;
    case Status::Capped:
        Line=TEXT("The bank cap and credit block this set");Detail=TEXT("Try a cheaper target.");Colour=FPen::Warn();break;
    case Status::Short:
        Line=TEXT("Team short by ")+Money(Outlook.missing)+TEXT(" after a loss");
        Detail=Preview.DebtOnLoss?TEXT("Includes ")+Money(Preview.DebtOnLoss)+TEXT(" in credit. Check refunds or a cheaper target."):
            FString(TEXT("Check refunds or choose a cheaper target."));
        Colour=FPen::Warn();break;
    case Status::Ready:
        Line=TEXT("Team can spend ")+Money(Outlook.room)+TEXT(" more");
        Colour=Outlook.room?Cash:FPen::Alert();
        if(Focus==Guide::Full)Detail=TEXT("Full   /   Keep a primary, complete armour, then add utility.");
        else if(Focus==Guide::Force)Detail=TEXT("Force   /   Spend to win now. Exceeding the limit risks the next buy.");
        else if(Focus==Guide::Eco)Detail=TEXT("Eco   /   Keep your gear and save your cash.");
        else{
            Detail=TEXT("Your share ")+Money(Outlook.personal);
            const int32 PistolCost=AOperatorMatch::PriceFor(C,Shop::P250);
            if(!Changed&&!HasPrimary&&C->Gun->Held(1)==Shop::Free(PS->Team==GS->Attack)&&
               Known->Banned!=Shop::P250&&PistolCost>0&&Outlook.personal>=PistolCost)
                Detail+=TEXT("   /   P250 fits. Coordinate smoke and flashes.");
            else Detail+=TEXT("   /   Share with teammates before buying extras.");
        }
        break;
    default:
        Line=TEXT("Waiting for shop balances");Detail=TEXT("No money is reserved automatically.");break;
    }
#if !UE_BUILD_SHIPPING
    if(PC->HoverForCheck==202)PC->GuideGapForCheck=0;
#endif
    if(Outlook.status==Status::Short&&Preview.DebtOnLoss){
        const int32 GapAfterTwo=Guide::RecoveryGap(Preview,KitPrice,Seats,GS->LossRow[PS->Team&1],
            GS->Round,PS->Team?GS->Blue:GS->Orange,ContractMatch::RoundsPerHalf,ContractMatch::WinScore);
#if !UE_BUILD_SHIPPING
        if(PC->HoverForCheck==202&&Changed)PC->GuideGapForCheck=GapAfterTwo;
#endif
        if(GapAfterTwo>0)Detail=TEXT("Credit costs ")+Money(Preview.DebtOnLoss)+TEXT(". Even saving next round leaves ")+
            Money(GapAfterTwo)+TEXT(" short after two losses.");
    }
    const FString Basis=Changed?TEXT("PREVIEW   /   AFTER LOSS   /   BEFORE NEW EXTRAS"):
        TEXT("AFTER LOSS   /   BEFORE NEW EXTRAS");
    Pen.Text(Basis,InfoX,Top+5,Fit(Basis,17,InfoW),FPen::Soft());
    Pen.Text(Line,InfoX,Top+25,Fit(Line,29,InfoW),Colour);
    Pen.Text(Detail,InfoX,Top+60,Fit(Detail,20,InfoW,false),FPen::Ink(),0,false);
}
