#pragma once
#include <algorithm>
#include <cmath>

// The two lanes use the existing markings in MovementLab. Local, session only.
namespace ContractTrial {
enum class State { Waiting, Running, Missed, Finished };
// Five independent targets. No time advantage from pre-damaging or
// switching to a fresh magazine. Each gun keeps its own session record.
struct Range {
    static constexpr float LineX=3100.f;
    State state=State::Waiting;
    int cleared=0,weapon=2,shots=0,heads=0;
    float first=0,elapsed=0,best[5]={};
    void Reset(int id){
        state=State::Waiting;weapon=std::clamp(id,0,4);
        cleared=shots=heads=0;elapsed=first=0;
    }
    void Update(float x,float now){
        if(state==State::Finished||state==State::Missed)return;
        if(x>LineX){state=State::Missed;return;}
        if(state==State::Running)elapsed=now-first;
    }
    void Fire(float x,float now){
        Update(x,now);
        if(state==State::Waiting){first=now;state=State::Running;}
        if(state==State::Running)++shots;
    }
    void Down(bool head){
        if(state!=State::Running||cleared>=shots)return;
        if(head)++heads;
        if(++cleared==5){
            state=State::Finished;
            if(best[weapon]==0||elapsed<best[weapon])best[weapon]=elapsed;
        }
    }
};
struct Hop {
    float takeoff=0.f,landing=0.f,gain=0.f,landedAt=-100.f;
    int chain=0,best=0;
    bool jumping=false;
    void Jump(float speed,float now){
        const bool linked=now-landedAt<=.065f&&landing>100.f&&speed>=landing*.96f;
        chain=linked?chain+1:1;
        best=std::max(best,chain);
        takeoff=speed;jumping=true;
    }
    void Land(float speed,float now){
        if(!jumping){landedAt=-100.f;chain=0;return;}
        gain=speed-takeoff;landing=speed;landedAt=now;jumping=false;
    }
};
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
