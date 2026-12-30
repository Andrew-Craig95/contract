#include "../Source/ContractLab/Operator/OperatorPistolOpening.h"
#include "../Source/ContractLab/Operator/OperatorBuyPlan.h"
#include <cassert>
#include <iostream>

namespace BP=OperatorBuyPlan;
static BP::Input example(int bank=9500){
    BP::Input i;
    i.round=2;i.losses=1;i.bank=bank;
    for(auto& s:i.player)s={bank/5,3000,{300,300,200,700}};
    return i;
}
static void checkReserve(){
    assert(!BP::Reserve(false,3,2,3700));
    assert(!BP::Reserve(true,3,0,3700)); // won the protected round
    assert(!BP::Reserve(true,4,3,0)); // spent the reserve last round
    for(int r:{1,2,7,8,13})assert(!BP::Reserve(true,r,2,3700));
    for(int r:{3,4,5,6,9,10,11,12}){
        for(int target:{3000,3700}){
            const int floor=BP::Reserve(true,r,2,target);
            assert(floor==5*target);
            for(int surplus=0;surplus<=10000;surplus+=50){
                for(int service:{0,2500,3000,4000})for(int org:{0,2500,3000,4500,7500})for(int perk:{0,2000,3000}){
                    int bank=floor+surplus;
                    for(int price:{service,org,perk}){
                        assert(BP::CanPlan(bank,price,0));
                        const bool allowed=BP::CanPlan(bank,price,floor);
                        assert(allowed==(price<=bank-floor));
                        if(allowed)bank-=price;
                    }
                    assert(bank/5>=target);
                }
            }
        }
    }
}
static void checkPistol(){
    using Policy=BP::PistolPolicy;
    auto in=example();
    const auto light=BP::Choose(in);
    const auto eco=BP::PistolResponse(in,light,Policy::Eco);
    assert(eco.mode==BP::Mode::Eco&&eco.target==3700&&eco.spent==0&&eco.limit==0);
    for(auto& row:eco.take)for(bool item:row)assert(!item);
    in.round=3;
    assert(BP::PistolResponse(in,light,Policy::Force).spent==light.spent);
    in.round=2;in.losses=0;
    assert(BP::PistolResponse(in,light,Policy::Eco).spent==light.spent);
    for(int debt:{0,5000,7500})for(int bank=0;bank<=20000;bank+=25){
        in=example(bank);in.debt=debt;
        const auto base=BP::Choose(in);
        const auto keep=BP::PistolResponse(in,base,Policy::Reserve);
        const auto force=BP::PistolResponse(in,base,Policy::Force);
        const auto save=BP::PistolResponse(in,base,Policy::Eco);
        assert(keep.spent==base.spent&&keep.mode==base.mode&&keep.target==base.target);
        if(!base.Protected()){
            assert(force.mode==base.mode&&save.mode==base.mode);
            continue;
        }
        assert(force.mode==BP::Mode::Force&&!force.target&&!force.spent);
        assert(save.mode==BP::Mode::Eco&&!save.spent&&save.target==base.target);
        assert(OperatorRules::AfterLoss(bank,1,debt,5,false,false)>=save.target);
    }
}
static void checkOpening(){
    using OperatorPistol::Opening;
    Opening original;
    original.seed=9301;original.mark=13;
    for(int t=0;t<2;++t){
        auto& team=original.teams[t];
        team.cash=t?40000:-500;
        for(int i=0;i<4;++i)team.offers[i]=8*i+32+t;
        team.job=team.offers[2];
        team.seats[4]={10,3,75,1,1,{2,1,1,1}};
    }
    const auto wire=original.Encode();
    Opening restored;
    assert(restored.Decode(wire,9301,2));
    assert(restored.Encode()==wire&&restored.teams[0].cash==-500);
    assert(!restored.Decode(wire,9302,2)&&!restored.Decode(wire,9301,3));
    assert(!restored.Decode(wire+".0",9301,2)&&!restored.Decode(wire+".",9301,2));
    for(size_t i=0;i<wire.size();++i)assert(!restored.Decode(wire.substr(0,i),9301,2));
    for(int v:{4,15,254,256}){
        auto bad=original;bad.teams[1].seats[3].primary=v;
        assert(!restored.Decode(bad.Encode(),9301,2));
    }
    auto bad=original;bad.teams[0].seats[0].nades[2]=2;
    assert(!restored.Decode(bad.Encode(),9301,2));
    bad=original;bad.teams[0].job=2;
    assert(!restored.Decode(bad.Encode(),9301,2));
    assert(restored.Encode()==wire);
}
int main(){
    checkOpening();
    checkPistol();
    checkReserve();
    auto i=example();
    auto p=BP::Choose(i);
    assert(p.mode==BP::Mode::Light&&p.target==3700&&p.spent==2000&&p.limit==2000);
    for(auto& a:p.take)assert(a[BP::Pistol]&&!a[BP::Vest]);
    assert(p.take[2][BP::Smoke]&&p.take[3][BP::Flash]);
    i.previous=true;assert(!BP::Choose(i).Protected());
    i=example();i.them=6;assert(!BP::Choose(i).Protected());
    i=example();i.rounds=2;assert(!BP::Choose(i).Protected());
    for(int round:{1,6,7,12,13}){
        i=example();i.round=round;assert(!BP::Choose(i).Protected());
    }
    i=example(7500);assert(BP::Choose(i).mode==BP::Mode::Eco);
    i=example(4500);assert(BP::Choose(i).target==3000);
    i=example();i.debt=7500;assert(BP::Choose(i).mode==BP::Mode::Force);
    i=example();for(auto& s:i.player)s.rifleKit=700;
    assert(BP::Choose(i).mode==BP::Mode::Full);
    int cases=0,protectedCases=0;
    for(int bank=0;bank<=40000;bank+=25)for(int losses=0;losses<5;++losses)
    for(int debt:{0,5000,7500})for(int mask=0;mask<32;++mask){
        i=example(bank);i.losses=losses;i.debt=debt;
        for(int n=0;n<5;++n)if(mask&(1<<n)){
            i.player[n].rifleKit=0;
            i.player[n].cost[BP::Pistol]=i.player[n].cost[BP::Vest]=0;
        }
        ++cases;p=BP::Choose(i);
        if(!p.Protected())continue;
        ++protectedCases;
        assert(losses>0&&p.spent<=p.limit&&p.spent<=bank);
        int sum=0;
        for(int n=0;n<5;++n){
            int cart=0;
            for(int k=0;k<BP::Count;++k)if(p.take[n][k]){
                assert(i.player[n].cost[k]>0);
                cart+=i.player[n].cost[k];
            }
            assert(cart==p.bill[n]&&cart<=i.player[n].wallet);
            sum+=cart;
        }
        assert(sum==p.spent);
        int payment=losses==1?11000:13000;
        assert((bank-sum+payment-debt)/5>=p.target);
        assert(p.target==((bank+payment-debt>=18500)?3700:3000));
    }
    std::cout<<cases<<" budgets, "<<protectedCases<<" protected plans passed\n";
}
