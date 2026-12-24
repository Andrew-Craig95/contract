#include "../Source/ContractLab/Public/ContractTrial.h"
#include <cassert>
#include <iostream>
using namespace ContractTrial;
int main(){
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
