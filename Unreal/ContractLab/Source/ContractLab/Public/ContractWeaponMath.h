#pragma once
#include <algorithm>
#include <cmath>
namespace ContractWeapon {
enum class Type : unsigned char { Pistol, SMG, Rifle, HeavyRifle, Marksman, Knife };
struct Spec {
    int magazine, reserve;
    float rpm, baseDamage, reload, standingSpread, movingSpread, airborneSpread, kickPitch, kickYaw, recovery;
    bool automatic;
};
inline Spec Get(Type t) {
    switch(t) {
        case Type::Pistol:return {12,48,360.f,34.f,1.45f,.20f,2.3f,5.f,1.05f,.23f,10.f,false};
        case Type::SMG:return {30,90,780.f,23.f,2.05f,.30f,1.65f,4.5f,.55f,.24f,10.f,true};
        case Type::HeavyRifle:return {24,72,520.f,44.f,2.6f,.16f,3.3f,6.4f,1.25f,.48f,7.f,true};
        case Type::Marksman:return {5,20,65.f,86.f,2.85f,.055f,4.6f,7.f,2.1f,.22f,5.5f,false};
        case Type::Knife:return {1,0,102.f,55.f,.1f,0.f,0.f,0.f,0.f,0.f,14.f,false};
        default:return {25,75,600.f,38.f,2.35f,.12f,3.0f,6.0f,.84f,.37f,8.f,true};
    }
}
inline float Interval(const Spec& s){return 60.f/s.rpm;}
inline float Spread(const Spec& s,float speedFraction,bool airborne,int burst) {
    const float x=std::clamp(speedFraction,0.f,1.f);
    return s.standingSpread+(s.movingSpread-s.standingSpread)*x*x+(airborne?s.airborneSpread:0.f)+std::min(12,std::max(0,burst))*.075f;
}
inline float Damage(const Spec& s,bool head,float distanceCm) {
    const float range=std::clamp((distanceCm-1500.f)/6500.f,0.f,1.f);
    const float drop=1.f-range*(s.rpm>700.f?.55f:.24f);
    return s.baseDamage*drop*(head?3.5f:1.f);
}
inline float Yaw(const Spec& s,int burst){
    constexpr float Pattern[]={0.f,.3f,-.4f,.6f,.9f,-.7f,-.9f,.5f,.85f,-.8f};
    return s.kickYaw*Pattern[std::max(0,burst)%10];
}
}
