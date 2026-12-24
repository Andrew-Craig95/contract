#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ContractFeedback {
enum class Contact { World, Blocked, Target, Opponent };
constexpr Contact Classify(bool player,bool allowed,bool practiceTarget){
    return player?(allowed?Contact::Opponent:Contact::Blocked):
        practiceTarget?Contact::Target:Contact::World;
}
constexpr bool Scores(Contact kind){
    return kind==Contact::Target||kind==Contact::Opponent;
}
constexpr int MaxMarks=32;
// Fire requests use one ordered reliable stream for this pawn. Count requests
// since the last weapon change, including those waiting for a server response.
struct Magazine {
    std::uint16_t sent=0;
    int sinceEquip=0;
    std::uint16_t Request(){
        sinceEquip=std::min(255,sinceEquip+1);
        return ++sent;
    }
    void Equip(){sinceEquip=0;}
    int Available(int authoritative,std::uint16_t acknowledged)const{
        const int pending=static_cast<std::uint16_t>(sent-acknowledged);
        return std::max(0,authoritative-std::min(sinceEquip,pending));
    }
};
constexpr float SteadyFraction=.12f;
enum class Stance { Unfired, Settled, Moving, Airborne };
inline Stance Opening(float relativeSpeed,bool airborne){
    return airborne?Stance::Airborne:relativeSpeed<=SteadyFraction?Stance::Settled:Stance::Moving;
}
// A small fully accurate window at the end of a counter-strafe.
// Continuous beyond the threshold, with no reduction to full-run inaccuracy.
inline float MotionPenalty(float speed){
    const float x=std::clamp((speed-SteadyFraction)/(1.f-SteadyFraction),0.f,1.f);
    return x*(1.4f-.4f*x);
}
// Only return the fraction of a kick the player hasn't already pulled down.
// Keep the return bounded during sustained fire and never steer horizontal aim.
struct Recovery {
    float remaining=0,reference=0;
    void Observe(float pitch){
        remaining=std::max(0.f,remaining+std::min(pitch-reference,0.f));
        reference=pitch;
    }
    void Kick(float before,float after){
        Observe(before);
        remaining=std::clamp(remaining+after-before,0.f,2.25f);
        reference=after;
    }
    float Step(float current,float age,float dt,float rate){
        Observe(current);
        const float time=std::clamp(age-.14f,0.f,std::max(dt,0.f));
        const float correction=std::min(std::max(current+85.f,0.f),
            remaining*(1.f-std::exp(-time*rate)));
        remaining-=correction;
        if(remaining<.0001f)remaining=0;
        reference=current-correction;
        return reference;
    }
};
}
