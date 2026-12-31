#pragma once
#include "../Public/ContractMatchRules.h"
#include "OperatorRules.h"

// A bot-only experiment for the ordinary bomb. Never trade a possible round
// win for equipment. Assume an instant kit pickup at the device is possible.
namespace OperatorRetreat {
constexpr int Job=8;
// Keep at least half the attack on its normal route. A lone attacker never
// abandons the ring. Angles must be at least 60 degrees apart.
constexpr int GuardLimit(int alive){return alive>=4?2:alive>=2?1:0;}
constexpr bool Watchable(double distance,double radius,double alignment,double walk){
    return distance>=radius+150 && distance<=radius+550 && alignment<=.5 && walk<=1600;
}
constexpr bool KeepHold(double finish,double fuse){
    return fuse>0 && OperatorRules::BeforeFuse(finish,fuse);
}
constexpr bool CanCarry(int round,int simulated,int attackers,int defenders){
    return round>0 && round<simulated && round!=ContractMatch::RoundsPerHalf
        && !ContractMatch::MatchOver(attackers+1,defenders,round);
}
constexpr bool TooLate(double now,double fuse,double quickest,bool liveHold){
    return !liveHold && now<fuse && quickest>0 && !OperatorRules::BeforeFuse(now+quickest,fuse);
}
}
