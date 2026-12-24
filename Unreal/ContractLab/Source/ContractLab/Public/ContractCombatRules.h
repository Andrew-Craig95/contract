#pragma once
#include <algorithm>
#include <cmath>
namespace ContractCombat {
constexpr int VestCapacity=50;
inline float ApplyHelmet(float damage,bool& intact){
    // The shell breaks on the first bullet. A marksman headshot remains lethal.
    if(!intact||damage<=0.f)return damage;
    intact=false;
    return damage*.65f;
}
constexpr float KnifeReach=140.f;
constexpr float FlashRadius=1100.f;
constexpr float BlastRadius=470.f;
inline float FlashStrength(float distance,float facing){
    const float proximity=std::clamp(1.f-distance/FlashRadius,0.f,1.f);
    const float look=std::clamp((facing+.2f)/1.2f,0.f,1.f);
    return proximity*(.12f+.88f*look*look);
}
inline float BlastDamage(float distance){return 82.f*std::clamp(1.f-distance/BlastRadius,0.f,1.f);}
inline float ApplyArmour(float damage,int& armour){
    damage=std::max(0.f,damage);const int absorbed=std::min(std::max(0,armour),int(std::lround(damage*.38f)));
    armour-=absorbed;return std::max(0.f,damage-absorbed);
}
}
