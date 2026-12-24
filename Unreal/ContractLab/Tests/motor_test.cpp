#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include <cassert>
#include <iostream>
#include "../Source/ContractLab/Public/ContractFeedback.h"
using namespace ContractMotor;
int main(){
    const float dt=1.f/128.f, speed=550.f;
    V2 v{0,0};
    for(int i=0;i<128;i++) v=Step(v,{1,0},1,speed,true,dt);
    assert(Length(v)>speed*.97f && Length(v)<=speed+.01f);
    const auto grounded=v;
    v=Step(v,{1,0},1,speed,false,dt);
    assert(std::abs(Length(v)-Length(grounded))<.01f);
    v=Step(v,{0,0},0,speed,true,dt);
    assert(Length(v)<Length(grounded));
    v=grounded;
    int steps=0;
    while(v.x>0 && steps<30){v=Step(v,{-1,0},1,speed,true,dt);++steps;}
    assert(v.x<=0 && steps<20);
    v=grounded;
    for(int i=0;i<240;i++){
        float angle=std::atan2(v.y,v.x);
        const float target=std::acos(std::clamp(38.f/Length(v),0.f,1.f));
        angle+=(i%16<8?target:-target);
        v=Step(v,{std::cos(angle),std::sin(angle)},1,speed,false,dt);
    }
    assert(Length(v)>speed*1.12f && Length(v)<=speed*AirCap+.01f);
    const float peak=Length(v);
    for(int i=0;i<128;i++)v=Step(v,{0,0},0,speed,true,dt);
    assert(Length(v)<1.f);
    for(int hz:{64,128,256}){
        V2 a{};
        for(int i=0;i<hz;i++) a=Step(a,{1,0},1,speed,true,1.f/hz);
        assert(std::abs(Length(a)-speed)<1.f);
    }
    for(int fps:{30,60,64,90,128,144,240,360}){
        float window=LandingGrace,used=0.f;
        V2 landing{710,0};
        for(int f=0;f<fps/3;++f){
            for(float left=1.f/fps;left>.000001f;){
                const float h=std::min(left,1.f/128.f);
                const float grace=ConsumeLanding(window,true,h);
                const float was=Length(landing);
                landing=Step(landing,{0,0},0,speed,true,h,{},grace);
                used+=grace;
                assert(Length(landing)<=was);
                if(grace==h)assert(std::abs(Length(landing)-710)<.001f);
                left-=h;
            }
        }
        assert(window==0&&std::abs(used-LandingGrace)<1e-6f&&Length(landing)<200);
    }
    float window=LandingGrace;
    assert(ConsumeLanding(window,false,.004f)==0 && window==0);
    assert(Step(grounded,{-1,0},1,speed,true,dt,{},dt).x==Step(grounded,{-1,0},1,speed,true,dt).x);
    for(int hz:{64,128,240,360}){
        auto settle=[&](bool reverse){
            V2 velocity{550,0};
            for(int i=1;i<hz;++i){
                float left=1.f/hz;
                while(left>1.e-6f){
                    const float step=std::min(left,dt);
                    velocity=Step(velocity,{reverse?-1.f:0.f,0},reverse?1.f:0.f,550,true,step);
                    left-=step;
                }
                if(ContractFeedback::MotionPenalty(Length(velocity)/550.f)==0)return 1000.f*i/hz;
            }
            return 1000.f;
        };
        assert(settle(true)<130 && settle(false)>settle(true)+160);
        if(hz==128)std::cout<<"Rifle accuracy (ms): coast "<<settle(false)<<" reverse "<<settle(true)<<"\n";
    }
    assert(JumpBuffer<.016f && LandingGrace<=dt && JumpRetry>.08f);
    assert(2*JumpImpulse/Gravity<.63f && JumpImpulse*JumpImpulse/(2*Gravity)<100);
    std::cout<<"MOTOR: acceleration, braking, counterstrafe, no forward-hop boost, air strafing, cap, timestep checks passed\n";
    std::cout<<"Counterstrafe "<<steps*dt*1000<<" ms; strafe peak "<<peak<<" cm/s\n";
}
