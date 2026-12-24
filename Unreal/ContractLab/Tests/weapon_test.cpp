#include "../Source/ContractLab/Public/ContractWeaponMath.h"
#include "../Source/ContractLab/Public/ContractHandling.h"
#include <cassert>
#include <iostream>
using namespace ContractWeapon;
int main(){
    auto rifle=Get(Type::Rifle),smg=Get(Type::SMG),pistol=Get(Type::Pistol);
    assert(pistol.magazine==12 && rifle.magazine==25);
    assert(Interval(smg)<Interval(rifle) && Interval(rifle)<Interval(pistol));
    assert(Spread(rifle,0,false,0)<Spread(rifle,.5,false,0));
    assert(Spread(rifle,1,false,0)<Spread(rifle,1,true,0));
    assert(Spread(rifle,0,false,10)>Spread(rifle,0,false,0));
    assert(Damage(rifle,true,100)>100 && Damage(rifle,false,100)<100);
    assert(Damage(smg,false,7000)<Damage(smg,false,1000));
    assert(std::abs(Yaw(Type::Rifle,5))<=rifle.kickYaw);
    assert(Yaw(Type::Rifle,1)==0 && Yaw(Type::Rifle,6)<0 && Yaw(Type::Rifle,13)>0);
    assert(Yaw(Type::HeavyRifle,5)>0 && Yaw(Type::SMG,8)<0);
    assert(Pitch(Type::Rifle,6)>Pitch(Type::Rifle,16));
    for(auto s:{smg,rifle,Get(Type::HeavyRifle)})for(int fps:{30,60,90,144,165,240,360}){
        float due=0,server=0;
        int shots=0;
        for(int frame=0;frame<fps*8;++frame){
            float t=float(frame)/fps;
            if(t<due)continue;
            float arrival=std::ceil(t*64)/64;
            assert(CanFire(arrival,server,shots>0));
            server=NextShot(arrival,server,Interval(s),shots>0);
            due=NextShot(t,due,Interval(s),shots>0);
            assert(due>t && server>arrival);
            ++shots;
        }
        assert(std::abs(shots-8/Interval(s))<=1.01f);
    }
    assert(!CanFire(.05f,.10f,true));
    assert(NextShot(2,.1f,.1f,true)>2.06f);
    for(int i=0;i<=1000;++i){
        const auto pose=ContractHandling::Rifle(i/1000.f);
        for(float v:{pose.turn,pose.reach,pose.magazine,pose.seat,pose.bolt}){
            assert(v>=0 && v<=1);
            if(i==0||i==1000)assert(v==0);
        }
        if(pose.magazine>0)assert(pose.reach>.999f);
    }
    for(int fps:{30,60,144,360}){
        float recoil=1;
        for(int j=0;j<fps/2;++j)recoil=ContractHandling::Follow(recoil,0,1.f/fps,10.f);
        assert(std::abs(recoil-std::exp(-5.f))<.00001f);
    }
    std::cout<<"WEAPON: cadence, spread, airborne penalty, head damage, falloff and recoil checks passed\n";
}
