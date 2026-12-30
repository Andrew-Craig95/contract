#include "../Source/ContractLab/Operator/OperatorBuyGuide.h"
#include <cassert>
#include <iostream>
#include <initializer_list>

namespace G=OperatorBuyGuide;
using Budget=OperatorShopRules::Budget;

int main(){
    const Budget initial{1900,9500,0};
    auto show=[](Budget b){return G::Project(b,b.Bank,5,1,3700,false,false,false);};
    const auto base=show(initial);
    assert(base.status==G::Status::Ready&&base.room==2000&&base.personal==400);
    assert(show(initial.Purchase(300)).room==1700);
    assert(show(initial.Purchase(-300)).room==2300);
    assert(show(initial.Transfer(500)).room==2000&&show(initial.Transfer(500)).personal==294);
    assert(show(initial.Perk(3000,7500,5,2,false)).missing==1000);
    assert(show(initial.Perk(3000,7500,5,2,true)).missing==5500);
    assert(G::Project(initial,9500,5,1,3900,false,false,false).room==1000);
    assert(G::Project(initial,9500,5,1,3000,false,false,false).room==5500);
    assert(G::Project(initial,9500,5,1,3700,true,false,false).status==G::Status::Halftime);
    assert(G::Project(initial,9500,5,1,3700,false,true,true).status==G::Status::Finished);
    assert(G::Project(initial,9500,5,1,3700,false,false,true).status==G::Status::Overtime);
    assert(G::Project(initial,9500,0,1,3700,false,false,false).status==G::Status::Waiting);
    assert(G::Project(initial,-1,5,1,3700,false,false,false).status==G::Status::Waiting);
    assert(G::Project({8000,40000,7500},40000,5,1,7000,false,false,false).status==G::Status::Capped);
    // CheckShop's first post-halftime shop, hovering Pay Later.
    const Budget fresh{800,4000,0};
    const auto preview=fresh.Perk(3000,7500,5,0,true);
    assert(preview.Wallet==800&&preview.Bank==4000);
    assert(G::Project(preview,4000,5,0,3700,false,false,false).missing==13000);
    assert(G::RecoveryGap(preview,3700,5,0,7,3,6,7)==2000);
    assert(G::RecoveryGap(preview,3900,5,0,7,3,6,7)==3000);
    assert(G::RecoveryGap(preview,3000,5,0,7,3,6,7)==0);
    assert(G::RecoveryGap(fresh,3700,5,0,7,3,6,7)==0);
    const Budget borrowed{0,0,7500};
    assert(G::RecoveryGap(borrowed,3700,5,0,1,0,6,7)==6000);
    assert(G::RecoveryGap(borrowed,3700,5,0,5,1,6,7)==0);
    assert(G::RecoveryGap(borrowed,3700,5,0,7,5,6,7)==0);
    assert(G::RecoveryGap(borrowed,3700,5,0,11,4,6,7)==0);
    assert(G::RecoveryGap({0,-2000,7500},3700,5,0,2,1,6,7)==8000);
    assert(G::RecoveryGap({0,-9500,7500},3700,5,0,2,1,6,7)==15500);
    assert(G::Helps(1500,1000,3200,3700,500));
    assert(!G::Helps(1499,1000,3200,3700,500));
    assert(!G::Helps(1500,1000,3199,3700,500));
    assert(!G::Helps(1500,1000,3700,3700,500));
    for(int c=0;c<=4;c++)assert(G::Valid(c,3,3)&&!G::Valid(c,2,3));
    assert(!G::Valid(5,3,3)&&!G::Valid(255,3,3));
    int cases=0;
    for(int seats=1;seats<=5;++seats)for(int bank=-10000;bank<=40000;bank+=37)
    for(int kit:{3000,3700,3900})for(int debt:{0,5000,7500})for(int streak=0;streak<=3;++streak){
        const int cash=bank>0?bank/seats:0, total=cash*seats;
        const Budget b{cash,bank,debt};
        const auto answer=G::Project(b,total,seats,streak,kit,false,false,false);
        ++cases;
        if(answer.status==G::Status::Short){
            assert(b.Next(streak,seats,false,false)<kit);
            assert(answer.missing>0);
            continue;
        }
        assert(answer.status==G::Status::Ready);
        assert(answer.room>=0&&answer.room<=total&&seats*answer.personal<=answer.room);
        assert(b.Purchase(answer.room).Next(streak,seats,false,false)>=kit);
        if(answer.room<total)assert(b.Purchase(answer.room+1).Next(streak,seats,false,false)<kit);
    }
    std::cout<<"GUIDE: "<<cases<<" spending boundaries plus transfer, credit and phase cases passed\n";
}
