#include "../Source/ContractLab/Public/ContractWeaponMath.h"
#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include "../Source/ContractLab/Public/ContractDuelCheck.h"
#include <cassert>
#include <iostream>
using namespace ContractFeedback;
int main(){
    assert(Bearing(0,0)==UnknownBearing);
    for(int d=-720;d<=720;++d){
        float r=d*3.14159265f/180;
        int expected=int(std::round(d/45.f)+24)%8;
        assert(Bearing(320*std::cos(r),320*std::sin(r))==expected);
    }
    DamageHistory impacts;
    impacts.Push({2.f,0,38,0,false,false,false},62);
    impacts.Push({2.1f,2,22,13,false,false,false},40);
    assert(impacts.priorHp==100&&impacts.total==60&&impacts.recent[1].sector==0);
    impacts.Push({2.3f,6,40,0,true,true,true},0);
    assert(impacts.total==100&&impacts.recent[0].lethal&&impacts.recent[0].shell);
    assert(impacts.recent[0].Fade(2.4f)==1&&impacts.recent[0].Fade(3.2f)==0);
    assert(impacts.recent[0].Pulse(2.31f)>.8f&&impacts.recent[0].Pulse(2.7f)==0);
    impacts.Push({2.4f,1,17,0,false,false,false},83);
    assert(impacts.total==17);
    impacts.Push({3.25f,4,16,0,false,false,false},67);
    assert(impacts.total==16&&impacts.priorHp==83);
    static_assert(!Scores(Classify(false,true,false)));
    static_assert(!Scores(Classify(true,false,false)));
    static_assert(Scores(Classify(true,true,false)));
    static_assert(Scores(Classify(false,false,true)));
    assert(Opening(.1f,false)==Stance::Settled);
    assert(Opening(.15f,false)==Stance::Moving);
    assert(Opening(.01f,true)==Stance::Airborne);
    const auto rifle=ContractWeapon::Get(ContractWeapon::Type::Rifle);
    const float rest=ContractWeapon::Spread(rifle,0,false,0);
    assert(ContractWeapon::Spread(rifle,SteadyFraction,false,0)==rest);
    assert(ContractWeapon::Spread(rifle,SteadyFraction+.01f,false,0)>rest);
    assert(ContractWeapon::Spread(rifle,0,true,0)>rest);
    assert(std::abs(ContractWeapon::Spread(rifle,1,false,0)-rifle.movingSpread)<.0001f);
    for(int fps:{30,60,90,144,240,360}){
        const float dt=1.f/fps;
        for(float pull:{0.f,.35f,1.f,1.6f}){
            Recovery r;
            r.Kick(12,13);
            float pitch=13;
            for(int frame=1;frame<=fps;++frame){
                if(frame==2)pitch-=pull;
                const float before=pitch;
                pitch=r.Step(pitch,frame*dt,dt,rifle.recovery);
                if(frame*dt<=.14f)assert(pitch==before);
                assert(pitch<=before);
                assert(pitch>=12.f-std::max(0.f,pull-1.f)-.0001f);
            }
            assert(std::abs(pitch-(12.f-std::max(0.f,pull-1.f)))<.0015f);
        }
    }
    for(int fps:{24,30,60,90,120,144,240,360}){
        using namespace ContractDuelCheck;
        float y=0;
        ContractMotor::V2 v{};
        for(int i=0;i<3*fps;++i){
            const float input=Strafe(y,v.y);
            for(float left=1.f/fps;left>.000001f;){
                float dt=std::min(left,1.f/128);
                v=ContractMotor::Step(v,{0,input},std::abs(input),550,true,dt);
                y+=v.y*dt;left-=dt;
            }
        }
        assert(LinedUp(y,v.y));
    }
    Magazine m;
    auto id1=m.Request(),id2=m.Request(),id3=m.Request();
    assert(m.Available(3,0)==0);
    assert(m.Available(2,id1)==0);
    assert(m.Available(2,id2)==1); // second request rejected
    assert(m.Available(1,id3)==1);
    m.Request();m.Equip();
    assert(m.Available(12,id3)==12);
    auto id5=m.Request();
    assert(m.Available(12,id3)==11 && m.Available(11,id5)==11);
    m.sent=65535;
    assert(m.Request()==0 && m.Available(5,65535)==4 && m.Available(4,0)==4);
    Recovery r;
    for(int n=0;n<25;n++)r.Kick(float(n),float(n+1));
    assert(r.remaining==2.25f);
    assert(r.Step(-84,.5f,.1f,9)==-84.f);
    std::cout<<"FEEDBACK: world and team filtering, movement threshold, manual recoil control and recovery at six frame rates passed\n";
}
