// Org Contracts (one a round, bought during the vote, no refunds after it) and Timed Clauses (a free bet on yourselves).
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRules.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace OC=OperatorContracts;

// --- Tables ----------------------------------------------------------------------------
namespace OperatorContracts {
const FOperatorOrg& Org(int32 I){
    static const FOperatorOrg All[Orgs]={
        {TEXT("Sixth Man"),TEXT("Vanguard"),TEXT("The first of you to fall comes back 6 seconds later"),{2500,4500,7500}},
        {TEXT("Intel Sweep"),TEXT("Spectre"),TEXT("Press F in the round: counts them at each site"),{2500,0,0}},
        {TEXT("Blackout"),TEXT("Grid"),TEXT("Press F in the round: 8 seconds of dusk, and their radar goes down"),{3000,0,0}}};
    return All[FMath::Clamp(I,0,Orgs-1)];
}
const TCHAR* KitName(int32 I){static const TCHAR* All[]={TEXT("Light"),TEXT("Mid"),TEXT("Full")};return All[FMath::Clamp(I,0,2)];}
const TArray<FOperatorClause>& Clauses(int32 Side){
    using enum EOperatorFeat;
    // The first three are the easy ones. A team is offered one of those and one of the rest.
    static const TArray<FOperatorClause> Attack={
        {TEXT("First Blood"),TEXT("Get the first kill of the round, within 20 seconds"),FirstKill,1,0,20,2000},
        {TEXT("Early Reader"),TEXT("Read a terminal in the first 30 seconds"),Intel,1,0,30,2000},
        {TEXT("Double Tap"),TEXT("Two kills within 8 seconds of each other"),Streak,2,0,0,2500,8},
        {TEXT("On the Dot"),TEXT("Three of you on one site between 20 and 30 seconds in"),Arrive,3,20,30,5000},
        {TEXT("Quick Work"),TEXT("Win the round inside 40 seconds"),Win,1,0,40,5000},
        {TEXT("Untouched"),TEXT("Lose nobody in the first 12 seconds"),Intact,1,0,12,4000},
        {TEXT("Marksmen"),TEXT("Two headshot kills this round"),Heads,2,0,0,4000}};
    static const TArray<FOperatorClause> Defence={
        {TEXT("First Blood"),TEXT("Get the first kill of the round, within 20 seconds"),FirstKill,1,0,20,2000},
        {TEXT("Shredder"),TEXT("Take a terminal or the drop from them in the first 45 seconds"),Intel,1,0,45,2500},
        {TEXT("Double Tap"),TEXT("Two kills within 8 seconds of each other"),Streak,2,0,0,2500,8},
        {TEXT("Closed Doors"),TEXT("Let nobody onto a site for the first 20 seconds"),Shut,1,0,20,4500},
        {TEXT("Quick Work"),TEXT("Win the round inside 30 seconds"),Win,1,0,30,5000},
        {TEXT("Untouched"),TEXT("Lose nobody in the first 12 seconds"),Intact,1,0,12,4000},
        {TEXT("Marksmen"),TEXT("Two headshot kills this round"),Heads,2,0,0,4000}};
    return Side?Defence:Attack;
}
}

// --- Org Contracts ---------------------------------------------------------------------
bool AOperatorMatch::TakeOrg(AOperatorPlayer* Who,int32 What,int32 Kit){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bBriefing||S->bLocked||Who->Team<0||What<0||What>=OC::Orgs||Kit<0||Kit>2||(What&&Kit))return false;
    const int32 T=Who->Team;auto& O=Orgs[T];
    const int32 Back=O.What==OC::None?0:OC::Org(O.What).Price[O.Kit],Price=OC::Org(What).Price[Kit];const bool Off=O.What==What&&O.Kit==Kit;
    if(!Off&&Bank[T]+Back<Price)return false;
    const FString Label=FString(Off?TEXT("Cancel "):TEXT("Book "))+OC::Org(What).Name+
        (What==OC::Vanguard?FString(TEXT(" "))+OC::KitName(Kit):FString());
    if(!Authorize(Who,10+3*What+Kit,Label,(Off?0:Price)-Back))return false;
    Bank[T]+=Back-(Off?0:Price);O.What=Off?OC::None:uint8(What);O.Kit=Off?0:uint8(Kit);
    EachPlayer([&](AOperatorPlayer& P){if(P.Team!=T)return;P.Plan.Bank=Bank[T];P.Plan.Org=O.What;P.Plan.Kit=O.Kit;
        if(&P!=Who)P.ClientNote(Off?FString::Printf(TEXT("%s cancelled %s"),*Who->GetPlayerName(),OC::Org(What).Name):FString::Printf(TEXT("%s booked %s"),*Who->GetPlayerName(),OC::Org(What).Name));});
    return true;
}
void AOperatorMatch::ShowOrg(int32 T){EachPlayer([&](AOperatorPlayer& P){if(P.Team!=T)return;P.Plan.Org=Orgs[T].What;P.Plan.Kit=Orgs[T].Kit;P.Plan.OrgState=Orgs[T].State;P.Plan.OrgAt=Orgs[T].At;});}
bool AOperatorMatch::FireOrg(int32 T){
    auto* S=State();auto& O=Orgs[T];if(S->Phase!=EOperatorPhase::Live||O.State||(O.What!=OC::Spectre&&O.What!=OC::Grid))return false;
    if(O.What==OC::Grid&&S->BlackAt>0&&S->GetServerWorldTimeSeconds()<S->BlackAt+OC::DarkFor)return false;   // Already dark. Keep it.
    O.State=1;O.At=S->GetServerWorldTimeSeconds()+2;++OrgUse[O.What][2];
    if(O.What==OC::Grid){S->BlackAt=O.At;S->BlackBy=int8(T);S->ForceNetUpdate();}
    S->MulticastSound(AOperatorState::Alert,FVector::ZeroVector);
    Tell(T,O.What==OC::Grid?TEXT("Lights out in 2 seconds"):TEXT("Counting them in 2 seconds"));
    Tell(1-T,O.What==OC::Grid?TEXT("They are cutting the power in 2 seconds"):TEXT("They are about to count who is at each site. Move!"));
    ShowOrg(T);return true;
}
bool AOperatorMatch::IsDark() const{const auto* S=State();return S&&S->Dark()>.3f;}
void AOperatorMatch::Fallen(AOperatorCharacter* Who){
    auto& O=Orgs[Who->Team];if(O.What!=OC::Vanguard||O.State||!Who->Controller)return;
    int32 Count[2];Alive(Count);if(!Count[Who->Team])return;   // Nobody left to come back to.
    O.State=1;O.At=State()->GetServerWorldTimeSeconds()+6;Returning[Who->Team]=Who->Controller;
    Tell(Who->Team,FString::Printf(TEXT("Sixth Man: %s is back in 6 seconds"),*Who->GetPlayerState()->GetPlayerName()));Tell(1-Who->Team,TEXT("Their Sixth Man is on the way"));ShowOrg(Who->Team);
}
void AOperatorMatch::Deploy(int32 T){
    auto* By=Returning[T].Get();auto* C=By?Cast<AOperatorCharacter>(By->GetPawn()):nullptr;auto* PS=By?By->GetPlayerState<AOperatorPlayer>():nullptr;
    if(!C||!PS||C->IsAlive()||PS->Team!=T)return;
    // The start furthest from anyone on the other side.
    const int32 Side=SideOf(T);const FTransform* At=nullptr;float Best=-1;
    for(const auto& P:Starts[Side]){
        float Near=1e9f;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=C&&It->IsAlive()){const float D=FVector::Dist(It->GetActorLocation(),P.GetLocation());Near=FMath::Min(Near,It->Team==T?(D<120?0:1e9f):D);}
        if(Near>Best){Best=Near;At=&P;}
    }
    using namespace OperatorArmory;const int32 Kit=Orgs[T].Kit;
    PS->Own[0]=Kit==2?uint8(Side?M4:Ak):Kit==1?uint8(Ump):None;PS->Own[1]=Kit?Free(!Side):uint8(P250);for(uint8& N:PS->Nade)N=0;
    C->Armor=Kit?100:0;C->bHelmet=Kit==2;
    // Life-specific assists and both directions of the death recap restart together.
    Hits.Remove(C);
    for(auto& Pair:Hits)Pair.Value.Remove(By);
    Hands.Remove(C);
    C->Revive(*At);C->bQuick=!Side&&HasGift(0,OC::QuickFeet);Equip(PS,C);C->bFrozen=false;C->SetUsing(false);
    const FRotator Face(0,At->Rotator().Yaw,0);By->SetControlRotation(Face);if(auto* PC=Cast<APlayerController>(By))PC->ClientSetRotation(Face);
    if(auto* B=Cast<AOperatorBot>(By))B->NewRound(!Side,Target,Side?(Target?2:0):Target?2:0,1,Level);
    const bool Was=C==Vip.Get()&&bVipDown;if(Was)bVipDown=false;
    ++OrgUse[OC::Vanguard][2];State()->MulticastSound(AOperatorState::Alert,FVector::ZeroVector);
    Tell(T,PS->GetPlayerName()+(Was?TEXT(" is back in, and still the VIP"):TEXT(" is back in")));Tell(1-T,TEXT("Their Sixth Man is in the round"));
}
void AOperatorMatch::TickOrgs(){
    auto* S=State();const float Now=S->GetServerWorldTimeSeconds();
    for(int32 T=0;T<2;++T){
        auto& O=Orgs[T];
        if(!O.State&&O.What!=OC::None&&O.What!=OC::Vanguard){   // Bots pick their moment when there is no person to do it.
            bool Human=false;EachPlayer([&](AOperatorPlayer& P){Human|=P.Team==T;});
            if(!Human&&(SideOf(T)?Alarm(false)>=0:LiveFor()>GoAt-(O.What==OC::Spectre?5:1)))FireOrg(T);
        }
        if(O.State!=1||Now<O.At)continue;
        O.State=2;
        if(O.What==OC::Vanguard)Deploy(T);
        if(O.What==OC::Spectre){
            int32 Count[2]={0,0};for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==1-T)for(int32 I=0;I<2;++I)Count[I]+=FVector::Dist2D(It->GetActorLocation(),Sites[I])<900;
            EachPlayer([&](AOperatorPlayer& P){if(P.Team==T){P.Plan.Swept[0]=uint8(Count[0]);P.Plan.Swept[1]=uint8(Count[1]);P.Plan.SweptAt=Now;}});
            if(!SideOf(T)&&!Going()&&Count[0]!=Count[1])Target=Count[0]<Count[1]?0:1;
        }
        ShowOrg(T);
    }
}

// --- Timed Clauses ---------------------------------------------------------------------
void AOperatorMatch::PickClause(AOperatorPlayer* Who,int32 I){
    auto* S=State();if(!Who||S->Phase!=EOperatorPhase::Ready||S->bBriefing||S->bLocked||Who->Team<0||I<0||I>1)return;
    Bets[Who->Team].Pick=uint8(I);ShowBet(Who->Team);
}
const FOperatorClause& AOperatorMatch::Clause(int32 T) const{return OC::Clauses(SideOf(T))[Bets[T].Offer[Bets[T].Pick&1]];}
void AOperatorMatch::ShowBet(int32 T){
    const auto& B=Bets[T];EachPlayer([&](AOperatorPlayer& P){if(P.Team!=T)return;auto& L=P.Plan;L.Clauses[0]=B.Offer[0];L.Clauses[1]=B.Offer[1];L.Clause=B.Pick;L.ClauseState=B.State;L.ClauseHave=B.Have;L.ClauseFrom=B.From;L.ClauseTo=B.To;});
}
void AOperatorMatch::StartBets(){
    for(int32 T=0;T<2;++T){
        auto& B=Bets[T];const auto& C=Clause(T);const float Now=State()->GetServerWorldTimeSeconds();
        B.State=1;B.Have=0;B.Kills.Reset();B.From=C.From>0?Now+C.From:0;B.To=C.To>0?Now+C.To:0;++BetUse[SideOf(T)][B.Offer[B.Pick]][0];ShowBet(T);
    }
}
void AOperatorMatch::SettleBet(int32 T,bool bWon){
    auto& B=Bets[T];if(B.State!=1)return;const auto& C=Clause(T);
    B.State=bWon?2:3;ShowBet(T);if(!bWon)return;
    ++BetUse[SideOf(T)][B.Offer[B.Pick]][1];const int32 Was=Bank[T];Bank[T]=FMath::Min(40000,Bank[T]+C.Pay);Economy.Clause[T]+=Bank[T]-Was;
    EachPlayer([&](AOperatorPlayer& P){if(P.Team==T)P.Plan.Bank=Bank[T];});
    Tell(T,FString::Printf(TEXT("%s done.  +$%s"),C.Name,*FText::AsNumber(C.Pay).ToString()));Tell(1-T,FString::Printf(TEXT("They pulled off %s for $%s"),C.Name,*FText::AsNumber(C.Pay).ToString()));State()->MulticastSound(AOperatorState::Money,FVector::ZeroVector);
}
void AOperatorMatch::Feat(int32 T,EOperatorFeat What){
    if(T<0||State()->Phase!=EOperatorPhase::Live)return;
    auto& B=Bets[T];const auto& C=Clause(T);if(B.State!=1||C.What!=What)return;
    if(!OperatorRules::InWindow(State()->GetServerWorldTimeSeconds(),B.From,B.To))return;
    if(++B.Have>=C.Need)SettleBet(T,true);else ShowBet(T);
}
void AOperatorMatch::BetOnKill(int32 By,int32 Down,bool bHead){
    if(State()->Phase!=EOperatorPhase::Live)return;
    const float Now=State()->GetServerWorldTimeSeconds();
    if(Down>=0&&Clause(Down).What==EOperatorFeat::Intact)
        SettleBet(Down,Now>Bets[Down].To);
    if(!OperatorRules::OpposingKill(By,Down))return;
    for(int32 T=0;T<2;++T)if(Clause(T).What==EOperatorFeat::FirstKill)
        SettleBet(T,By==T&&OperatorRules::InWindow(Now,Bets[T].From,Bets[T].To));
    if(bHead)Feat(By,EOperatorFeat::Heads);
    auto& B=Bets[By];const auto& C=Clause(By);if(B.State!=1||C.What!=EOperatorFeat::Streak)return;
    B.Kills.Add(Now);B.Kills.RemoveAll([&](float K){return Now-K>C.Span;});B.Have=uint8(B.Kills.Num());B.To=B.Kills[0]+C.Span;
    if(B.Have>=C.Need)SettleBet(By,true);else ShowBet(By);
}
void AOperatorMatch::TickBets(){
    const float Now=State()->GetServerWorldTimeSeconds();
    for(int32 T=0;T<2;++T){
        auto& B=Bets[T];if(B.State!=1)continue;const auto& C=Clause(T);using enum EOperatorFeat;
        if(C.What==Streak){if(B.Have&&Now>B.To){B.Have=0;B.To=0;B.Kills.Reset();ShowBet(T);}continue;}
        // Expire before processing an arrival observed after the deadline.
        if(B.To>0&&Now>B.To){SettleBet(T,C.What==Intact||C.What==Shut);continue;}
        if(C.What==Arrive||C.What==Shut){
            int32 On[2]={0,0};for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Controller&&It->Team==State()->Attack)for(int32 I=0;I<2;++I)On[I]+=FVector::Dist2D(It->GetActorLocation(),Sites[I])<720;
            const int32 Most=FMath::Max(On[0],On[1]);
            if(C.What==Shut&&Most){SettleBet(T,false);continue;}
            if(C.What==Arrive&&Now>=B.From){if(Most>=C.Need){SettleBet(T,true);continue;}if(B.Have!=Most){B.Have=uint8(Most);ShowBet(T);}}
        }
    }
}
void AOperatorMatch::EndBets(int32 Winner){
    const float Now=State()->GetServerWorldTimeSeconds();
    for(int32 T=0;T<2;++T){const auto& C=Clause(T);
        // Winning early settles anything that only had to last.
        const bool Lasted=C.What==EOperatorFeat::Intact||C.What==EOperatorFeat::Shut;
        SettleBet(T,(Lasted&&(Winner==T||Now>=Bets[T].To))||
                    (Winner==T&&C.What==EOperatorFeat::Win&&Now<=Bets[T].To));}
}

// --- Offers and bots, once a round -----------------------------------------------------
void AOperatorMatch::OfferOrgs(){
    for(int32 T=0;T<2;++T){
        Orgs[T]={};Returning[T]=nullptr;auto& B=Bets[T];const int32 All=OC::Clauses(SideOf(T)).Num(),Was[2]={B.Offer[0],B.Offer[1]};
        B=FBet();B.Offer[0]=uint8(FMath::RandRange(0,2));if(B.Offer[0]==Was[0])B.Offer[0]=uint8((B.Offer[0]+1)%3);
        B.Offer[1]=uint8(FMath::RandRange(3,All-1));if(B.Offer[1]==Was[1])B.Offer[1]=uint8(3+(B.Offer[1]-2)%(All-3));
        ShowOrg(T);ShowBet(T);
    }
    State()->BlackAt=0;State()->BlackBy=-1;
}
void AOperatorMatch::LockOrgs(int32 T,bool bHuman){
    auto& O=Orgs[T];
    if(!bHuman){
        Bets[T].Pick=uint8(FMath::RandRange(0,1));
        if(Bank[T]>13000&&FMath::FRand()<.5f){
            const bool Rich=Bank[T]>20000;const float Roll=FMath::FRand();
            O.What=Roll<.55f?OC::Vanguard:Roll<.8f||SideOf(T)?OC::Grid:OC::Spectre;O.Kit=O.What==OC::Vanguard?uint8(Rich?FMath::RandRange(1,2):FMath::RandRange(0,1)):0;
            const int32 Price=OC::Org(O.What).Price[O.Kit];
            if(AllowBotExpense(T,Price,TEXT("org")))Bank[T]-=Price;
            else O={};
        }
    }
    if(O.What!=OC::None)++OrgUse[O.What][0];
    ShowOrg(T);ShowBet(T);
}

// --- Dusk, on every screen -------------------------------------------------------------
float AOperatorState::Dark() const{
    if(BlackAt<=0)return 0;const float Age=float(GetServerWorldTimeSeconds())-BlackAt;
    return FMath::Clamp(Age/.35f,0.f,1.f)*FMath::Clamp((OC::DarkFor-Age)/.9f,0.f,1.f);
}
void AOperatorState::Tick(float Dt){
    Super::Tick(Dt);if(GetNetMode()==NM_DedicatedServer)return;
    const float Now=Dark();if(Now==ShownDark)return;ShownDark=Now;
    if(Lamps.IsEmpty()){
        for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It)Lamps.Add({It->GetLightComponent(),It->GetLightComponent()->Intensity,.24f});
        for(TActorIterator<ASkyLight> It(GetWorld());It;++It)Lamps.Add({It->GetLightComponent(),It->GetLightComponent()->Intensity,1.15f});
    }
    for(const auto& L:Lamps){const float V=FMath::Lerp(L.Full,L.Full*L.Low,Now);if(auto* D=Cast<UDirectionalLightComponent>(L.Light.Get()))D->SetIntensity(V);else if(auto* K=Cast<USkyLightComponent>(L.Light.Get()))K->SetIntensity(V);}
}
