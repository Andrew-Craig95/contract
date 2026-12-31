#include "../Source/ContractLab/Public/ContractM4Trial.h"
#include "../Source/ContractLab/Operator/OperatorShopRules.h"
#include <cassert>
#include <iostream>

using namespace ContractM4Trial;

static void Kill(Session& s,bool clean=true){
    const int hits=s.Changed()?4:5;
    for(int i=0;i<hits;++i)s.Hit(true,clean||i>0,1500);
    s.Down();
}

int main(){
    using OperatorShopRules::HitsToKill;
    static_assert(HitsToKill(33,.75f,false,true)==5);
    static_assert(HitsToKill(33,Candidate,false,true)==4);
    static_assert(HitsToKill(33*3.3f,Candidate,true,true)==2);
    static_assert(HitsToKill(33*.8f,Candidate,false,true)==5);
    static_assert(HitsToKill(33,.75f,false,false)==HitsToKill(33,Candidate,false,false));
    Session s;
    Kill(s);
    assert(!s.Active()&&!s.Switch()&&!s.Vote(false)&&!s.downs[0]);
    s.Begin(3);
    for(int test=0;test<4;test++){
        s.Hit(true,true,1500);
        s.Hit(test!=0,true,test==1?2001.f:test==2?0.f:test==3?-1.f:1000.f);
        s.Down();
        assert(!s.valid&&!s.downs[0]);
        s.Fresh();
    }
    s.Hit(true,true,LimitCm);
    assert(s.valid&&s.hits==1);
    assert(!s.Vote(false)&&s.hits==1);
    assert(s.Switch()&&s.hits==0);
    s.Down();
    assert(!s.downs[1]);
    unsigned seen=0;
    for(unsigned draw=0;draw<6;++draw){
        for(int pattern=0;pattern<81;++pattern){
            s.Begin(draw);
            seen|=1u<<s.order;
            int first=0,picks=pattern,want[3]={};
            for(int pair=0;pair<4;++pair){
                assert(!s.side&&!s.Ready()&&!s.downs[0]&&!s.downs[1]);
                const bool a=s.Changed();
                first+=a;
                Kill(s);Kill(s,false);
                assert(!s.Vote(true)&&!s.Vote(false));
                assert(s.Switch()&&s.Changed()!=a);
                Kill(s);
                assert(!s.Vote(false));
                Kill(s,false);
                assert(s.Ready()&&s.clean[0]==1&&s.clean[1]==1);
                int choice=picks%3;
                picks/=3;
                if(choice!=2&&s.Changed()!=bool(choice))assert(s.Switch());
                ++want[choice];assert(s.Vote(choice==2));
            }
            assert(first==2&&s.Done()&&!s.Active()&&!s.Changed()&&!s.Switch()&&!s.Vote(true));
            assert(s.original==want[0]&&s.alternative==want[1]&&s.ties==want[2]);
            for(int i=0;i<2;++i)assert(s.totals[i]==8&&s.torso[i]==4);
        }
    }
    assert(seen==((1u<<3)|(1u<<5)|(1u<<6)|(1u<<9)|(1u<<10)|(1u<<12)));
    std::cout<<"M4: 486 order and vote combinations, armour and reset checks passed\n";
}
