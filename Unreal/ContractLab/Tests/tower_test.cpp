#include "../Source/ContractLab/Operator/OperatorTower.h"
#include <cassert>
using namespace OperatorTower;
int main(){
    assert(!Eligible(false,1,6,false,10));
    assert(!Eligible(true,6,6,false,3));
    assert(!Eligible(true,12,6,true,3));
    assert(!Eligible(true,2,6,false,0));
    assert(Eligible(true,12,6,false,3));
    assert(Inside(130,-130,96) && !Inside(131,0,0) && !Inside(0,0,-60));
    assert(Inside(-130,129,259) && !Inside(0,0,260) && !Inside(0,-131,95));
    assert(!Call(7,7,2,true,true,0,106.099,112,104));
    assert(Call(7,7,2,true,true,0,ReadyAt(104),112,104));
    assert(!Call(7,7,2,true,true,0,ReadyAt(108),112,108));
    assert(EscapeCost(.1,0,3,false,false,0,2.1)>100);
    assert(EscapeCost(.5,.2,4,false,false,0)>100);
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
    // Miss an active cycle by a fraction and the next one will be too late.
    assert(EscapeCost(1.1,1,2,false,false,0)>EscapeCost(1.5,1.9,2,false,false,0));
    assert(EscapeCost(1.1,1,6,false,false,0)<EscapeCost(1.5,1.9,6,false,false,0));
    assert(EscapeCost(3,0,6,true,true,3200)>EscapeCost(4,0,6,true,false,3200));
    assert(EscapeCost(3,0,6,true,true,0)<EscapeCost(4,0,6,true,false,0));
    assert(CanPause(6,2.5,.75) && !CanPause(5.99,2.5,.75));
    // All cycles including the last start can close across a long frame.
    for(int start=100;start<=110;++start){
        const double close=start+Boarding;
        assert(Call(4,4,1,true,true,0,start,112));
        assert(!Board(true,true,start,close,close,112));
        assert(Board(true,true,close-.01,close,112.5,112));
        assert(!Board(false,true,start,close,112.5,112));
    }
    Claim a,b;
    assert(Board(true,true,111.99,112,113,112) && a.Issue(7,0));
    assert(Board(true,true,112,112,113,112) && b.Issue(7,1));
    assert(!a.Issue(7,0));
    assert(a.Consume(8,0,false) && !a.Consume(8,0,false));
    assert(!b.Consume(8,0,false) && !b.Consume(8,1,false));
    assert(b.Issue(8,1) && !b.Consume(9,1,true));
    assert(b.Issue(9,1) && !b.Consume(11,1,false));
}
