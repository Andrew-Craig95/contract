// Tools/CheckGuide.ps1: two teammates and an opponent on one server, each with a window, using the buy guide through the same
// code a mouse click runs. Also its absence in the range and in a match without the switch. Never in Shipping.
#include "OperatorBuyGuide.h"
#include "OperatorCharacter.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// The server's part: wallets that let one player fund the other, and a line whenever anything about the calls or the money changes.
void AOperatorMatch::GuideCheck(){
#if !UE_BUILD_SHIPPING
    static const bool Wanted=FParse::Param(FCommandLine::Get(),TEXT("OperatorGuideHost"));if(!Wanted)return;
    static bool Paid=false;static FString Last;auto* S=State();
    if(S->bLobby&&S->Phase==EOperatorPhase::Waiting){int32 Seated=0;EachPlayer([&](AOperatorPlayer&){++Seated;});if(Seated==3)S->bLobby=false;return;}   // Three are enough here.
    if(!Paid&&S->Phase==EOperatorPhase::Ready&&S->bLocked&&SimRounds==0&&Size==2){
        Paid=true;
        for(int32 T=0;T<2;++T){int32 People=0;EachPlayer([&](AOperatorPlayer& P){People+=P.Team==T;});if(People==2){Bank[T]=9400;Purse[T][0]=6000;Purse[T][1]=3400;}}
        ShowMoney();
    }
    FString Line=FString::Printf(TEXT("round=%d locked=%d"),S->Round,int32(S->bLocked));
    for(APlayerState* A:S->PlayerArray)if(const auto* P=Cast<AOperatorPlayer>(A);P&&P->Team>=0&&(!P->IsABot()||P->Plan.bBuyGuide)){
        const auto* C=Cast<AOperatorCharacter>(P->GetPawn());
        Line+=FString::Printf(TEXT(" [team=%d seat=%d bot=%d guide=%d call=%d counts=%d%d%d%d deal=%d request=%d purse=%d]"),P->Team,C?C->Seat%5:-1,int32(P->IsABot()),int32(P->Plan.bBuyGuide),
            P->Plan.BuyCall,P->Plan.BuyCounts[0],P->Plan.BuyCounts[1],P->Plan.BuyCounts[2],P->Plan.BuyCounts[3],Deal[P->Team],P->Plan.RequestId,C?Purse[P->Team][C->Seat%5]:-1);
    }
    Line+=FString::Printf(TEXT(" bank=%d,%d"),Bank[0],Bank[1]);
    if(Line!=Last){Last=Line;UE_LOG(LogTemp,Display,TEXT("OPERATOR_GUIDEHOST %s"),*Line);}
#endif
}

void AOperatorController::GuideTour(){
#if !UE_BUILD_SHIPPING
    static FString Does;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorGuest="),Does)&&Does.StartsWith(TEXT("guide"));if(!Wanted)return;
    static const bool Looks=FParse::Value(FCommandLine::Get(),TEXT("OperatorShots="),CheckFolder);
    static int32 Good=0,Bad=0,Step=0,Bank0=0,Wallet0=0;static bool Done=false;static float OpenAt=-1;
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();const auto* PS=GetPlayerState<AOperatorPlayer>();const auto* C=Cast<AOperatorCharacter>(GetPawn());
    if(Done||!C)return;
    const float Now=GetWorld()->GetTimeSeconds();namespace G=OperatorBuyGuide;
    auto Zones=[&]{int32 N=0;for(const auto& Z:ShopZones)N+=Z.Value>=G::ZoneBase;return N;};
    if(Does==TEXT("guide-range")){   // The range has a shop, but no team to call to and no match plan.
        if(OpenAt<0)OpenAt=Now;
        if(Step==0&&Now-OpenAt>4){Step=1;bHelp=false;bShopOpen=true;}
        else if(Step==1&&Now-OpenAt>6){
            Step=2;const bool Open=bShopOpen&&ShopZones.Num()>5,None=Zones()==0&&!(PS&&PS->Plan.bBuyGuide);Good=Open+None;Bad=2-Good;
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s range: the shop is open (%d buttons)"),Open?TEXT("PASS"):TEXT("FAIL"),ShopZones.Num());
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s range: no guide"),None?TEXT("PASS"):TEXT("FAIL"));Shoot(TEXT("range"));
        }else if(Step==2&&Now-OpenAt>7.5f){Done=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);}
        return;
    }
    if(!PS)return;
    const auto& Mine=PS->Plan;
    auto Check=[&](const TCHAR* Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s (call %d, counts %d%d%d%d, wallet %d, bank %d, deal %d, request %d, set %d)"),Ok?TEXT("PASS"):TEXT("FAIL"),Name,
        Mine.BuyCall,Mine.BuyCounts[0],Mine.BuyCounts[1],Mine.BuyCounts[2],Mine.BuyCounts[3],Mine.Wallet,Mine.Bank,Mine.Deal,Mine.RequestId,BuyGuideKit);};
    auto Finish=[&]{Done=true;ClickForCheck=-1;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);};
    auto Click=[&](int32 Zone){ClickForCheck=Zone;ShopClick();ClickForCheck=-1;};
    if(!GS||PS->Team<0)return;
    if(GS->Phase!=EOperatorPhase::Ready||!GS->bLocked||GS->bBriefing||!CanShop())return;
    if(OpenAt<0)OpenAt=GS->EndsAt;   // Everyone counts from the same moment on the server's clock.
    const float Left=OpenAt-float(GS->GetServerWorldTimeSeconds());   // 44 s of shopping.
    if(Does==TEXT("guide-off")){
        if(Step==0&&Left<40){Step=1;ServerBuyCall(G::Eco,GS->Round);}
        else if(Step==1&&Left<37){Step=2;Check(TEXT("no switch: the shop is open"),bShopOpen&&ShopZones.Num()>5);Check(TEXT("no switch: no guide, and a forced call is ignored"),!Mine.bBuyGuide&&Zones()==0&&Mine.BuyCall==0&&Mine.BuyCounts[3]==0);Shoot(TEXT("off"));}
        else if(Step==2&&Left<35)Finish();
        return;
    }
    // Who am I? Two people on my team: the lower seat is First, the other Second. Alone with a bot: the opponent.
    static int32 Part=-1,MateSeat=-1;enum{First,Second,Rival};
    if(Part<0){
        if(Left>41)return;
        int32 Mates=0;for(APlayerState* A:GS->PlayerArray)if(const auto* P=Cast<AOperatorPlayer>(A);P&&P!=PS&&P->Team==PS->Team&&!P->IsABot())++Mates;
        Part=Mates==0?Rival:C->Seat%5==0?First:Second;MateSeat=Part==First?1:0;Bank0=Mine.Bank;Wallet0=Mine.Wallet;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_GUIDEROLE %s team=%d seat=%d wallet=%d bank=%d"),Part==First?TEXT("first"):Part==Second?TEXT("second"):TEXT("rival"),PS->Team,C->Seat%5,Wallet0,Bank0);
    }
    auto Is=[&](int32 Call,int32 A,int32 B,int32 D,int32 E){return Mine.BuyCall==Call&&Mine.BuyCounts[0]==A&&Mine.BuyCounts[1]==B&&Mine.BuyCounts[2]==D&&Mine.BuyCounts[3]==E;};
    auto Money=[&]{return Part==Rival||(Mine.Bank==Bank0&&Mine.Wallet==Wallet0);};   // The rival's bot shops from the same bank.
    auto Private=[&]{for(APlayerState* A:GS->PlayerArray)if(const auto* P=Cast<AOperatorPlayer>(A);P&&P!=PS&&(P->Plan.bBuyGuide||P->Plan.BuyCall||P->Plan.BuyCounts[0]||P->Plan.BuyCounts[1]||P->Plan.BuyCounts[2]||P->Plan.BuyCounts[3]||P->Plan.Wallet))return false;return true;};
    auto Call=[&](int32 Which){Click(G::ZoneBase+Which);};
    auto Snap=[&](const TCHAR* Name){if(Looks)Shoot(Name);};
    struct FMove{float Left;TFunction<void()> Do;};const FMove Moves[]={
        {40,[&]{Check(TEXT("opens with the guide on and no calls"),Mine.bBuyGuide&&Is(0,0,0,0,0)&&bShopOpen&&Zones()==5);}},
        {39,[&]{Call(Part==First?G::Light:Part==Second?G::Force:G::Eco);}},
        {36.5f,[&]{if(Part==Rival)Check(TEXT("the opponent counts only their own call"),Is(G::Eco,0,0,0,1));else Check(TEXT("two different calls at the same moment both count"),Is(Part==First?G::Light:G::Force,0,1,1,0)&&Money());
            Check(TEXT("nobody else's plan reached this machine"),Private());Snap(TEXT("1-calls"));}},
        {35,[&]{if(Part==First)Click(G::NextKit);}},
        {34,[&]{Check(TEXT("a new set changes only the screen of whoever clicked"),BuyGuideKit==(Part==First?1:0)&&Money()&&(Part==Rival?Is(G::Eco,0,0,0,1):Is(Part==First?G::Light:G::Force,0,1,1,0)));Snap(TEXT("2-set"));}},
        {33,[&]{if(Part==Second)Call(G::Light);if(Part==First){Click(G::NextKit);Click(G::NextKit);}}},
        {31,[&]{if(Part!=Rival)Check(TEXT("changing to the same call makes two"),Is(G::Light,0,0,2,0)&&Money()&&BuyGuideKit==0);}},
        {30,[&]{if(Part==Second)Click(202);}},   // The perk on credit, which takes both of them.
        {29,[&]{if(Part!=Rival)Check(TEXT("the perk waits for a teammate"),Mine.RequestId>0&&Mine.Deal==0);else Check(TEXT("the opponent isn't asked"),Mine.RequestId==0);}},
        {28.5f,[&]{if(Part==First)Call(G::Full);}},
        {26.5f,[&]{
            if(Part==Rival)Check(TEXT("no request text reaches the opponent"),!Mine.RequestId&&Mine.RequestText.IsEmpty());
            else{
                Check(TEXT("a call doesn't approve it or move money"),Mine.RequestId>0&&Mine.Deal==0&&Money()&&Is(Part==First?G::Full:G::Light,1,0,1,0));
                Check(TEXT("only the requester sees Cancel"),Mine.RequestText.EndsWith(Part==Second?TEXT("[Y] Cancel"):TEXT("[Y] Approve")));
            }
            Snap(TEXT("3-request"));
        }},
        {25.5f,[&]{if(Part==First)Call(G::Full);}},
        {23.5f,[&]{if(Part!=Rival)Check(TEXT("clicking your own call again clears only yours"),Is(Part==First?0:G::Light,0,0,1,0)&&Money());}},
        {22.5f,[&]{if(Part!=Rival)Call(G::Eco);}},
        {20.5f,[&]{
            if(Part!=Rival)Check(TEXT("both on eco, and the request ran out unpaid"),Is(G::Eco,0,0,0,2)&&Money()&&Mine.RequestId==0&&Mine.Deal==0);
            Check(TEXT("no request text remains after timeout"),Mine.RequestText.IsEmpty());
            Snap(TEXT("4-eco"));
        }},
        {19.5f,[&]{if(Part==First)Click(100+MateSeat);}},
        {17.5f,[&]{if(Part!=Rival)Check(TEXT("FUND moves $500 and leaves the bank alone"),Mine.Wallet==Wallet0+(Part==First?-500:500)&&Mine.Bank==Bank0);Snap(TEXT("5-funded"));}},
        {16,[&]{if(Part==Second){Finish();ConsoleCommand(TEXT("quit"));}}},
        {11,[&]{if(Part==First)Check(TEXT("the teammate who left no longer counts"),Is(G::Eco,0,0,0,1));if(Part==Rival)Check(TEXT("the opponent's call never changed"),Is(G::Eco,0,0,0,1));Snap(TEXT("6-left"));}},
        {9,[&]{Finish();}}};
    if(Step<int32(UE_ARRAY_COUNT(Moves))&&Left<=Moves[Step].Left)Moves[Step++].Do();
#endif
}
