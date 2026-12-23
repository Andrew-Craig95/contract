#include "../Source/ContractLab/Public/ContractWeaponMath.h"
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
    assert(std::abs(Yaw(rifle,5))<=rifle.kickYaw);
    std::cout<<"WEAPON: cadence, spread, airborne penalty, head damage, falloff and recoil checks passed\n";
}
