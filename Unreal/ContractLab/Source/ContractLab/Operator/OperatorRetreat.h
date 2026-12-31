#pragma once
#include "../Public/ContractMatchRules.h"
#include "OperatorRules.h"

// A bot-only experiment for the ordinary bomb. Never trade a possible round
// win for equipment. Assume an instant kit pickup at the device is possible.
namespace OperatorRetreat {
constexpr int Job=8;
constexpr bool CanCarry(int round,int simulated,int attackers,int defenders){
    return round>0 && round<simulated && round!=ContractMatch::RoundsPerHalf
        && !ContractMatch::MatchOver(attackers+1,defenders,round);
}
constexpr bool TooLate(double now,double fuse,double quickest,bool liveHold){
    return !liveHold && now<fuse && quickest>0 && !OperatorRules::BeforeFuse(now+quickest,fuse);
}
}
