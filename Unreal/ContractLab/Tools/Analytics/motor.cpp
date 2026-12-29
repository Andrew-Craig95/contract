// Standalone sampling driver. No editor, assets or game state required.
#include "../../Source/ContractLab/Public/ContractMoveMath.h"
#include "../../Source/ContractLab/Public/ContractFeedback.h"
#include "../../Source/ContractLab/Operator/OperatorRules.h"
#include "../../Source/ContractLab/Public/ContractStartTrial.h"
#include <iomanip>
#include <iostream>

using namespace ContractMotor;
namespace {
struct Profile : Tuning { float startAccel=0; };
struct Sample {
    float stop = -1, steady = -1, travel = 0, top = -1;
};

// Release opposite input on the first frame that crosses zero, then coast.
// Track forward excursion separately from velocity to account for overshoot.
Sample drive(float run, float rate, int hz, const Profile& tuning, bool reverse) {
    Sample result;
    V2 velocity{run,0}, start{};
    ContractStartTrial::Launch brakeState, startState;
    float shake=1, distance=0;
    const float dt=1.f/hz;
    int next=0;
    std::cout << "[[0," << run << ",1,0]";
    for (int i=1; i<=hz; ++i) {
        const bool back=reverse && velocity.x>0;
        Tuning braking=tuning, launching=tuning;
        braking.groundAccel=brakeState.Select(tuning.groundAccel,tuning.startAccel,velocity,{back?-1.f:0.f,0},run,true);
        launching.groundAccel=startState.Select(tuning.groundAccel,tuning.startAccel,start,{1,0},run,true);
        for (float left=dt; left>1e-6f;) {
            const float h=std::min(left,1.f/128);
            velocity=Step(velocity,{back?-1.f:0.f,0},back?1.f:0.f,run,true,h,braking);
            start=Step(start,{1,0},1,run,true,h,launching);
            distance+=velocity.x*h;
            result.travel=std::max(result.travel,distance);
            left-=h;
        }
        const float fraction=Length(velocity)/run;
        const float ms=i*dt*1000;
        shake=OperatorRules::RecoverAim(shake,fraction,dt,rate,true,ContractFeedback::SteadyFraction);
        const float penalty=ContractFeedback::MotionPenalty(shake);
        if (result.stop<0 && fraction<=ContractFeedback::SteadyFraction) result.stop=ms;
        if (result.steady<0 && penalty==0) result.steady=ms;
        if (result.top<0 && start.x>=run*.99f) result.top=ms;
        if (i*60>=next+hz || i==(hz+4)/5 || ms==result.steady) {
            if (i*60>=next+hz) next+=hz;
            std::cout << ",[" << ms << ',' << Length(velocity) << ',' << penalty << ',' << start.x << ']';
        }
        if (ms>=500 && result.steady>=0 && result.top>=0) break;
    }
    std::cout << ']';
    return result;
}

void trial(float run, float rate, int hz, const Profile& tuning, bool reverse) {
    std::cout << "{\"samples\":";
    auto s=drive(run,rate,hz,tuning,reverse);
    std::cout << ",\"threshold\":" << s.stop << ",\"steady\":" << s.steady
              << ",\"travel\":" << s.travel << ",\"top\":" << s.top << '}';
}

// Flat takeoff and landing. One ideal perpendicular wish direction per input frame.
void jump(float run, int hz, const Tuning& tuning) {
    const float duration=2*JumpImpulse/Gravity;
    V2 v{run,0};
    float path=0;
    for (float remaining=duration; remaining>1e-6f;) {
        const float dt=std::min(1.f/hz,remaining);
        const V2 wish{-v.y,v.x};
        for (float left=dt; left>1e-6f;) {
            const float h=std::min(left,1.f/128);
            v=Step(v,wish,1,run,false,h,tuning);
            path+=Length(v)*h;
            left-=h;
        }
        remaining-=dt;
    }
    std::cout << ",\"jump\":{\"apex\":" << JumpImpulse*JumpImpulse/(2*Gravity)
              << ",\"straight\":" << run*duration << ",\"arc\":" << path
              << ",\"landing\":" << Length(v) << '}';
}
}

int main() {
    float run,zoom;
    int hz;
    Profile t;
    std::cout << std::setprecision(7);
    while (std::cin >> run >> zoom >> hz >> t.groundAccel >> t.friction >> t.airAccel
                    >> t.airProjection >> t.maxHop >> t.startAccel) {
        if (hz<30 || hz>1000 || run<=0) return 2;
        const float rate=2.6f+2.f*std::clamp(((zoom>0?530.f:run)-530.f)/60.f,0.f,1.f);
        std::cout << "{\"brake\":";
        trial(run,rate,hz,t,true);
        std::cout << ",\"coast\":";
        trial(run,rate,hz,t,false);
        jump(run,hz,t);
        std::cout << "}\n";
    }
    return std::cin.eof()?0:1;
}
