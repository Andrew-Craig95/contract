#include "../Source/ContractLab/Operator/OperatorRetreat.h"
#include <cassert>
#include <iostream>

int main(){
    namespace R=OperatorRetreat;
    static_assert(!R::TooLate(95,100.001,5,false)); // One millisecond left after a kit.
    static_assert(R::TooLate(95,100,5,false));      // A tie belongs to the bomb.
    static_assert(!R::TooLate(99,100,5,true));      // Still covering a viable bare hold.
    static_assert(R::TooLate(99,100,5,false));      // Interrupted.
    static_assert(!R::TooLate(100,100,5,false));
    static_assert(!R::TooLate(90,0,5,false));
    static_assert(!R::CanCarry(6,12,2,3));
    static_assert(!R::CanCarry(5,5,2,2));
    static_assert(!R::CanCarry(9,12,6,2));
    static_assert(R::CanCarry(9,12,2,6));
    static_assert(R::GuardLimit(0)==0 && R::GuardLimit(1)==0 && R::GuardLimit(2)==1);
    static_assert(R::GuardLimit(3)==1 && R::GuardLimit(4)==2 && R::GuardLimit(5)==2);
    static_assert(R::Watchable(1050,900,.5,1600));
    static_assert(!R::Watchable(1049,900,0,100));
    static_assert(!R::Watchable(1451,900,0,100));
    static_assert(!R::Watchable(1150,900,.51,400));
    static_assert(!R::Watchable(1150,900,-1,1601));
    static_assert(R::KeepHold(99.999,100) && !R::KeepHold(100,100) && !R::KeepHold(1,0));
    int checked=0;
    for(int total=1;total<=12;++total)for(int n=1;n<=total;++n)for(int a=0;a<n;++a){
        const int d=n-1-a;
        assert(R::CanCarry(n,total,a,d)==(n<total&&n!=6&&a<6&&d<7));
        ++checked;
    }
    std::cout<<"Retreat: "<<checked<<" score and carry boundaries plus fuse cases passed\n";
}
