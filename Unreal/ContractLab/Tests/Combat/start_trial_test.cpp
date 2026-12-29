#include "../../Source/ContractLab/Public/ContractStartTrial.h"
#include <cassert>

using namespace ContractStartTrial;
int main(){
    Launch s;
    auto accel = [&](float v, float x, bool eligible=true){
        return s.Select(5.5f,Candidate,{v,0},{x,0},550,eligible);
    };
    assert(accel(100,1)==5.5f);
    assert(accel(0,1)==6.5f && accel(350,1)==Candidate);
    assert(accel(350,-1)==5.5f && accel(-8,-1)==5.5f);
    assert(accel(0,-1)==Candidate && accel(-550,-1)==5.5f);
    assert(accel(0,1,false)==5.5f && accel(0,.5f)==5.5f);
    assert(accel(0,1)==Candidate && accel(50,0)==5.5f);
    assert(accel(0,1)==Candidate && s.Select(5.5f,Candidate,{60,0},{0,1},550,true)==5.5f);

    for(unsigned draw=0;draw<6;++draw){
        Session t;
        assert(!t.Fast() && !t.Press(Action::Switch,true));
        t.Begin(draw);
        int first=0;
        auto fill=[&](){
            t.Observe(0,550,true);
            t.Observe(550,550,false);
            t.Observe(550,550,true);
            assert(t.starts[t.side]==0);
            for(int j=0;j<Session::Required;++j){
                t.Observe(0,550,true);
                t.Observe(439,550,true);
                assert(t.starts[t.side]==j);
                t.Observe(440,550,true);
                t.Observe(550,550,true);
                assert(t.starts[t.side]==j+1);
            }
        };
        for(int n=0;n<Session::Pairs;++n){
            assert(t.side==0 && !t.Ready());
            const bool a=t.Fast();
            first+=a;
            fill();
            assert(!t.Press(Action::Prefer,true) && !t.Press(Action::Tie,true));
            assert(!t.Press(Action::Switch,false));
            assert(t.Press(Action::Switch,true) && a!=t.Fast());
            fill();
            assert(t.Ready() && !t.Press(Action::Prefer,false));
            if(!t.Fast())assert(t.Press(Action::Switch,true));
            assert(t.Press(n==0?Action::Tie:Action::Prefer,true));
        }
        assert(first==2 && t.Done() && !t.Fast() && t.faster==3 && t.ties==1);
        t.Begin(draw);
        assert(!t.Done() && !t.Ready() && t.faster==0 && t.ties==0);
        fill();
        assert(t.Press(Action::Switch,true));
        fill();
        if(t.Fast())assert(t.Press(Action::Switch,true));
        assert(t.Press(Action::Prefer,true) && t.baseline==1 && t.faster==0);
    }
}
