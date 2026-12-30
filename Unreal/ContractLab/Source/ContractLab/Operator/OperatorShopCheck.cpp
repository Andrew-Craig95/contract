// Tools/CheckShop.ps1: a connected client buys, swaps, hands back and takes from the pool, then compares what the shop said it
// would have after a loss with what it is really given. ShopCheck is the server's part, ShopTour the client's.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorShopRules.h"
#include "OperatorBuyGuide.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AOperatorMatch::ShopCheck(){
#if !UE_BUILD_SHIPPING
    using namespace OperatorArmory;
    static const bool Wanted=FParse::Param(FCommandLine::Get(),TEXT("OperatorShopHost"));if(!Wanted)return;
    static int32 Part=0,Played=0;static double At=0;
    auto* S=State();const double Now=GetWorld()->GetTimeSeconds();AOperatorPlayer* One=nullptr;
    EachPlayer([&](AOperatorPlayer& P){if(P.Team>=0&&P.GetPawn())One=&P;});
    if(!One)return;
    const int32 T=One->Team;const auto* C=Cast<AOperatorCharacter>(One->GetPawn());if(!C)return;
    if(S->Phase==EOperatorPhase::Ready&&!S->bBriefing){
        if(!S->bLocked){
            if(Part==0){Part=1;At=Now;++Played;if(Played==1)Bank[T]=17000;if(Played==3)S->Round=ContractMatch::RoundsPerHalf;ShowMoney();S->EndsAt=float(S->GetServerWorldTimeSeconds())+LockTime+1.5f;S->ForceNetUpdate();}
        }else if(Part==1){Part=2;At=Now;BotsShopAt=float(Now)+1000;}
        else if(Part==2&&Now>At+2.5){   // Only shares move here. The bank stays as it was.
            Part=3;
            if(Played<3){
                const int32 Seat=C->Seat%5,Want=Played==1?2900:2899;int32 Need=Want-Purse[T][Seat];Purse[T][Seat]=Want;
                for(int32 I=0;I<Size;++I)if(I!=Seat){const int32 Take=Need<0?Need:FMath::Min(Need,Purse[T][I]);Purse[T][I]-=Take;Need-=Take;}
                UE_LOG(LogTemp,Display,TEXT("OPERATOR_SHOPHOST round=%d wallet=%d bank=%d missing=%d"),S->Round,Want,Bank[T],Need);
            }
            if(Played==1)for(auto& B:Bots)if(auto* PS=B?B->GetPlayerState<AOperatorPlayer>():nullptr;PS&&PS->Team==T){PS->Own[0]=Fal;Equip(PS,Cast<AOperatorCharacter>(B->GetPawn()));PutInPool(PS);break;}
            ShowMoney();
        }else if(Part==3&&S->Left()<1.8f){Part=4;BotsShopAt=0;}
    }else if(S->Phase==EOperatorPhase::Live){
        if(Part!=5){Part=5;At=Now;}
        else if(Now>At+2.5)EndRound(1-T,TEXT("Scripted loss"),AOperatorState::Clock);
    }else if(S->Phase==EOperatorPhase::Over)Part=0;
#endif
}

void AOperatorController::ShopTour(){
#if !UE_BUILD_SHIPPING
    using namespace OperatorArmory;namespace OC=OperatorContracts;using FBudget=OperatorShopRules::Budget;
    static FString Does;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorGuest="),Does)&&Does==TEXT("shop");if(!Wanted)return;
    static const bool GuideCheck=FParse::Param(FCommandLine::Get(),TEXT("OperatorCheckGuide"));
    static const bool Looks=FParse::Value(FCommandLine::Get(),TEXT("OperatorShots="),CheckFolder);
    static int32 Good=0,Bad=0,Visit=0,Act=0,Bank0=0,Expected=-1,Shots=0;static bool Began=false,Locked=false,Told=false,Done=false,Asked=false;static float At=0,LockAt=0;
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();const auto* PS=GetPlayerState<AOperatorPlayer>();const auto* C=Cast<AOperatorCharacter>(GetPawn());
    if(Done||!GS||!PS||!C||PS->Team<0)return;
    const float Now=GetWorld()->GetTimeSeconds();const auto& Mine=PS->Plan;
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    if(GS->Phase==EOperatorPhase::Live){   // The same sum the screen does, from what this machine was told.
        if(LockAt>=0){LockAt=-1;At=Now;Told=false;}
        if(!Told&&Now-At>1.5f){
            Told=true;const int32 Owed=Mine.Deal==2?OC::Broker(PS->Team==GS->Attack?0:1,OC::Person(Mine.Job)).Perk.IfLost():0;
            Expected=FBudget{Mine.Wallet,Mine.Bank,Owed}.Next(GS->LossRow[PS->Team&1],GS->SeatsPerTeam,GS->Round==ContractMatch::RoundsPerHalf,GS->Round>=ContractMatch::MaxRounds);
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_SHOPLOSS round=%d bank=%d streak=%d owed=%d expected=%d"),GS->Round,Mine.Bank,GS->LossRow[PS->Team&1],Owed,Expected);
        }
    }
    if(GS->Phase!=EOperatorPhase::Ready||!GS->bLocked||GS->bBriefing){Locked=false;return;}
    if(!Locked){Locked=true;LockAt=Now;++Visit;Act=0;Began=false;Asked=false;HoverForCheck=-1;}
    // Player state goes out once a second, so the new wallet can trail the shop. The amount must be right; the wait is reported.
    if(Now-LockAt<.6f||(!Asked&&Expected>=0&&Mine.Wallet!=Expected&&Now-LockAt<2.2f))return;
    if(!Asked){
        Asked=true;
        if(GuideCheck){
            Check(TEXT("host enabled team calls"),Mine.bBuyGuide);
            Check(TEXT("new round has no carried calls"),Mine.BuyCall==0&&Mine.BuyCounts[0]==0&&
                Mine.BuyCounts[1]==0&&Mine.BuyCounts[2]==0&&Mine.BuyCounts[3]==0);
        }
        if(Expected>=0)Check(FString::Printf(TEXT("round %d: the shop said $%d after a loss, the wallet holds $%d (seen %.1f s after opening)"),GS->Round,Expected,Mine.Wallet,Now-LockAt),Mine.Wallet==Expected);
        Expected=-1;
        if(Visit>=4&&GuideCheck){At=Now;GuideGapForCheck=0;HoverForCheck=202;}
    }
    if(Visit>=4){
        if(GuideCheck){
            // Fresh $4,000 + $9,000 - $7,500 + $11,000 leaves $16,500 for five $3,700 sets.
            if(Now-At<1.f||(GuideGapForCheck!=2000&&Now-At<4.f))return;
            if(!Began){
                Check(TEXT("credit preview shows a $2,000 two-loss gap without buying"),
                    GuideGapForCheck==2000&&Mine.Bank==4000&&Mine.Wallet==800&&Mine.Deal==0);
                if(Looks)Shoot(TEXT("guide-two-loss-credit"));
                Began=true;At=Now;return;
            }
        }
        HoverForCheck=-1;Done=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);return;
    }
    const int32 Purse0=Visit==1?2900:2899;
    if(Act==0){if(Visit<3&&Mine.Wallet!=Purse0){if(Now-LockAt>6){Check(TEXT("the scripted wallet arrived"),false);Done=true;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);}return;}Bank0=Mine.Bank;Act=1;}
    auto Is=[&](uint8 Main,int32 Paid,int32 Spent){return C->Gun->Held(0)==Main&&PS->Paid[0]==Paid&&Mine.Wallet==Purse0-Spent&&Mine.Bank==Bank0-Spent;};
    struct FAct{const TCHAR* Name;TFunction<void()> Do;TFunction<bool()> Ok;bool bRefused;const TCHAR* Shot;};   // Refused: wait, then nothing may have changed.
    TArray<FAct> Acts;
    auto Do=[&](const TCHAR* Name,TFunction<void()> F,TFunction<bool()> Ok,bool bRefused=false){Acts.Add({Name,F,Ok,bRefused,nullptr});};
    auto Look=[&](const TCHAR* Shot,int32 Id){Acts.Add({Shot,[this,Id]{HoverForCheck=Id;},[]{return true;},true,Shot});};
    auto Take=[&](uint8 Item){for(int32 I=0;I<PoolShown.Num();++I)if(PoolShown[I].IsValid()&&PoolShown[I]->Site==Item){ServerPool(PoolShown[I].Get());return;}};
    const int32 FlashCost=Nade(0).Price,Most=Nade(0).Most;
    if(Visit==1){
        if(GuideCheck){
            Do(TEXT("light call shared without spending"),[&]{ServerBuyCall(OperatorBuyGuide::Light,GS->Round);},
               [&]{return Is(None,0,0)&&Mine.BuyCall==OperatorBuyGuide::Light&&Mine.BuyCounts[2]==1;});
            Look(TEXT("guide-light"),OperatorBuyGuide::ZoneBase+OperatorBuyGuide::Light);
            Do(TEXT("stale and invalid calls ignored"),[&]{
                ServerBuyCall(OperatorBuyGuide::Full,GS->Round-1);ServerBuyCall(255,GS->Round);
            },[&]{return Is(None,0,0)&&Mine.BuyCall==OperatorBuyGuide::Light&&Mine.BuyCounts[2]==1;},true);
            Do(TEXT("change call replaces the old one"),[&]{ServerBuyCall(OperatorBuyGuide::Force,GS->Round);},
               [&]{return Is(None,0,0)&&Mine.BuyCall==OperatorBuyGuide::Force&&Mine.BuyCounts[2]==0&&Mine.BuyCounts[1]==1;});
            Do(TEXT("clear removes call"),[&]{ServerBuyCall(0,GS->Round);},
               [&]{return Is(None,0,0)&&Mine.BuyCall==0&&Mine.BuyCounts[1]==0;});
            Do(TEXT("eco call placed before buying"),[&]{ServerBuyCall(OperatorBuyGuide::Eco,GS->Round);},
               [&]{return Is(None,0,0)&&Mine.BuyCall==OperatorBuyGuide::Eco&&Mine.BuyCounts[3]==1;});
        }
        Look(TEXT("buy-ak"),Ak);
        Do(TEXT("AK bought for $2,700"),[&]{ServerShop(Ak);},[&]{return Is(Ak,2700,2700);});
        Look(TEXT("swap-m4-200"),M4);
        Do(TEXT("the last $200 covers AK to M4"),[&]{ServerShop(M4);},[&]{return Is(M4,2900,2900);});
        Look(TEXT("return-m4"),M4);
        Do(TEXT("M4 to AK gives $200 back"),[&]{ServerShop(Ak);},[&]{return Is(Ak,2700,2700);});
        Do(TEXT("AK handed back for all of $2,700"),[&]{ServerShop(Ak);},[&]{return Is(None,0,0);});
        Do(TEXT("M4 bought outright"),[&]{ServerShop(M4);},[&]{return Is(M4,2900,2900);});
        Look(TEXT("pool-before"),500);
        Do(TEXT("pooled FAL taken for nothing, and the M4's receipt is gone"),[&]{Take(Fal);},[&]{return Is(Fal,0,2900);});
        Look(TEXT("pool-after"),Fal);
        Do(TEXT("a pooled gun can't be handed back for money"),[&]{ServerShop(Fal);},[&]{return Is(Fal,0,2900);},true);
        Do(TEXT("own M4 taken back out of the pool"),[&]{Take(M4);},[&]{return Is(M4,0,2900);});
        Do(TEXT("and can't be handed back for money either"),[&]{ServerShop(M4);},[&]{return Is(M4,0,2900);},true);
    }else if(Visit==2){
        Look(TEXT("carried-m4"),M4);
        Do(TEXT("a carried M4 has no refund"),[&]{ServerShop(M4);},[&]{return Is(M4,0,0);},true);
        Do(TEXT("flashes bought to the limit"),[&]{for(int32 I=C->Nades[0];I<Most;++I)ServerShop(Flash);},[&]{return C->Nades[0]==Most&&PS->NadeNew[0]==Most&&Is(M4,0,FlashCost*Most);});
        Look(TEXT("return-flashes"),Flash);
        Do(TEXT("and all handed back"),[&]{ServerShop(Flash);},[&]{return C->Nades[0]==0&&PS->NadeNew[0]==0&&Is(M4,0,0);});
        Do(TEXT("kit bought"),[&]{ServerShop(Toolkit);},[&]{return C->bKit&&PS->bKitNew&&Is(M4,0,KitPrice);});
        Do(TEXT("kit handed back"),[&]{ServerShop(Toolkit);},[&]{return !C->bKit&&!PS->bKitNew&&Is(M4,0,0);});
        Do(TEXT("AK over a carried gun costs the full $2,700"),[&]{ServerShop(Ak);},[&]{return Is(Ak,2700,2700);});
        Look(TEXT("swap-m4-short-1"),M4);
        Do(TEXT("$199 doesn't cover AK to M4"),[&]{ServerShop(M4);},[&]{return Is(Ak,2700,2700);},true);
        Do(TEXT("AK handed back: the carried M4 returns"),[&]{ServerShop(Ak);},[&]{return Is(M4,0,0);});
        Look(TEXT("pay-now"),201);
        Look(TEXT("pay-later"),202);
        Do(TEXT("perk taken on credit, nothing paid yet"),[&]{ServerPerk(true);},[&]{return Mine.Deal==2&&C->Gun->Held(0)==M4&&Mine.Wallet==Purse0;});   // The bank may move: this sends the bots shopping.
        Look(TEXT("on-credit"),P250);
    }else Look(TEXT("halftime"),P250);
    if(!Acts.IsValidIndex(Act-1)){if(!Began){Began=true;HoverForCheck=-1;ServerReady();}return;}
    const auto& A=Acts[Act-1];
    if(!Began){Began=true;At=Now;A.Do();return;}
    if(A.Shot){
        static int32 Taken=-1;const int32 Id=Visit*100+Act;
        if(Taken!=Id&&Now-At>.4f){Taken=Id;++Shots;if(Looks)Shoot(*FString::Printf(TEXT("%02d-%s"),Shots,A.Shot));}
        if(Now-At>.8f){++Act;Began=false;}
        return;
    }
    if(A.bRefused?Now-At>.7f:(A.Ok()||Now-At>2.5f)){
        Check(FString::Printf(TEXT("%s (wallet $%d, bank $%d, paid $%d)"),A.Name,Mine.Wallet,Mine.Bank,PS->Paid[0]),A.Ok());++Act;Began=false;
    }
#endif
}
