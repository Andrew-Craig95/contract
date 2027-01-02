#pragma once

// All times use the authoritative world clock. A seal becomes final on
// the first strictly later tick, leaving damage at the same instant valid.
namespace OperatorTower {
constexpr double Duration=12.0, Boarding=2.0, Radius=150.0, Height=50.0;
constexpr int PadCount=3;
constexpr bool Eligible(bool enabled,int round,int half,bool finished,int living){
    return enabled && round>0 && round!=half && !finished && living>0;
}
constexpr bool Inside(double dx,double dy,double dz){
    return dx*dx+dy*dy<=Radius*Radius && dz>=-Height && dz<=Height;
}
constexpr bool Call(int sequence,int requested,int pad,bool active,bool inside,double seal,double now,double end){
    return sequence>0 && sequence==requested && pad>=0 && pad<PadCount && active && inside &&
           seal==0 && now>=end-Duration && now+Boarding<=end;
}
constexpr bool Due(double seal,double now,double end){
    return seal>0 && seal<=end && now>seal;
}
// A late frame uses the previous occupancy sample. Never interpolate a
// successful save from a position first observed after the doors closed.
constexpr bool Board(bool present,bool alive,double sampled,double seal,double now,double end){
    return present && alive && sampled>=seal-Boarding && sampled<=seal && Due(seal,now,end);
}
// Compare walking time with the public cycle. If the doors will close
// before arrival, allow time to call a second cycle. No occupancy input.
constexpr double EscapeCost(double travel,double closingIn,double left,bool cautious,bool threat,int value){
    const bool catchIt=closingIn>0 && travel<=closingIn;
    const double finish=catchIt?closingIn:travel+Boarding;
    const double risk=cautious&&threat?(value>=2000?1.6:0.65):0.0;
    return travel+risk+(finish>left?100.0:0.0);
}
constexpr bool CanPause(double left,double travel,double pause){
    return left>=travel+Boarding+pause+0.75;
}
// Stored exclusively on the owning player state. Never index by seat.
struct Claim {
    int Sequence=0, Crew=-1;
    bool Issue(int sequence,int crew){
        if(Sequence || sequence<=0 || crew<0 || crew>1)return false;
        Sequence=sequence;Crew=crew;return true;
    }
    bool Consume(int next,int crew,bool fresh){
        const bool valid=Sequence>0 && Sequence==next-1 && Crew==crew && !fresh;
        *this=Claim{};
        return valid;
    }
};
}
