#include "../Source/ContractLab/Public/ContractLobby.h"
#include "../Source/ContractLab/Public/ContractMatchRules.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace ContractLobby;
    static_assert(Capacity==ContractMatch::PlayersPerTeam);
    int cases=0;
    for(int a=0;a<=6;++a)for(int b=0;b<=6;++b)
    for(int ra=0;ra<=a;++ra)for(int rb=0;rb<=b;++rb){
        Room r;
        for(int i=0;i<a;++i)r.Add(0,i<ra);
        for(int i=0;i<b;++i)r.Add(1,i<rb);
        assert(r.CanSwitch(0)==(b<5));
        assert(r.CanSwitch(1)==(a<5));
        assert(!r.CanSwitch(2));
        for(bool host:{false,true})for(bool waiting:{false,true}){
            const bool ok=host&&waiting&&a>=1&&a==b&&a<=5&&a==ra&&b==rb;
            assert(r.CanStart(waiting,host)==ok);
            if(ok){
                ContractMatch::Ledger bank;
                bank.Reset(r.count[0]);
                assert(bank.bank==1450*a);
            }
            ++cases;
        }
    }
    std::cout<<"LOBBY: "<<cases<<" team size, readiness, authority and phase cases passed\n";
}
