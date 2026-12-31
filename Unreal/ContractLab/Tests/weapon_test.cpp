#include "../Source/ContractLab/Public/ContractWeaponMath.h"
#include "../Source/ContractLab/Public/ContractHandling.h"
#include "../Source/ContractLab/Public/ContractCombatRules.h"
#include "../Source/ContractLab/Public/ContractClips.h"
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
    for(auto type:{Type::Pistol,Type::SMG,Type::Rifle,Type::HeavyRifle,Type::Marksman}){
        auto gun=Get(type);
        bool shell=true;
        int vest=ContractCombat::VestCapacity;
        auto head=Damage(gun,true,100);
        assert((head>=100)==(type==Type::Rifle||type==Type::HeavyRifle||type==Type::Marksman));
        assert(Damage(gun,false,100)<100);
        assert(ContractCombat::ApplyArmour(gun.baseDamage,vest)<gun.baseDamage&&shell);
        const int remaining=vest;
        auto first=ContractCombat::ApplyHelmet(head,shell);
        assert(!shell&&vest==remaining&&first<head);
        assert((first>=100)==(type==Type::Marksman));
        assert(ContractCombat::ApplyHelmet(head,shell)==head);
    }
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
    {   // The Scout and the Glock, each on an account of its own. A slow gun must not hold up the next one.
        const float scout=1.2f,glock=60.f/420,slack=.12f;
        Cadence guns[2];
        assert(guns[0].Ready(5,scout,slack));guns[0].Spend(scout);
        assert(guns[1].Ready(5.4f,glock,slack));guns[1].Spend(glock);
        // Back to the Scout: the network slack is all that can come early, exactly as without the change of guns.
        assert(!guns[0].Ready(5.9f,scout,slack)&&!guns[0].Ready(6.05f,scout,slack));
        assert(guns[0].Ready(6.2f,scout,slack));
        // Asking while it isn't ready costs nothing and gains nothing.
        Cadence asked,quiet;asked.Ready(5,scout,slack);asked.Spend(scout);quiet.Ready(5,scout,slack);quiet.Spend(scout);
        float a=0,q=0;for(int i=1;i<400&&!a;++i)if(asked.Ready(5+i*.01f,scout,slack))a=5+i*.01f;
        for(int i=1;i<400&&!q;++i){Cadence look=quiet;if(look.Ready(5+i*.01f,scout,slack))q=5+i*.01f;}
        assert(std::abs(a-q)<.011f&&a>=6.07f);
        // A long wait never saves up more than one shot and the slack.
        Cadence idle;int shots=0;for(;idle.Ready(100,glock,slack)&&shots<9;++shots)idle.Spend(glock);
        assert(shots==1);
    }
    assert(!CanFire(.05f,.10f,true));
    assert(NextShot(2,.1f,.1f,true)>2.06f);
    static_assert(sizeof(ContractClips::Fall)==26*42*sizeof(short));
    // All eight points of every movement frame must be real, separated joints.
    auto checkClip=[](const auto& clip){
        for(const auto& frame:clip){
            for(int first:{0,2,3,5,6}){
                double squared=0;
                for(int axis=0;axis<3;++axis){
                    const double delta=(frame[first*3+axis]-frame[first*3+axis+3])*.1;
                    squared+=delta*delta;
                }
                assert(squared>10*10&&squared<100*100);
            }
        }
    };
    checkClip(ContractClips::Walk);checkClip(ContractClips::Forward);checkClip(ContractClips::Backward);
    checkClip(ContractClips::Left);checkClip(ContractClips::Right);checkClip(ContractClips::Fall);
    assert(ContractClips::Fall[0][5]>1400&&ContractClips::Fall[25][5]<180);
    for(float draw:{.35f,.36f,.55f,.95f}){   // Every gun is up when it may fire, and nothing jumps on the way.
        const float away=ContractHandling::PutAwayTime(draw);
        assert(away>.08f&&away<draw*.3f);
        assert(ContractHandling::Lowered(draw,draw,away,0)<1e-5f&&ContractHandling::Lowered(draw,draw,0,0)<1e-5f);
        assert(ContractHandling::Lowered(away,draw,away,0)==1&&ContractHandling::Lowered(9,draw,0,1)==1);
        float down=0,up=1;
        for(int i=0;i<=200;++i){
            const float a=ContractHandling::Lowered(9,draw,0,i/200.f),b=ContractHandling::Lowered(away+(draw-away)*i/200.f,draw,away,0);
            assert(a>=down&&a-down<.02f&&b<=up&&up-b<.02f);down=a;up=b;
        }
        // Changed again while it was still coming up: it goes down from where it was.
        const float half=ContractHandling::Lowered(draw*.6f,draw,away,0);
        assert(half>0&&half<1&&std::abs(ContractHandling::Lowered(draw*.6f,draw,away,.001f)-half)<.001f);
    }
    for(int i=0;i<=1000;++i){
        const auto cut=ContractHandling::Slash(i/1000.f);
        assert(cut.wind>=0&&cut.wind<=1&&cut.sweep>=0&&cut.sweep<=1);
        if(i==0||i>520)assert(cut.wind==0&&cut.sweep==0);
        if(i==180)assert(cut.sweep==1);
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
