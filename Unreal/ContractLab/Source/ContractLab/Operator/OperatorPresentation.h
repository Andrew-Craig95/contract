#pragma once
#include <cmath>

namespace OperatorPresentation {
// Exact motion to a constant target over one frame, for the underdamped
// springs in OperatorView. No quantisation to a lower animation rate.
template<class T>
inline void Spring(T& Position,T& Velocity,const T& Target,float Stiffness,float Damping,float Dt){
    if(Dt<=0)return;
    const float Time=Dt>.1f?.1f:Dt;
    const float Half=.5f*Damping;
    const float Omega=std::sqrt(Stiffness-Half*Half);
    const float Decay=std::exp(-Half*Time);
    const float C=Decay*std::cos(Omega*Time),S=Decay*std::sin(Omega*Time)/Omega;
    const T Offset=Position-Target;
    Position=Target+Offset*(C+Half*S)+Velocity*S;
    Velocity=Velocity*(C-Half*S)-Offset*(Stiffness*S);
}

inline float Carrier(float Phase,bool Lock){
    if(Phase<0)return Lock?1.f:0.f;
    if(Phase<.28f){
        const float Remaining=1.f-Phase/.28f;
        return 1.f-Remaining*Remaining;
    }
    if(Lock||Phase<.39f)return 1.f;
    if(Phase>=1.f)return 0.f;
    const float Return=(Phase-.39f)/.61f;
    return 1.f-Return*Return;
}
}
