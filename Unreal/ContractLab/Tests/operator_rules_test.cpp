#include "../Source/ContractLab/Operator/OperatorRules.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace OperatorRules;
    for(int size=1;size<=5;size++){
        int teams[2]={};
        for(int seat=0;seat<2*size;seat++){
            int side=AssignTeam(teams[0],teams[1],size);
            assert(side==seat%2);
            ++teams[side];assert(teams[side]<=size);
        }
        assert(AssignTeam(teams[0],teams[1],size)==-1);
        assert(AssignTeam(size,size-1,size)==1);
    }
    assert(CanWatch(-1,-1,0)&&CanWatch(-1,-1,1));
    assert(!CanWatch(-2,-1,0)&&!CanWatch(-2,-1,1));
    assert(CanWatch(-2,1,1)&&!CanWatch(-2,1,0));
    assert(CanWatch(0,-1,0)&&!CanWatch(0,-1,1));
    for(double duration : {5.,10.}){
        for(double shift : {0.001,0.05,0.1}){
            const double start = 100.-duration;
            assert(BeforeFuse(start-shift+duration,100.));
            assert(!BeforeFuse(start+shift+duration,100.));
        }
        assert(!BeforeFuse(100.,100.));
    }
    assert(!BeforeFuse(95.03+5.,100.));
    assert(BeforeFuse(110.,0.));
    for(int cut : {0,1}){
        assert(PaidSite(true,cut,1-cut)==cut);
        assert(PaidSite(true,-1,1-cut)==1-cut);
        assert(PaidSite(false,cut,1-cut)==-1);
    }
    assert(PaidSite(true,-1,-1)==-1);
    assert(InWindow(20.,20.,30.)&&InWindow(30.,20.,30.));
    assert(!InWindow(19.99,20.,30.)&&!InWindow(30.01,20.,30.));
    assert(!InWindow(20.01,0.,20.));
    assert(OpposingKill(1,0)&&OpposingKill(0,1));
    assert(!OpposingKill(-1,0)&&!OpposingKill(1,1));
    std::cout<<"OPERATOR: deadlines, opposing kills and payout site passed\n";
}
