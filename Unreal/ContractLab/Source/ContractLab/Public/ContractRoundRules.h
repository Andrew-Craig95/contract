#pragma once
// Engine-independent rules of the 5v5 contract match (Operator). The server decides with these and the
// HUD predicts with the same ones. Checked by Tests/round_test.cpp.
#include <algorithm>
#include "ContractMatchRules.h"
namespace ContractRound {
constexpr int StartMoney=4000,BankMost=40000,OvertimeFloor=20000,LossBase=7000,LossStep=2000,LossSteps=3;

/** A defuse counts if it was finished by the time the bomb goes off, however late the server looks. The defenders get the tie. */
constexpr bool DefuseInTime(float since,float takes,float fuseEnds){return since+takes<=fuseEnds;}
/** A clause with a time limit. to is 0 without one. */
constexpr bool InTime(float now,float to){return to<=0||now<=to;}

constexpr bool FreshStart(int round){return round==1||round==ContractMatch::MaxRounds/2+1;}
constexpr bool Overtime(int round){return round>ContractMatch::MaxRounds;}
/** What a team starts this round with, given what the last one left. */
constexpr int OpeningBank(int round,int bank){return FreshStart(round)?StartMoney:Overtime(round)?std::max(bank,OvertimeFloor):bank;}
/** inARow counts the loss being paid for. */
constexpr int LossPay(int inARow){return LossBase+LossStep*std::min(std::max(inARow,0),LossSteps);}
/** The cap comes before the debt, so credit always costs its full price. */
constexpr int AfterRound(int bank,int pay,int owed){return std::min(BankMost,bank+pay)-owed;}
constexpr int Share(int bank,int players){return std::max(0,bank)/std::max(1,players);}
/** What each player could spend next round if this one is lost. lossesBefore doesn't count this round. */
constexpr int ShareAfterLoss(int round,int bank,int lossesBefore,int owed,int players){
    return Share(OpeningBank(round+1,AfterRound(bank,LossPay(lossesBefore+1),owed)),players);
}
/** Level after twelve, the match goes on in pairs of rounds, one attack each, until someone leads. Six extra at most. */
constexpr bool Finished(int blue,int orange,int round){
    const int extra=round-ContractMatch::MaxRounds;
    if(extra<0||(extra==0&&blue!=orange))return ContractMatch::MatchOver(blue,orange,round);
    return extra>0&&extra%2==0&&(blue!=orange||extra>=6);
}
/** Which team a new person joins, the one with fewer people, or -1 when both are full. */
constexpr int Seat(int blue,int orange,int size){return blue>=size&&orange>=size?-1:orange<blue?1:0;}
/** A smoke cloud at this age: what is drawn and what blocks sight are the same cloud. */
struct Smoke{float Radius,Height,Thick;bool Blocks;};
constexpr Smoke SmokeAt(float age,float life,float size){
    const float in=std::min(std::max(age/.9f,0.f),1.f),grown=1-(1-in)*(1-in);
    const float thick=std::min(std::max((life+1.5f-age)/1.8f,0.f),1.f),radius=size*std::max(.05f,grown);
    return {radius,20+75*grown,thick,age>=0&&grown>=.5f&&thick>=.5f};
}
/** How far from the middle it still hides somebody: the edge is thin. */
constexpr float SmokeCore=.82f;
/** TRIAL (OP-28). How fast aim comes back after moving, per second; run is the gun's run speed. Braking against the way you were going counts for
    twice as much as letting go. Set CounterStrafe to 1 for how it was: then stopping on purpose gained heavy guns nothing. */
constexpr float CounterStrafe=2;
constexpr float SettleRate(float run,bool braked){return (2.6f+2.f*std::min(std::max((run-530)/60,0.f),1.f))*(braked?CounterStrafe:1);}
/** Team bank purchases: one person decides alone, two or more need a second one. */
enum class Consent{Go,Ask,Withdraw};
constexpr Consent Agree(int people,bool sameThing,bool sameAsker){
    return people<2||(sameThing&&!sameAsker)?Consent::Go:sameThing?Consent::Withdraw:Consent::Ask;
}
}
