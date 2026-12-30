#pragma once
#include "OperatorRules.h"

// Simulation experiment. A protected buy assumes a wipe and no clause bonus.
namespace OperatorBuyPlan {
constexpr int Seats=5;
enum class Mode { Full, Force, Light, Eco };
enum Item { Pistol, Smoke, Flash, Vest, Count };
struct Seat {
    int wallet=0, rifleKit=0; // incremental kit price given retained gear
    int cost[Count]={}; // zero if held, banned or otherwise ineligible
};
struct Input {
    int round=1, rounds=12, us=0, them=0;
    int bank=0, losses=0, debt=0;
    int premium=3700, basic=3000; // full replacement per seat
    bool previous=false;
    Seat player[Seats]{};
};
struct Plan {
    Mode mode=Mode::Force;
    int target=0, limit=0, spent=0;
    int bill[Seats]={};
    bool take[Seats][Count]={};
    bool Protected() const {return mode==Mode::Light||mode==Mode::Eco;}
};

// One fresh six-round half per simulation. Keep the normal decision for
// teams that could not save, including those already forced by credit.
enum class PistolPolicy { Reserve, Force, Eco };
inline Plan PistolResponse(const Input& in,const Plan& normal,PistolPolicy policy){
    if(in.round!=2||in.losses!=1||!normal.Protected())return normal;
    if(policy==PistolPolicy::Force)return Plan{}; // normal weighted shopping
    if(policy==PistolPolicy::Eco){
        Plan eco;
        eco.mode=Mode::Eco;
        eco.target=normal.target; // same next-round planning protection
        return eco;
    }
    return normal;
}

// Only the shop immediately after a protected loss gets a cash floor.
// Carried guns do not reduce it. The experiment tests the original cash promise.
constexpr int Reserve(bool enabled,int round,int losses,int lastTargetEach){
    if(!enabled||losses<=0||round<=2||round==7||round==8||round>12)return 0;
    return Seats*lastTargetEach;
}
constexpr bool CanPlan(int bank,int price,int reserve){
    return reserve==0||bank-price>=reserve;
}

inline Plan Choose(const Input& in){
    Plan p;
    bool full=true;
    for(const auto& s:in.player)if(s.rifleKit>s.wallet)full=false;
    if(full){p.mode=Mode::Full;return p;}
    // Fixed-length simulations can play beyond the normal match end.
    if(in.round<=1||in.round==6||in.round==7||in.round>=12||in.round>=in.rounds||
       in.us>=7||in.them>=6||in.previous||in.losses<=0||in.bank>=Seats*in.basic||
       in.premium<in.basic||in.basic<=0)return p;

    const int next=OperatorRules::AfterLoss(in.bank,in.losses,in.debt,Seats,false,false);
    if(next<in.basic)return p;
    p.target=next>=in.premium?in.premium:in.basic;
    const int income=OperatorRules::AfterLoss(0,in.losses,0,1,false,false);
    const int spare=in.bank+income-in.debt-Seats*p.target;
    p.limit=spare<in.bank?spare:in.bank;
    if(p.limit<0)return Plan{};

    // Rotate grenade priority, and enforce both the team and seat budgets.
    auto distribute=[&](Item item,int maximum,int offset){
        for(int i=0;i<Seats&&maximum>0;++i){
            const int slot=(in.round+offset+i)%Seats;
            const auto& s=in.player[slot];
            const int price=s.cost[item];
            if(price<=0||p.bill[slot]+price>s.wallet||p.spent+price>p.limit)continue;
            p.take[slot][item]=true;
            p.bill[slot]+=price;p.spent+=price;
            --maximum;
        }
    };
    distribute(Pistol,Seats,0);
    distribute(Smoke,1,0);
    distribute(Flash,1,1);
    distribute(Vest,Seats,2);
    p.mode=p.spent?Mode::Light:Mode::Eco;
    return p;
}
}
