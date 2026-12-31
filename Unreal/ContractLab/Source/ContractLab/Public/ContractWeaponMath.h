#pragma once
#include <algorithm>
#include <cmath>
#include "ContractFeedback.h"
namespace ContractWeapon {
enum class Type : unsigned char { Pistol, SMG, Rifle, HeavyRifle, Marksman, Knife };
struct Spec {
    int magazine, reserve;
    float rpm, baseDamage, reload, standingSpread, movingSpread, airborneSpread, kickPitch, kickYaw, recovery;
    bool automatic;
    float headScale;
};
inline Spec Get(Type t) {
    switch(t) {
        case Type::Pistol:return {12,48,360.f,34.f,1.45f,.20f,2.3f,5.f,1.05f,.23f,10.f,false,2.5f};
        case Type::SMG:return {30,90,780.f,23.f,2.05f,.30f,1.65f,4.5f,.55f,.24f,10.f,true,2.6f};
        case Type::HeavyRifle:return {24,72,520.f,44.f,2.6f,.16f,3.3f,6.4f,1.25f,.48f,7.f,true,2.8f};
        case Type::Marksman:return {5,20,65.f,86.f,2.85f,.055f,4.6f,7.f,2.1f,.22f,5.5f,false,2.0f};
        case Type::Knife:return {1,0,102.f,55.f,.1f,0.f,0.f,0.f,0.f,0.f,14.f,false,1.0f};
        default:return {25,75,600.f,38.f,2.35f,.12f,3.0f,6.0f,.84f,.37f,8.f,true,2.8f};
    }
}
inline float Interval(const Spec& s){return 60.f/s.rpm;}
inline float Spread(const Spec& s,float speedFraction,bool airborne,int burst) {
    const float penalty=ContractFeedback::MotionPenalty(speedFraction);
    return s.standingSpread+(s.movingSpread-s.standingSpread)*penalty+(airborne?s.airborneSpread:0.f)+std::min(12,std::max(0,burst))*.075f;
}
inline float Damage(const Spec& s,bool head,float distanceCm) {
    const float range=std::clamp((distanceCm-1500.f)/6500.f,0.f,1.f);
    const float drop=1.f-range*(s.rpm>700.f?.55f:.24f);
    // A single sidearm round cannot remove a full-health player.
    return s.baseDamage*drop*(head?s.headScale:1.f);
}
// Carry ordinary frame rounding forward. A pause never accumulates spare shots.
inline float NextShot(float now,float due,float interval,bool continuing){
    const float late=continuing?std::clamp(now-due,-.032f,.035f):0.f;
    return now+interval-late;
}
inline bool CanFire(float now,float due,bool continuing){
    return now+(continuing?.032f:.0001f)>=due;
}
// The server's side of the same thing. Shots leave a client evenly but arrive unevenly, so time is saved up to a
// small limit and each shot spends one interval. Every gun a player carries keeps an account of its own: a slow
// one doesn't hold up the next, and putting it away for a moment doesn't pay for its next shot.
struct Cadence {
    float saved=0,at=-10;
    bool Ready(float now,float interval,float slack){
        saved=std::min(saved+now-at,interval+slack);at=now;
        return saved>=interval-.004f;
    }
    void Spend(float interval){saved-=interval;}
};
inline float Yaw(Type type,int shot){
    // One-based shot numbers. The opening rifle burst climbs almost vertically,
    // then sweeps left, right and left through the rest of the magazine.
    constexpr float Rifle[]={0,.04f,-.08f,-.21f,-.55f,-.94f,-.79f,-.62f,-.25f,.16f,
        .48f,.75f,.92f,.86f,.62f,.51f,.31f,-.14f,-.52f,-.83f,-1,-.66f,-.28f,.19f,.41f};
    constexpr float Heavy[]={.16f,.37f,.68f,1,.73f,.34f,-.22f,-.74f,-.99f,-.8f,-.51f,-.19f};
    constexpr float Smg[]={-.04f,.12f,.29f,.6f,.76f,.3f,-.37f,-.75f,-.85f,-.51f,.13f,.43f,.09f,-.21f,-.46f};
    const int n=std::max(0,shot-1);
    const float weight=type==Type::Rifle?Rifle[n%25]:type==Type::HeavyRifle?Heavy[n%12]:
        type==Type::SMG?Smg[n%15]:type==Type::Pistol?(n%2?-.3f:.3f):0.f;
    return weight*Get(type).kickYaw;
}
inline float Pitch(Type type,int shot){
    const float kick=Get(type).kickPitch;
    if(type==Type::Rifle)return kick*(shot<=3?.8f:shot<=8?1.23f:.68f);
    if(type==Type::HeavyRifle)return kick*(shot<=5?1.12f:.84f);
    return kick;
}
}
