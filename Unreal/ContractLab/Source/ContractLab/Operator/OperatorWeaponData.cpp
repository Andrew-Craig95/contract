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
FVector UOperatorWeaponData::MagMove(float T,bool& bShown) const{
    bShown=true;const float Out=ReloadCues.X,In=ReloadCues.Y;if(T<=Out||T>=In)return FVector::ZeroVector;
    auto Ease=[](float X){X=FMath::Clamp(X,0.f,1.f);return X*X*(3-2*X);};
    // Out along its own line, away to the belt, and a fresh one back the same way.
    const bool Above=MagWay.Z<0;const float Reach=Above?7:11;const FVector Clear=MagWay*-Reach,Belt=Clear+(Above?FVector(16,-8,-20):FVector(9,-15,-24));
    const float Gone=Out+.15f,Back=In-.17f;bShown=T<Gone||T>Back;
    if(T<Gone){const float A=FMath::Square(FMath::Clamp((T-Out)/.06f,0.f,1.f));return FMath::Lerp(Clear*A,Belt,Ease((T-Out-.045f)/.10f));}
    if(T<In-.05f)return FMath::Lerp(Belt,Clear,Ease((T-Back)/.11f));
    return Clear*(1-FMath::Square((T-In+.05f)/.05f));
}
