#include "../Source/ContractLab/Public/ContractBreach.h"
#include <cassert>
#include <iostream>
using namespace ContractBreach;
int main(){
    for(int i=0;i<2;++i){
        assert(Eligible(true,i,-1)&&!Eligible(false,i,-1));
        assert(!Eligible(true,i,i)&&Eligible(false,i,i)&&!Eligible(false,1-i,i));
        assert(!Eligible(true,-1,-1)&&!Eligible(false,-1,-1));
        Hold use;
        assert(use.Update(5,i,true,true));
        assert(!use.Update(7.9f,i,true,true)&&!use.Complete(7.99f,false,95));
        assert(use.Complete(8,false,95));
        use.Update(8,i,false,true);assert(!use.Active());
        use.Update(9,i,true,true);use.Update(11,i,true,false);assert(!use.Active());
        use.Update(13,i,true,true);use.Update(15,1-i,true,true);
        assert(!use.Complete(17.9f,false,95)&&use.Complete(18,false,95));
        use.Cancel();use.Update(92,i,true,true);assert(!use.Complete(95,false,95));
        const float fuse=100+FuseSeconds;
        use.Cancel();use.Update(130,i,true,true);assert(!use.Complete(135,true,fuse));
        use.Cancel();use.Update(129.98f,i,true,true);assert(use.Complete(135.02f,true,fuse));
        assert(Fraction(131,130,true)==.2f&&Fraction(135,130,true)==1.f);
    }
    for(int a=0;a<=5;++a)for(int d=0;d<=5;++d){
        assert(Wipe(a,d,true)==(d?Result::Ongoing:Result::Attack));
        if(!a&&d)assert(Wipe(a,d,false)==Result::Defence);
        if(a&&d)assert(Wipe(a,d,false)==Result::Ongoing);
        if(a&&!d)assert(Wipe(a,d,false)==Result::Attack);
    }
    assert(Wipe(0,0,false)==Result::Draw);
    assert(PulseGap(32)>PulseGap(11)&&PulseGap(9)>PulseGap(3));
    std::cout<<"BREACH: hold interruption, site swaps, deadlines, fuse and wipe rules passed\n";
}
