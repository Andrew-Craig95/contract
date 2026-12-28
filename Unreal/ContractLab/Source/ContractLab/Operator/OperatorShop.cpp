// Buying: the rules on the server, how bots spend, and the screen both sides share.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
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
void AOperatorMatch::OpenShop(){
    // The bank is split evenly. What a team can't cover, it owes, and nobody has anything to spend.
    for(int32 T=0;T<2;++T)for(int32& P:Purse[T])P=ContractRound::Share(Bank[T],Size);
    for(APlayerState* P:State()->PlayerArray)if(auto* O=Cast<AOperatorPlayer>(P)){for(int32 I=0;I<2;++I)O->Paid[I]=0;for(uint8& N:O->NadeNew)N=0;O->bKitNew=false;}
    // Bots wait a moment when there are people on their team, so the perk can come out of the bank first.
    for(int32 T=0;T<2;++T){
        Deal[T]=0;bBotsShop[T]=true;const bool Human=People(T)>0;EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Deal=0;P.Plan.Collected=0;P.Plan.bCredit=HasCredit(T);}});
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
    // Decided once for all of them. Judged one by one, those who shop last would see a bank the first have emptied.
    const int32 Even=ContractRound::Share(Bank[Team],Size);bSave[Team]=Even<1700&&Losses[Team]>0&&State()->Round%2==0;
    bBotsShop[Team]=false;for(auto& B:Bots)if(B)if(const auto* PS=B->GetPlayerState<AOperatorPlayer>();PS&&PS->Team==Team)BotShop(B);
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
        int32 Left=0;for(int32 I=0;I<Size;++I)Left+=Purse[T][I];if(Left<Perk.Price)return false;
        // Everyone puts in the same, and whoever has more covers whoever can't.
        int32 Due=Perk.Price;while(Due>0){int32 Full=0;for(int32 I=0;I<Size;++I)Full+=Purse[T][I]>0;const int32 Each=FMath::Max(1,Due/Full);for(int32 I=0;I<Size&&Due>0;++I){const int32 V=FMath::Min3(Each,Due,Purse[T][I]);Purse[T][I]-=V;Due-=V;}}
        Bank[T]-=Perk.Price;
    }
    Deal[T]=bLater?2:1;auto& Use=PerkUse[Side*4+OC::Person(Job[Side])];++Use[0];Use[2]+=bLater;
    if(!Side&&HasPerk(0,OC::LightFingers))for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team==T){It->bLight=true;It->ForceNetUpdate();}
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)P.Plan.Deal=Deal[T];});
    return true;
}
bool AOperatorMatch::TakePerk(AOperatorPlayer* Who,bool bLater){
    auto* S=State();if(!Who||Who->Team<0||S->Phase!=EOperatorPhase::Ready||!S->bLocked||!Who->GetPawn()||Deal[Who->Team])return false;
    const int32 T=Who->Team;const auto& Man=OC::Broker(SideOf(T),OC::Person(Job[SideOf(T)]));
    int32 Left=0;for(int32 I=0;I<Size;++I)Left+=Purse[T][I];if(bLater?!HasCredit(T):Left<Man.Perk.Price)return false;   // Don't ask for what can't be had.
    if(!Agreed(Who,uint8(AskPerk+bLater),FString(Man.Perk.Name)+(bLater?TEXT(" on credit"):TEXT(", paid now")),bLater?FString::Printf(TEXT("It costs $%d if you win, $%d if you lose"),Man.Perk.IfWon(),Man.Perk.IfLost()):FString::Printf(TEXT("It leaves $%d each"),ContractRound::Share(Left-Man.Perk.Price,Size)))||!Settle(T,bLater))return false;
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T&&&P!=Who)P.ClientNote(FString::Printf(TEXT("%s took %s %s"),*Who->GetPlayerName(),Man.Perk.Name,bLater?TEXT("on credit"):TEXT("and paid")));});
    SendBotsShopping(T);ShowMoney();return true;
}
void AOperatorMatch::ShowMoney(){
    EachPlayer([&](AOperatorPlayer& P){
        const auto* C=Cast<AOperatorCharacter>(P.GetPawn());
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
bool AOperatorMatch::Purchase(AOperatorPlayer* Who,uint8 Item){
    auto* S=State();auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;
    if(!C||Item>=Shop::Items||S->Phase!=EOperatorPhase::Ready||!S->bLocked||Who->Team<0||!C->IsAlive())return false;
    const int32 T=Who->Team;int32& Cash=Purse[T][C->Seat%5];const int32 Price=PriceFor(C,Item);
    auto Pay=[&](int32 V){Cash-=V;Bank[T]-=V;};
    if(Item==Shop::Toolkit){
        if(C->bKit){if(!Who->bKitNew)return false;Pay(-Shop::KitPrice);--Sold[Item];}
        else{if(Cash<Price)return false;Pay(Price);++Sold[Item];}
        C->bKit=Who->bKitNew=!C->bKit;C->ForceNetUpdate();ShowMoney();return true;
    }
    if(Item>=Shop::Flash){   // Up to the limit, then once more hands back what was bought just now.
        const int32 K=Item-Shop::Flash;uint8 &Has=Who->Nade[K],&New=Who->NadeNew[K];
        if(Has>=Shop::Nade(K).Most){if(!New)return false;Pay(-Price*New);Has-=New;Sold[Item]-=New;New=0;}
        else{if(Cash<Price)return false;Pay(Price);++Has;++New;++Sold[Item];}
        C->Nades[K]=Has;C->ForceNetUpdate();ShowMoney();return true;
    }
    if(Item>=Shop::Guns){
        if(!Price||Cash<Price)return false;
        Pay(Price);C->Armor=100;if(Item==Shop::FullArmour)C->bHelmet=true;++Sold[Item];C->ForceNetUpdate();ShowMoney();return true;
    }
    const int32 I=Shop::SlotOf(Item);
    if(Who->Own[I]==Item){   // Pressing it again hands it back, if it was bought just now.
        if(!Who->Paid[I])return false;
        Pay(-Who->Paid[I]);Who->Own[I]=Who->Before[I];Who->Paid[I]=0;--Sold[Item];Equip(Who,C);ShowMoney();return true;
    }
    if(Item==Banned[T]){Who->ClientNote(TEXT("They paid to keep that one off the market this round"));return false;}
    if(Cash+Who->Paid[I]<Price)return false;
    if(!Who->Paid[I])Who->Before[I]=Who->Own[I];else --Sold[Who->Own[I]];
    Pay(Price-Who->Paid[I]);Who->Paid[I]=Price;Who->Own[I]=Item;++Sold[Item];Equip(Who,C);ShowMoney();return true;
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
    auto* S=State();if(Who&&bLobby&&S->Phase==EOperatorPhase::Waiting){Who->bReady=true;return;}
    if(!Who||!Who->GetPawn()||S->Phase!=EOperatorPhase::Ready||(!S->bBriefing&&!S->bLocked&&Who->Plan.Mine>3))return;
    Who->bReady=true;CheckReady();
}
void AOperatorMatch::CheckReady(){   // Also while nobody presses anything: the one everybody waited for may have left.
    auto* S=State();bool All=true;int32 N=0;EachActive([&](AOperatorPlayer& P){++N;All&=P.bReady;});if(!All||!N)return;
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
        const bool Save=bSave[PS->Team];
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
    float X=0,Y=0;if((!bShopOpen&&!IsPlanning())||!GetMousePosition(X,Y))return;
    for(const auto& Z:ShopZones)if(Z.Key.IsInsideOrOn(FVector2D(X,Y))){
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
    auto* G=Leave(C,I,Feet(C)+C->GetActorForwardVector()*70+C->GetActorRightVector()*FMath::FRandRange(-35.f,35.f));G->Pool=C->Team;G->ForceNetUpdate();
    Who->Own[I]=I?Spare:uint8(Shop::None);Who->Paid[I]=0;Equip(Who,C);
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team)P.ClientNote(&P==Who?Shop::NameOf(Item)+TEXT(" is in the team pool"):Who->GetPlayerName()+TEXT(" left a free ")+Shop::NameOf(Item)+TEXT(" in the shop"));});
    return true;
}
bool AOperatorMatch::TakeFromPool(AOperatorPlayer* Who,AOperatorItem* G){
    auto* S=State();auto* C=Who?Cast<AOperatorCharacter>(Who->GetPawn()):nullptr;
    if(!C||!G||!Guns.Contains(G)||G->Pool!=Who->Team||S->Phase!=EOperatorPhase::Ready||!C->IsAlive())return false;
    const uint8 Item=G->Site;const int32 I=Shop::SlotOf(Item);if(Who->Own[I]==Item)return false;
    // What was in that hand takes its place.
    if(Who->Own[I]!=Shop::None&&!(I&&Who->Own[I]==Shop::Free(!SideOf(C->Team)))){auto* Back=Leave(C,I,FVector(G->At));Back->Pool=C->Team;Back->ForceNetUpdate();}
    Guns.Remove(G);G->Destroy();Who->Own[I]=Item;Who->Paid[I]=0;Equip(Who,C);
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==C->Team&&&P!=Who)P.ClientNote(Who->GetPlayerName()+TEXT(" took the ")+Shop::NameOf(Item));});return true;
}
void AOperatorController::ServerPool_Implementation(AOperatorItem* Gun){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->TakeFromPool(GetPlayerState<AOperatorPlayer>(),Gun);}

// --- Screen ----------------------------------------------------------------------------
/** Shots to take someone down up close, worked out the way TakeDamage does it. */
static int32 ShotsToKill(const UOperatorWeaponData& W,float Zone,bool bArmoured){
    float Health=100,Plate=bArmoured?100:0;int32 N=0;
    while(Health>0&&N<30){float D=W.DamageAt(0,Zone);if(Plate>0){const float In=D*W.Pierce;if(Zone<=1)Plate=FMath::FloorToFloat(FMath::Max(0.f,Plate-(D-In)*.6f));D=In;}Health-=D;++N;}
    return N;
}
void AOperatorHUD::DrawShop(const FOperatorPen& Pen,AOperatorController* PC,const AOperatorState* GS){
    using FPen=FOperatorPen;const FLinearColor Cash(.42f,.92f,.52f);
    auto Fade=[](FLinearColor C,float A){C.A*=A;return C;};auto Money=[](int32 V){return (V<0?TEXT("-$"):TEXT("$"))+FText::AsNumber(FMath::Abs(V)).ToString();};
    const auto* C=Cast<AOperatorCharacter>(PC->GetPawn());if(!C)return;
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const auto* Known=PS&&GS?&PS->Plan:nullptr;const int32 Wallet=Known?Known->Wallet:99999;
    const FLinearColor Tint=GS?FPen::Team(PS->Team):FPen::Ink();
    const float Gap=10,Wide=206,High=106,All=6*Wide+5*Gap,X0=Pen.W/2-All/2+(GS?92:0),Y0=300;
    FVector2D Mouse(-1,-1);{float MX=0,MY=0;if(PC->GetMousePosition(MX,MY))Mouse=FVector2D(MX,MY)/Pen.S;}
    PC->ShopZones.Reset();
    auto Zone=[&](float X,float Y,float W,float H,int32 Id){PC->ShopZones.Add({FBox2D(FVector2D(X,Y)*Pen.S,FVector2D(X+W,Y+H)*Pen.S),Id});return Mouse.X>=X&&Mouse.X<=X+W&&Mouse.Y>=Y&&Mouse.Y<=Y+H;};
    Pen.Box(X0,Y0-92,All,78,FPen::Plate(.86f));Pen.Box(X0,Y0-92,All,4,Tint);
    Pen.Text(TEXT("BUY"),X0+20,Y0-90,64,Tint);
    Pen.Text(GS?TEXT("Your share of the team bank"):TEXT("Everything is free at the range"),X0+130,Y0-80,30,FPen::Ink());
    Pen.Text(TEXT("Click, or press a column then a row. Again hands it back. B closes."),X0+130,Y0-47,23,FPen::Soft(),0,false);
    const int32 Seats=GS?GS->Size:5;
    if(Known){Pen.Text(TEXT("YOU HAVE"),X0+All-20,Y0-86,18,FPen::Soft(),1);Pen.Text(Money(Wallet),X0+All-20,Y0-70,46,Cash,1);
        Pen.Text(Known->Bank<0?TEXT("TEAM OWES"):TEXT("TEAM BANK"),X0+All-190,Y0-86,18,FPen::Soft(),1);Pen.Text(Money(FMath::Abs(Known->Bank)),X0+All-190,Y0-70,46,Known->Bank<0?FPen::Warn():FPen::Ink(),1);
        // What a loss would leave, so nobody spends the next round by accident.
        const bool Reset=ContractRound::FreshStart(GS->Round+1),Last=ContractRound::Finished(GS->Blue+(PS->Team==1),GS->Orange+(PS->Team==0),GS->Round);const int32 Owed=Known->Deal==2&&Known->Job!=OC::None?OC::Broker(PS->Team==GS->Attack?0:1,OC::Person(Known->Job)).Perk.IfLost():0;
        const int32 Next=ContractRound::ShareAfterLoss(GS->Round,Known->Bank,GS->LossRow[PS->Team&1],Owed,Seats);
        Pen.Text(TEXT("IF YOU LOSE, NEXT ROUND"),X0+All-370,Y0-86,18,FPen::Soft(),1);Pen.Text(Last?FString(TEXT("Match over")):Reset?FString(TEXT("Fresh start")):Money(Next)+TEXT(" each"),X0+All-370,Y0-66,34,FPen::Ink(),1);}
    int32 Over=-1;
    for(int32 K=0;K<Shop::Columns;++K){
        const auto& Col=Shop::Column(K);const float X=X0+K*(Wide+Gap);const bool Picked=PC->ShopColumn==K;
        Pen.Box(X,Y0,Wide,38,Picked?Fade(Tint,.8f):FPen::Plate(.86f));Pen.Text(FString::FromInt(K+1),X+18,Y0+3,28,FPen::Ink(),.5f);Pen.Text(Col.Name,X+38,Y0+3,28,FPen::Ink());
        for(int32 R=0;R<Col.Num;++R){
            const uint8 Item=uint8(Col.First+R);const float Y=Y0+44+R*(High+6);const bool Gear=Item>=Shop::Guns;const auto* W=Gear?nullptr:Shop::Gun(Item);
            const int32 Price=AOperatorMatch::PriceFor(C,Item);const int32 Kind=Item==Shop::Toolkit?-1:int32(Item)-Shop::Flash,Count=Kind>=0?C->Nades[Kind]:0;const bool Own=Kind>=0?Count>=Shop::Nade(Kind).Most:Gear?!Price:C->Gun->Held(Shop::SlotOf(Item))==Item,Ban=Known&&Known->Banned==Item&&!Own;
            const bool Can=!Ban&&(Own||Wallet>=Price),On=Zone(X,Y,Wide,High,Item);if(On)Over=Item;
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
            Pen.Text(Shop::NameOf(Item),X+12,Y+5,Gear?25:28,Ink);
            Pen.Text(Ban?FString(TEXT("BANNED")):Own?FString(TEXT("YOURS")):GS?Money(Price):FString(),X+Wide-12,Y+7,25,Ban||!Can?FPen::Warn():Cash,1);
        }
    }
    // What the one under the mouse is for.
    const float DX=X0+3*(Wide+Gap),DY=Y0+44+2*(High+6)+6,DW=2*Wide+Gap;
    Pen.Box(DX,DY,DW,218,FLinearColor(.055f,.072f,.088f,.96f));Pen.Box(DX,DY,DW,3,Tint);
    const uint8 Shown=Over>=0?uint8(Over):C->Gun->Held(C->Gun->IsBlade()?(C->Gun->HasMain()?0:1):C->Gun->InHand());
    if(const auto* W=Over<Shop::Guns?Shop::Gun(Shown):nullptr){
        Pen.Text(W->DisplayName.ToString(),DX+16,DY+8,34,FPen::Ink());Pen.Text(W->Pitch.ToString(),DX+16,DY+45,23,FPen::Alert(),0,false);
        auto Shots=[&](float Zone,const TCHAR* Worn){const int32 A=ShotsToKill(*W,Zone,false),B=ShotsToKill(*W,Zone,true);return FString::Printf(TEXT("%d shot%s"),A,A>1?TEXT("s"):TEXT(""))+(B==A?FString(TEXT(", armour or not")):FString::Printf(TEXT(", %d through a %s"),B,Worn));};
        const TPair<const TCHAR*,FString> Facts[]={{TEXT("KILLS, BODY"),Shots(1,TEXT("vest"))},{TEXT("KILLS, HEAD"),Shots(W->HeadScale,TEXT("helmet"))},{TEXT("FIRES"),FString::Printf(TEXT("%.1f a second%s"),W->RoundsPerMinute/60,W->bAutomatic?TEXT(", automatic"):TEXT(""))},
            {TEXT("ROUNDS"),FString::Printf(TEXT("%d, with %d spare"),W->Magazine,W->Reserve)},{TEXT("RUN SPEED"),FString::Printf(TEXT("%.1f m/s"),W->RunSpeed/100)}};
        for(int32 I=0;I<5;++I){Pen.Text(Facts[I].Key,DX+16,DY+80+I*26,20,FPen::Soft());Pen.Text(Facts[I].Value,DX+150,DY+77+I*26,24,FPen::Ink());}
    }else if(Over==Shop::Toolkit){
        const bool Defends=GS&&PS->Team!=GS->Attack;Pen.Text(TEXT("Kit"),DX+16,DY+8,34,FPen::Ink());Pen.Text(TEXT("Helps with every objective, on both sides"),DX+16,DY+45,23,FPen::Alert(),0,false);
        static const TCHAR* Say[2][3]={{TEXT("Plant, lift, cut and read much faster. Holds fill 25% faster"),TEXT("Carry a trophy with less weight on you"),TEXT("Hit list: shows you the defenders on that site")},{TEXT("Defuse, fix fuse boxes and take intel twice as fast"),TEXT("Take back a held site twice as fast, reach trophies further"),TEXT("Hit list: the first of you to fall with one doesn't count")}};
        for(int32 I=0;I<3;++I)Pen.Text(Say[Defends][I],DX+16,DY+80+I*26,21,FPen::Ink(),0,false);
        Pen.Text(TEXT("Dropped when you fall. Anyone can take it."),DX+16,DY+170,21,FPen::Soft(),0,false);
    }else if(Over>=Shop::Flash){
        const auto& N=Shop::Nade(Over-Shop::Flash);Pen.Text(N.Name,DX+16,DY+8,34,FPen::Ink());Pen.Text(N.Brief,DX+16,DY+45,22,FPen::Alert(),0,false);
        Pen.Text(FString::Printf(TEXT("%s takes it out and shows where it will go."),N.Key),DX+16,DY+84,22,FPen::Ink(),0,false);Pen.Text(TEXT("Left mouse throws it, right mouse lobs it short."),DX+16,DY+110,22,FPen::Soft(),0,false);
    }else if(Over>=Shop::Guns){
        Pen.Text(Over==Shop::Vest?TEXT("Vest"):TEXT("Vest + helmet"),DX+16,DY+8,34,FPen::Ink());
        Pen.Text(Over==Shop::Vest?TEXT("Body and arm shots do less"):TEXT("Head shots too, though the AK, Deagle and"),DX+16,DY+45,23,FPen::Alert(),0,false);
        if(Over!=Shop::Vest)Pen.Text(TEXT("other big rounds still kill"),DX+16,DY+70,23,FPen::Alert(),0,false);
        Pen.Text(TEXT("Wears down with every hit. Yours to keep while you live."),DX+16,DY+104,22,FPen::Soft(),0,false);
    }
    if(!Known)return;
    // The contract person's offer, above the shop.
    if(Known->Job!=OC::None){
        const int32 Side=PS->Team==GS->Attack?0:1;const auto& Man=OC::Broker(Side,OC::Person(Known->Job));const auto& Perk=Man.Perk;const float PY=Y0-190,PH=88;
        int32 Pool=0;for(int32 V:Known->Purse)Pool+=FMath::Max(0,V);
        Pen.Box(X0,PY,All,PH,FPen::Plate(.86f));Pen.Box(X0,PY,4,PH,FPen::Alert());
        {const bool Mine=Known->AskedBy==PS->GetPlayerName();
            if(Known->Asked>=AOperatorMatch::AskPerk&&Known->Asked!=AOperatorMatch::NoAsk)Pen.Text((Mine?FString(TEXT("YOU WANT TO ")):Known->AskedBy.ToUpper()+TEXT(" WANTS TO "))+(Known->Asked==AOperatorMatch::AskPerk?TEXT("PAY NOW. "):TEXT("PAY LATER. "))+(Mine?TEXT("SOMEONE ELSE HAS TO AGREE"):TEXT("CLICK IT TO AGREE")),X0+20,PY+5,21,FPen::Alert());
            else Pen.Text(FString(Man.Name).ToUpper()+TEXT(" OFFERS"),X0+20,PY+7,18,FPen::Soft());}
        Pen.Text(Perk.Name,X0+20,PY+23,34,FPen::Alert());Pen.Text(Perk.Brief,X0+20,PY+59,21,FPen::Ink(),0,false);
        const FString Later=FString::Printf(TEXT("Win: %s   Lose: %s"),*Money(Perk.IfWon()),*Money(Perk.IfLost()));
        if(Known->Deal){Pen.Text(Known->Deal==1?TEXT("PAID"):TEXT("ON CREDIT"),X0+All-20,PY+10,34,Cash,1);if(Known->Deal==2)Pen.Text(Later,X0+All-20,PY+50,22,FPen::Warn(),1);}
        else for(int32 I=0;I<2;++I){
            const float BW=I?330:220,BX=X0+All-10-(I?330:560);const bool Can=I?Known->bCredit:Pool>=Perk.Price,Hot=Zone(BX,PY+10,BW,PH-20,201+I)&&Can;
            Pen.Box(BX,PY+10,BW,PH-20,FLinearColor(1,1,1,Can?(Hot?.3f:.15f):.05f));if(Known->Asked==AOperatorMatch::AskPerk+I)Pen.Frame(BX,PY+10,BW,PH-20,FPen::Alert(),3);const FLinearColor Ink=Can?FPen::Ink():Fade(FPen::Soft(),.6f);
            Pen.Text(I?TEXT("8  PAY LATER"):TEXT("7  PAY NOW"),BX+14,PY+15,28,Ink);
            Pen.Text(I?(Can?Later:FString(TEXT("No credit this round"))):Money(Perk.Price)+TEXT(" from the bank"),BX+14,PY+48,21,Can?(I?FPen::Warn():Cash):Ink);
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
    const float MY=Y0+44+5*(High+6)+4,MW=(All-190-4*Gap)/4;int32 N=0;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        if(It->Team!=PS->Team||*It==C||!Known->Purse.IsValidIndex(It->Seat)||Known->Purse[It->Seat]<0||N>3)continue;
        const float X=X0+N++*(MW+Gap);const bool Can=Wallet>0,On=Zone(X+MW-88,MY+10,78,32,100+It->Seat);
        Pen.Box(X,MY,MW,52,FPen::Plate(.82f));Pen.Text(It->GetPlayerState()?It->GetPlayerState()->GetPlayerName().Left(10):FString(),X+12,MY+4,22,FPen::Ink());
        const auto* W=Shop::Gun(It->Gun->Held(0)!=Shop::None?It->Gun->Held(0):It->Gun->Held(1));Pen.Text(Money(Known->Purse[It->Seat]),X+12,MY+27,19,Cash);
        if(W)Pen.Text(W->DisplayName.ToString(),X+MW-96,MY+27,18,FPen::Soft(),1);
        Pen.Box(X+MW-88,MY+10,78,32,Can?FLinearColor(1,1,1,On?.3f:.15f):FLinearColor(1,1,1,.05f));Pen.Text(TEXT("GIVE $500"),X+MW-49,MY+14,19,Can?FPen::Ink():Fade(FPen::Soft(),.6f),.5f);
    }
    const bool On=Zone(X0+All-190,MY,190,52,200);Pen.Box(X0+All-190,MY,190,52,Fade(Tint,On?1.f:.75f));Pen.Text(PS->bReady?TEXT("WAITING"):TEXT("READY  Space"),X0+All-95,MY+10,PS->bReady?34:30,FPen::Ink(),.5f);
}
