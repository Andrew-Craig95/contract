#pragma once
#include <algorithm>
#include <cmath>

// Development-only loopback input for the Pressroom lane. No target tracking.
// Each operator moves to a fixed line six metres from their own starting point.
namespace ContractDuelCheck {
constexpr float Lane=580.f;
inline float Strafe(float y,float vy){
    const float distance=Lane-y;
    if(std::abs(distance)<2.5f)return 0;
    const float n=(distance-.081f*vy)/100.f;
    return std::copysign(std::clamp(std::abs(n),.34f,1.f),n);
}
inline bool LinedUp(float y,float vy){
    return std::abs(y-Lane)<3.f&&std::abs(vy)<3.f;
}
}
