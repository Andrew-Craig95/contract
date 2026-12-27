#include "../Source/ContractLab/Public/ContractMatchRules.h"
#include <cassert>
#include <iostream>
#include <random>
#include "../Source/ContractLab/Public/ContractCombatRules.h"
using namespace ContractMatch;
int main(){
 static_assert(CarryPrimary(2,true,false,false,1)==2);
 static_assert(CarryPrimary(2,true,false,false,0)==0);
 static_assert(CarryPrimary(2,true,false,false,RoundsPerHalf)==0);
 static_assert(CarryPrimary(3,true,false,true,2)==0);
 static_assert(CarryPrimary(1,true,true,false,2)==0);
 static_assert(CarryPrimary(2,false,false,false,4)==0);
 for(int saved=1;saved<=PrimaryMax;++saved){
     Ledger purchases; purchases.Reset(5);
     int balance=purchases.bank;
     assert(purchases.Change(ReservationPrice(saved,saved),0)&&purchases.bank==balance);
     for(int item=1;item<=PrimaryMax;++item){
         const int cost=ReservationPrice(item,saved);
         assert(purchases.Change(0,cost));
         assert(purchases.bank==balance-(item==saved?0:WeaponPrice(item)));
         assert(purchases.Change(cost,ReservationPrice(saved,saved))&&purchases.bank==balance);
     }
 }
 for(int primary=0;primary<=PrimaryMax;++primary){
     assert(LiveWeapon(2,primary,0)==primary);
     assert(LiveWeapon(0,primary,Knife)==0);
     assert(LiveWeapon(Knife,primary,0)==Knife);
     assert(LiveWeapon(WeaponCount,primary,Knife)==Knife);
     for(int action=0;action<=WeaponCount;++action){
         int desired=LiveWeapon(action,primary,0);
         assert(desired==-1||desired==0||desired==primary||desired==Knife);
     }
 }
 constexpr auto duel=Format(true), normal=Format(false);
 static_assert(!duel.shopping && duel.primary==2 && duel.prep==3 && duel.live==40 && duel.settlement==3);
 static_assert(normal.shopping && normal.primary==0 && normal.prep==18 && normal.live==95);
 Ledger solo;solo.Reset(1);solo.bank=3000;assert(!solo.ChooseOrg(1)&&solo.bank==3000);assert(solo.ChooseOrg(2));
 Ledger team;team.Reset(5);assert(team.bank==7250);
 assert(team.Change(0,WeaponPrice(2)));assert(team.bank==5650);
 assert(team.Change(0,WeaponPrice(1)));assert(team.bank==4800);
 assert(team.ChooseOrg(1));assert(team.bank==1400);assert(!team.Change(0,WeaponPrice(4)));
 assert(team.ChooseOrg(2));assert(team.bank==3300);assert(team.ChooseOrg(1));assert(team.bank==1400);
 team.Lock();assert(!team.Change(0,0)&&!team.ChooseOrg(0));assert(!team.Activate(2));assert(team.Activate(1));assert(!team.Activate(1));
 const int previous=team.bank;team.Settle(1,5);assert(team.bank==previous+6250);team.Begin(5);assert(team.org==0&&!team.used&&team.bank==7650);
 Ledger unused;unused.Reset(5);assert(unused.ChooseOrg(1));unused.Lock();unused.Settle(1,5);unused.Begin(5);assert(unused.bank==7250-3400+6250); // unused prepaid cost not refunded
 Ledger poor;poor.Reset(5);for(int i=0;i<50;i++){poor.Begin(5);poor.Lock();poor.Settle(0,5);assert(poor.bank<=BankCap(5));}assert(Payout(false,2,5)>Payout(true,0,5));
 Site s;for(int i=0;i<20;i++)assert(!s.Step(1,0,.25f));float p=s.capture;for(int i=0;i<20;i++)s.Step(4,1,.25f);assert(s.capture==p&&s.state==2);for(int i=0;i<40;i++)s.Step(0,1,.25f);assert(s.capture==0);for(int i=0;i<47;i++)assert(!s.Step(5,0,.25f));assert(s.Step(1,0,.25f));
 assert(Attacker(0)==0&&Attacker(5)==0&&Attacker(6)==1&&Attacker(11)==1);assert(MatchOver(7,0,7)&&MatchOver(6,6,12)&&!MatchOver(6,5,11));assert(MatchWinner(6,6)==-1);
 assert(Speed(Knife)>Speed(0)&&Speed(0)>Speed(1)&&Speed(1)>Speed(2)&&Speed(2)>Speed(4));assert(CanSwapLive(2,2,Knife)&&CanSwapLive(Knife,2,2)&&!CanSwapLive(0,2,4));
 Inventory inv;inv.Reset();int initial=inv.rounds[2];inv.Save(2,initial-6,50);inv.Save(Knife,1,0);assert(inv.rounds[2]==initial-6&&inv.reserve[2]==50);inv.Save(0,0,12);assert(inv.rounds[0]==0&&inv.rounds[2]==initial-6);
 int armour=50;float dealt=ContractCombat::ApplyArmour(60.f,armour);assert(dealt<60&&armour<50);for(int i=0;i<10;i++)ContractCombat::ApplyArmour(25.f,armour);assert(armour==0&&ContractCombat::ApplyArmour(30,armour)==30);
 assert(ContractCombat::FlashStrength(100,1)>ContractCombat::FlashStrength(100,-1)*5);assert(ContractCombat::FlashStrength(1200,1)==0);assert(ContractCombat::BlastDamage(0)==82&&ContractCombat::BlastDamage(500)==0);
 std::mt19937 rng(151);for(int sim=0;sim<500;sim++){
   Ledger l;l.Reset(5);for(int round=0;round<12;round++){l.Begin(5);int prices[5]={};for(int t=0;t<60;t++){int p=rng()%5,newPrice=WeaponPrice(rng()%5),before=l.bank;bool accepted=l.Change(prices[p],newPrice);if(accepted){assert(l.bank==std::min(BankCap(5),before+prices[p]-newPrice));prices[p]=newPrice;}else assert(l.bank==before);if(t%9==0)l.ChooseOrg(rng()%4);assert(l.bank>=0&&l.bank<=BankCap(5));}l.Lock();int choice=l.org;if(choice){assert(l.Activate(choice));assert(!l.Activate(choice));}assert(!l.Change(0,1));l.Settle(rng()%2,5);assert(l.bank>=0&&l.bank<=BankCap(5));}
 }
 std::cout<<"MATCH: purchase, affordability, refunds only during prep, strict sunk Org cost, once-only activation, capped comeback income, takeover contention, side switch, loadout access passed\n";
}
