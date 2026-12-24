#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include <cassert>
#include <iostream>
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
    assert(Length(v)>speed*1.12f && Length(v)<=speed*1.4f+.01f);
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
        for(int f=0;f<fps/4;++f){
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
    std::cout<<"MOTOR: acceleration, braking, counterstrafe, no forward-hop boost, air strafing, cap, timestep checks passed\n";
    std::cout<<"Counterstrafe "<<steps*dt*1000<<" ms; strafe peak "<<peak<<" cm/s\n";
}
