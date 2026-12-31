#pragma once
#include <algorithm>
#include <cmath>

namespace ContractHandling {
/** Changing guns. The one in hand goes down first and the other comes up in what is left, all within the draw time. */
inline float PutAwayTime(float draw){return std::min(.13f,draw*.28f);}
/** How far a gun is out of view, 0 to 1. from: when it starts to come up, seconds into the draw. lower: how much of the way down it has gone. */
inline float Lowered(float age,float draw,float from,float lower){
    auto ease=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
    const float left=1-std::clamp((age-from)/std::max(.05f,draw-from),0.f,1.f),up=1-left*left;   // Comes into view early and settles.
    return 1-up*(1-ease(lower));
}
inline float Ease(float t,float begin,float end){
    const float x=std::clamp((t-begin)/(end-begin),0.f,1.f);
    return x*x*(3.f-2.f*x);
}
inline float Follow(float current,float target,float dt,float response){
    return target+(current-target)*std::exp(-response*std::max(dt,0.f));
}
struct KnifePose { float wind,sweep; };
inline KnifePose Slash(float age){
    // Short preparation, crossing cut and a longer return before the next strike.
    return {Ease(age,0,.046f)-Ease(age,.046f,.108f),
            Ease(age,.046f,.155f)-Ease(age,.21f,.51f)};
}
struct Pose {
    float turn,reach,magazine,seat,bolt;
};
inline Pose Rifle(float phase){
    // Time is normalised to the reload duration. The support hand reaches the
    // magazine before extraction, reseats it, then moves up to the receiver.
    return {
        Ease(phase,0,.16f)-Ease(phase,.83f,1.f),
        Ease(phase,.025f,.18f)-Ease(phase,.70f,.86f),
        Ease(phase,.18f,.36f)-Ease(phase,.49f,.65f),
        Ease(phase,.62f,.66f)-Ease(phase,.66f,.72f),
        Ease(phase,.69f,.82f)-Ease(phase,.83f,.98f)
    };
}
}
