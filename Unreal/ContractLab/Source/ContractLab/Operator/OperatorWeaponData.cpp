#include "OperatorWeaponData.h"
#include "ContractFeedback.h"

FVector2D UOperatorWeaponData::Kick(int32 Shot) const{
    if(Pattern.IsEmpty())return FVector2D::ZeroVector;
    if(Shot<Pattern.Num())return Pattern[FMath::Max(0,Shot)];
    const int32 Loop=FMath::Min(6,Pattern.Num());
    return Pattern[Pattern.Num()-Loop+(Shot-Pattern.Num())%Loop];
}
float UOperatorWeaponData::DamageAt(float Distance,float ZoneScale) const{
    const float Range=FMath::GetMappedRangeValueClamped(FVector2f(FalloffStart,FalloffEnd),FVector2f(1.f,FalloffScale),Distance);
    return Damage*Range*ZoneScale;
}
float UOperatorWeaponData::Spread(float SpeedFraction,bool bAir,bool bCrouched,float Heat) const{
    if(bAir)return SpreadAirborne;
    const float Moving=ContractFeedback::MotionPenalty(SpeedFraction);
    const float Still=SpreadStanding*(bCrouched?CrouchScale:1.f)+FMath::Min(Heat,12.f)*SpreadPerShot;
    return Still+(SpreadRunning-SpreadStanding)*Moving;
}
float UOperatorWeaponData::Cool(float Heat,float Pause) const{
    // Nothing cools during continuous fire. Afterwards the pattern unwinds smoothly,
    // so a short pause returns part of the control rather than all or nothing.
    const float Grace=Interval()*1.6f;
    const float Left=1.f-FMath::Clamp((Pause-Grace)/FMath::Max(.01f,PatternReset),0.f,1.f);
    return Heat*Left;
}
