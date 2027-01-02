#include "../Source/ContractLab/Operator/OperatorTower.h"
#include <cassert>
using namespace OperatorTower;
int main(){
    assert(!Eligible(false,1,6,false,10));
    assert(!Eligible(true,6,6,false,3));
    assert(!Eligible(true,12,6,true,3));
    assert(!Eligible(true,2,6,false,0));
    assert(Eligible(true,12,6,false,3));
    assert(Inside(90,120,50) && !Inside(91,120,0) && !Inside(0,0,-51));
    assert(Call(7,7,2,true,true,0,110,112));
    assert(!Call(7,7,2,true,true,0,110.001,112));
    assert(!Call(7,6,2,true,true,0,105,112));
    assert(!Call(7,7,3,true,true,0,105,112));
    assert(!Call(7,7,0,false,true,0,105,112));
    assert(!Call(7,7,0,true,false,0,105,112));
    assert(!Call(7,7,0,true,true,106,105,112));
    assert(!Due(0,109,112) && !Due(112,112,112) && Due(112,112.01,112));
    assert(!Due(112.01,114,112));
    assert(!Board(true,false,112,112,113,112));
    assert(!Board(false,true,112,112,113,112));
    assert(!Board(true,true,112.1,112,113,112));
    assert(!Board(true,true,109,112,113,112));
    Claim a,b;
    assert(Board(true,true,111.99,112,113,112) && a.Issue(7,0));
    assert(Board(true,true,112,112,113,112) && b.Issue(7,1));
    assert(!a.Issue(7,0));
    assert(a.Consume(8,0,false) && !a.Consume(8,0,false));
    assert(!b.Consume(8,0,false) && !b.Consume(8,1,false));
    assert(b.Issue(8,1) && !b.Consume(9,1,true));
    assert(b.Issue(9,1) && !b.Consume(11,1,false));
}
