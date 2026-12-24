#pragma once
#include <algorithm>
#include <cmath>

// The two lanes use the existing markings in MovementLab. Local, session only.
namespace ContractTrial {
enum class State { Waiting, Running, Missed, Finished };
struct Timer {
    State state=State::Waiting;
    int lane=0;
    float best[2]={},elapsed=0.f;
    float previousX=0.f,previousTime=0.f,start=0.f;
    bool armed=false;

    void Reset(){state=State::Waiting;armed=false;elapsed=0.f;}
    void Sample(float x,float y,float feetZ,bool grounded,float time){
        const int here=(y>-2000&&y<-970)?0:(y>-700&&y<300)?1:-1;
        if(here>=0 && x<=-3500.f && grounded){
            Reset();armed=true;lane=here;
        }
        if(armed||state==State::Running){
            if(here!=lane||time<previousTime){
                armed=false;state=State::Missed;
            }else if(armed&&x>-3500.f){
                start=previousTime+(time-previousTime)*(-3500.f-previousX)/(x-previousX);
                state=State::Running;armed=false;
            }
        }
        if(state==State::Running){
            elapsed=time-start;
            if(lane==1&&x>-3450.f&&feetZ<75.f)state=State::Missed;
            else if(lane==0?x>=3500.f:(x>=2565.f&&x<=3415.f&&grounded&&feetZ>=100.f)){
                if(lane==0&&x>previousX)
                    elapsed=previousTime+(time-previousTime)*(3500.f-previousX)/(x-previousX)-start;
                if(elapsed>0.f&&(best[lane]==0.f||elapsed<best[lane]))best[lane]=elapsed;
                state=State::Finished;
            }
        }
        previousX=x;previousTime=time;
    }
};
}
