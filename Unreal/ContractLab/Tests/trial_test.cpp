#include "../Source/ContractLab/Public/ContractTrial.h"
#include <cassert>
#include <iostream>
using namespace ContractTrial;
int main(){
    Hop hops;
    hops.Land(540,0); // Walking off an edge is not a jump.
    assert(hops.chain==0);
    hops.Jump(550,1);hops.Land(640,1.7f);
    assert(hops.gain==90&&hops.chain==1);
    hops.Jump(630,1.72f);hops.Land(670,2.42f);
    assert(hops.chain==2);
    hops.Jump(460,2.44f);hops.Land(610,3.12f);
    assert(hops.chain==1&&hops.best==2);
    hops.Jump(610,3.4f);assert(hops.chain==1);
    Range drill;
    drill.Reset(2);
    drill.Down(true);
    assert(drill.cleared==0);
    drill.Fire(2970,9);
    for(int i=0;i<5;++i){
        drill.Fire(2970,10+i);
        drill.Down(i%2==0);
    }
    assert(drill.shots==6&&drill.cleared==5&&drill.heads==3);
    assert(drill.state==State::Finished&&drill.elapsed==5&&drill.best[2]==5);
    drill.Reset(1);
    assert(drill.best[1]==0&&drill.best[2]==5);
    drill.Fire(3000,10);
    drill.Update(3101,11);drill.Down(true);
    assert(drill.state==State::Missed&&drill.cleared==0);
    drill.Reset(2);drill.Fire(3200,12);
    assert(drill.state==State::Missed);
    Timer timer;
    for(int fps:{30,60,144,360}){
        timer.Reset();
        for(int frame=0;frame<fps*13;++frame){
            float t=float(frame)/fps;
            timer.Sample(-3950+660*t,-1450,0,true,t);
        }
        assert(timer.state==State::Finished);
        assert(std::abs(timer.elapsed-7000.f/660)<.001f);
    }
    timer.Sample(-3700,-200,30,true,0);
    timer.Sample(-3400,-200,110,true,1);
    timer.Sample(-2300,-200,0,true,3);
    assert(timer.state==State::Missed && timer.best[1]==0);
    timer.Sample(-3700,-200,30,true,4);
    timer.Sample(-3400,-200,110,true,5);
    timer.Sample(2600,-200,140,false,15);
    assert(timer.state==State::Running);
    timer.Sample(2870,-200,110,true,15.5);
    assert(timer.state==State::Finished && timer.best[1]>0);
    timer.Reset();
    timer.Sample(2900,-200,110,true,16);
    assert(timer.state==State::Waiting&&timer.best[0]>0&&timer.best[1]>0);
    timer.Sample(-3700,-1450,0,true,18);
    timer.Sample(-3300,-1450,0,true,19);
    timer.Sample(-1100,-700,135,false,23);
    assert(timer.state==State::Missed);
    std::cout<<"TRIAL: line crossings, FPS independence, missed jumps, shortcuts and personal bests passed\n";
}
