#pragma once
// Centimetres, seconds. Engine-independent to exercise the same motor in CI.
#include <cmath>
#include <algorithm>
namespace ContractMotor {
struct V2 { float x=0, y=0; };
inline float Length(V2 v) { return std::sqrt(v.x*v.x+v.y*v.y); }
inline V2 Scale(V2 v, float a) { return {v.x*a,v.y*a}; }
inline float Dot(V2 a,V2 b) {return a.x*b.x+a.y*b.y;}
inline V2 Add(V2 a,V2 b){return {a.x+b.x,a.y+b.y};}
inline V2 Normalize(V2 v){float l=Length(v);return l>0.0001f?Scale(v,1.f/l):V2{};}
inline V2 Limit(V2 v,float limit){float l=Length(v);return l>limit && l>0.f?Scale(v,limit/l):v;}
// Use simulation time so that the remainder of a landing frame does not
// cost an entire frame of speed. Reverse input always brakes immediately.
constexpr float LandingGrace=1.f/128.f;
constexpr float JumpBuffer=.012f;
constexpr float JumpImpulse=625.f;
constexpr float Gravity=2032.f;
constexpr float AirCap=1.14f;
constexpr float JumpRetry=.085f;
inline float ConsumeLanding(float& window,bool grounded,float dt){
    if(!grounded){window=0;return 0;}
    const float elapsed=std::min(window,std::max(dt,0.f));
    window-=elapsed;
    return elapsed;
}
struct Tuning {
    float groundAccel=5.5f;
    float friction=5.2f;
    float stopSpeed=203.2f;
    float airAccel=12.f;
    float airProjection=76.2f;
    float maxHop=AirCap;
};
inline V2 Step(V2 v,V2 wish,float wishMagnitude,float maxSpeed,bool grounded,float dt,const Tuning& t={},float grace=0.f) {
    dt=std::clamp(dt,0.f,0.05f);
    maxSpeed=std::max(0.f,maxSpeed);
    wish=Normalize(wish);
    const float speed=Length(v);
    const float wishSpeed=std::clamp(wishMagnitude,0.f,1.f)*maxSpeed;
    if(grounded && speed>0.f) {
        const bool keep=speed>=maxSpeed*.97f&&Dot(v,wish)>=0.f;
        const float dragTime=keep?dt-std::clamp(grace,0.f,dt):dt;
        const float drop=std::max(speed,t.stopSpeed)*t.friction*dragTime;
        v=Scale(v,std::max(0.f,speed-drop)/speed);
    }
    const float projected=Dot(v,wish);
    const float allowed=grounded?wishSpeed:std::min(wishSpeed,t.airProjection);
    // Scale acceleration with the 250-unit reference so slow guns still start quickly.
    const float acceleration=grounded?t.groundAccel*std::max(maxSpeed,635.f)*std::clamp(wishMagnitude,0.f,1.f):t.airAccel*wishSpeed;
    const float add=std::min(allowed-projected,acceleration*dt);
    if(add>0.f && wishSpeed>0.f) v=Add(v,Scale(wish,add));
    // Never inject speed; an existing overspeed is retained only up to the same cap.
    return Limit(v,grounded?std::max(maxSpeed,speed):maxSpeed*t.maxHop);
}
}
