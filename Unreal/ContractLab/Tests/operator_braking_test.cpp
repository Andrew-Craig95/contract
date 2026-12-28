#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include "../Source/ContractLab/Public/ContractFeedback.h"
#include "../Source/ContractLab/Operator/OperatorRules.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace ContractMotor;
struct Rifle {const char* name;float run,standing,moving;};
struct Result {float raw=0,steady=0,radius=0;};

// Uncrouched first shot, zero heat. The radius at 20 m bounds spread, not hit probability.
Result measure(Rifle gun,int hz,bool brake,bool trial) {
    const float dt=1.f/hz;
    const float rate=2.6f+2.f*std::clamp((gun.run-530.f)/60.f,0.f,1.f);
    V2 v{gun.run,0};float shake=1;
    Result result;
    for(int i=1;i<=hz;++i){
        bool reverse=brake&&v.x>0;
        for(float left=dt;left>1e-6f;){
            const float step=std::min(left,1.f/128);
            v=Step(v,{reverse?-1.f:0.f,0},reverse?1.f:0.f,gun.run,true,step);
            left-=step;
        }
        const float speed=Length(v)/gun.run;
        shake=trial?OperatorRules::RecoverAim(shake,speed,dt,rate,true,ContractFeedback::SteadyFraction)
                   :std::max(speed,shake-dt*rate);
        assert(shake>=speed);
        if(!result.raw&&ContractFeedback::MotionPenalty(speed)==0)result.raw=i*dt*1000;
        float penalty=ContractFeedback::MotionPenalty(shake);
        if(!result.steady&&penalty==0)result.steady=i*dt*1000;
        if(i==(hz+4)/5){
            float angle=gun.standing+(gun.moving-gun.standing)*penalty;
            result.radius=2000*std::tan(angle*3.14159265f/180);
        }
    }
    return result;
}
int main(){
    const Rifle rifles[]={{"AK",540,.14f,3.4f},{"M4",550,.10f,3.f},{"FAL",530,.06f,4.2f}};
    for(auto gun:rifles)for(int hz:{60,64,128,144,240,360}){
        auto old=measure(gun,hz,true,false),a=measure(gun,hz,true,true),b=measure(gun,hz,false,true);
        assert(a.raw>0&&a.raw==old.raw&&a.steady>=a.raw);
        assert(a.steady<200&&a.steady<old.steady&&a.steady<b.steady);
        assert(a.radius<b.radius&&a.radius<old.radius);
        if(hz==128)std::cout<<gun.name<<" brake ms "<<old.steady<<" -> "<<a.steady
            <<", coast "<<b.steady<<", 20m cone cm at 200ms brake/coast "<<a.radius<<"/"<<b.radius<<"\n";
    }
    using OperatorRules::RecoverAim;
    assert(RecoverAim(1,1,.01f,3,true,.12f)==1);
    assert(RecoverAim(1,0,.01f,3,false,.12f)==RecoverAim(1,.2f,.01f,3,true,.12f));
    std::cout<<"OPERATOR: braking and release across six frame rates passed\n";
}
