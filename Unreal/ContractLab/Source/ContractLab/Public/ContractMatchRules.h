#pragma once
// Engine-independent authority rules. Currency is fictional match credit.
#include <algorithm>
#include "ContractWeaponMath.h"
namespace ContractMatch {
constexpr int PlayersPerTeam=5, RoundsPerHalf=6, MaxRounds=12, WinScore=7;
constexpr int PrepSeconds=18, LiveSeconds=95, SettlementSeconds=6, MatchEndSeconds=18;
struct RoundFormat {
    int prep, live, settlement, primary;
    bool shopping;
};
constexpr RoundFormat Format(bool duel){
    return duel?RoundFormat{3,40,3,2,false}:RoundFormat{PrepSeconds,LiveSeconds,SettlementSeconds,0,true};
}
constexpr int WeaponCount=6, Knife=5, PrimaryMax=4, ArmourPrice=400;
constexpr int WeaponPrice(int id){return id==1?850:id==2?1600:id==3?1700:id==4?2300:0;}
// Only an owned primary survives. A retained gun has no cash refund value.
constexpr int CarryPrimary(int primary,bool alive,bool hired,bool duel,int completed){
    return alive&&!hired&&!duel&&completed>0&&completed!=RoundsPerHalf&&completed<MaxRounds
        &&primary>0&&primary<=PrimaryMax ? primary : 0;
}
constexpr int ReservationPrice(int primary,int carried){
    return primary==carried?0:WeaponPrice(primary);
}
constexpr int GrenadePrice(int id){return id==0?250:id==1?350:id==2?350:0;}
constexpr bool CanHire(int id,int roster){return id>=0 && id<=3 && (id!=1 || roster>=2);}
constexpr int OrgPrice(int id,int players){
    int p=players<1?1:players>5?5:players;
    return id==1?1400+400*p:id==2?500+200*p:id==3?750+250*p:0;
}
constexpr float Speed(int weapon){return weapon==Knife?660.f:weapon==0?610.f:weapon==1?585.f:weapon==3?530.f:weapon==4?475.f:550.f;}
constexpr int Opening(int roster){return std::clamp(roster,1,5)*1450;}
constexpr int BankCap(int roster){return std::clamp(roster,1,5)*3000;}
constexpr int Payout(bool win,int streak,int roster){return std::clamp(roster,1,5)*(win?1250:950+std::min(streak,2)*200);}
struct Ledger {
    int bank=0,org=0,orgCost=0,losses=0,roster=1;
    bool locked=false,used=false;
    void Reset(int count){roster=std::clamp(count,1,5);bank=Opening(roster);losses=0;Begin(roster);}
    void Begin(int count){roster=std::clamp(count,1,5);org=orgCost=0;locked=used=false;bank=std::min(bank,BankCap(roster));}
    bool Change(int oldPrice,int newPrice){
        if(locked||oldPrice<0||newPrice<0)return false;
        int delta=newPrice-oldPrice;if(delta>bank)return false;
        bank=std::min(BankCap(roster),bank-delta);return true;
    }
    bool ChooseOrg(int choice){
        if(!CanHire(choice,roster)||locked)return false;
        const int price=OrgPrice(choice,roster);if(!Change(orgCost,price))return false;
        org=choice;orgCost=price;return true;
    }
    void Lock(){locked=true;}
    bool Activate(int id){if(!locked||used||org!=id||id==0)return false;used=true;return true;}
    int Settle(int result,int count){
        roster=std::clamp(count,1,5);const int before=bank;
        if(result==1)losses=0;else if(result==0)++losses;
        const int award=result<0?roster*1150:Payout(result==1,losses,roster);
        bank=std::min(BankCap(roster),bank+award);return bank-before;
    }
};
struct Inventory {
    int rounds[WeaponCount]={},reserve[WeaponCount]={};
    void Reset(){for(int i=0;i<WeaponCount;i++){auto s=ContractWeapon::Get(static_cast<ContractWeapon::Type>(i));rounds[i]=s.magazine;reserve[i]=s.reserve;}}
    void Save(int id,int mag,int spare){if(id>=0&&id<WeaponCount){rounds[id]=std::max(0,mag);reserve[id]=std::max(0,spare);}}
};
struct Site {
    float capture=0.f;
    int state=0; // 0 idle, 1 taking, 2 contested, 3 purging
    bool Step(int attackers,int defenders,float seconds){
        seconds=std::clamp(seconds,0.f,.5f);
        state=attackers>0?(defenders>0?2:1):defenders>0?3:0;
        if(state==1)capture=std::min(1.f,capture+seconds/12.f);
        else if(state==3)capture=std::max(0.f,capture-seconds/7.f);
        else if(state==0)capture=std::max(0.f,capture-seconds/35.f);
        return capture>=.9999f;
    }
};
constexpr int Attacker(int completedRounds){return completedRounds<RoundsPerHalf?0:1;}
constexpr bool MatchOver(int blue,int orange,int completed){return blue>=WinScore||orange>=WinScore||completed>=MaxRounds;}
constexpr int MatchWinner(int blue,int orange){return blue==orange?-1:blue>orange?0:1;}
// Use the same action IDs across buy and live phases. A late packet must
// never turn a pistol selection into a primary purchase at a phase boundary.
constexpr int LiveWeapon(int action,int primary,int previous){
    if(action==WeaponCount)return previous; // Q
    if(action==2)return primary; // key 1 buys the rifle or draws the owned primary
    if(action==0||action==Knife||action==primary)return action;
    return -1;
}
constexpr bool CanSwapLive(int held,int primary,int desired){return held!=desired&&(desired==0||desired==Knife||desired==primary)&&desired>=0&&desired<WeaponCount;}
}
