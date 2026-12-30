#pragma once
#include "OperatorShopRules.h"

// Optional shop advice. Only player intent is sent to the host.
namespace OperatorBuyGuide {
enum Choice { Clear, Full, Force, Light, Eco };
constexpr int ZoneBase=600;
constexpr int NextKit=ZoneBase+5;
constexpr bool Valid(int choice,int requestedRound,int round){
    return choice>=Clear&&choice<=Eco&&round>0&&requestedRound==round;
}

enum class Status { Ready, Short, Capped, Halftime, Finished, Overtime, Waiting };
struct Forecast {
    Status status;
    int room=0;     // team dollars that can still be spent
    int personal=0; // proportional suggestion, not a reservation
    int missing=0;  // team shortfall
};
constexpr Forecast Project(OperatorShopRules::Budget b,int wallets,int seats,int streak,
                           int kit,bool reset,bool last,bool overtime){
    if(last)return {Status::Finished};
    if(reset)return {Status::Halftime};
    if(seats<1||seats>5||kit<=0||wallets<0||b.Wallet<0||wallets<b.Wallet||
       wallets>(b.Bank>0?b.Bank:0))return {Status::Waiting};
    const int target=kit*seats;
    if(overtime&&target<=20000)return {Status::Overtime,wallets,b.Wallet};
    const int income=OperatorRules::AfterLoss(0,streak,0,1,false,false);
    const int after=OperatorRules::AfterLoss(b.Bank,streak,b.DebtOnLoss,1,false,overtime);
    if(after<target)return {target+b.DebtOnLoss>40000?Status::Capped:Status::Short,0,0,target-after};
    const int extra=b.Bank+income-b.DebtOnLoss-target;
    const int room=wallets<extra?wallets:extra;
    return {Status::Ready,room,wallets?int((1LL*room*b.Wallet)/wallets):0};
}
// Two consecutive losses, no spending in the intervening round. Keep the
// signed bank between losses, including any debt and seat-division remainder.
// Suppress this advice if either loss ends a half or the match.
constexpr int RecoveryGap(OperatorShopRules::Budget b,int kit,int seats,int streak,int round,
                          int opponent,int half,int winScore){
    if(!b.DebtOnLoss||seats<1||seats>5||kit<=0||round<=0||round>=2*half-1||
       round==half||round+1==half||opponent+2>=winScore)return 0;
    const int raw=b.Bank+OperatorRules::AfterLoss(0,streak,0,1,false,false);
    const int first=raw>40000?40000:raw;
    const int second=OperatorRules::AfterLoss(first-b.DebtOnLoss,streak+1,0,1,false,false);
    const int gap=kit*seats-second;
    return gap>0?gap:0;
}
constexpr bool Helps(int wallet,int myCost,int otherWallet,int otherCost,int gift){
    return gift>0&&wallet-gift>=myCost&&otherWallet<otherCost&&otherWallet+gift>=otherCost;
}
}
