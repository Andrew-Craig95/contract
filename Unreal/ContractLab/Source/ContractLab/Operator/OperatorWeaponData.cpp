#include "OperatorWeaponData.h"
#include "OperatorPresentation.h"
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
namespace{
float Ease(float X){X=FMath::Clamp(X,0.f,1.f);return X*X*(3-2*X);}
/** How far a revolver's cylinder has swung out during a reload. */
float SwungOut(float T,const FVector& Cue){return T<0?0:Ease((T-Cue.X+.09f)/.08f)*(1-Ease((T-Cue.Z+.08f)/.08f));}
constexpr float SwingAngle=88.f;const FVector Hinge(.9f,0,4.6f);   // It hangs on an arm below the barrel, on the left.
}
FVector UOperatorWeaponData::MagMove(float T,bool& bShown) const{
    bShown=true;const float Out=ReloadCues.X,In=ReloadCues.Y;
    const bool Loose=BoltKind==EOperatorBolt::Cylinder;FVector Open=FVector::ZeroVector;
    if(Loose){
        // Loose rounds on a loader. They are only there between the belt and the open cylinder.
        const FQuat Swing(FVector::YAxisVector,FMath::DegreesToRadians(SwingAngle*SwungOut(T,ReloadCues)));Open=Hinge+Swing.RotateVector(BoltAxis-Hinge)-BoltAxis;
        bShown=T>In-.17f&&T<In+.05f;
    }
    if(T<=Out||T>=In)return Open;
    // Out along its own line, away to the belt, and a fresh one back the same way.
    const bool Above=MagWay.Z<0;const float Reach=Above||Loose?7:11;const FVector Clear=MagWay*-Reach,Belt=Clear+(Above?FVector(16,-8,-20):FVector(9,-15,-24));
    const float Gone=Out+.15f,Back=FMath::Max(In-.17f,Gone);if(!Loose)bShown=T<Gone||T>Back;
    if(T<Gone){const float A=FMath::Square(FMath::Clamp((T-Out)/.06f,0.f,1.f));return Open+FMath::Lerp(Clear*A,Belt,Ease((T-Out-.045f)/.10f));}
    if(T<In-.05f)return Open+FMath::Lerp(Belt,Clear,Ease((T-Back)/FMath::Max(.02f,In-.05f-Back)));
    return Open+Clear*(1-FMath::Square((T-In+.05f)/.05f));
}
float UOperatorWeaponData::BoltPull(float T,bool bEmpty) const{
    if(BoltKind==EOperatorBolt::Cylinder||BoltKind==EOperatorBolt::None)return 0;
    const float Snap=T<ReloadCues.Z?1:1-FMath::Clamp((T-ReloadCues.Z)*ReloadTime/.035f,0.f,1.f);
    if(bBoltLock&&(bEmpty||T>=ReloadCues.Z))return T<0||bEmpty?Snap:0;
    if(T<0||Grip==EOperatorGrip::Pistol)return 0;
    const float From=ReloadCues.Y+.09f;return Ease((T-From)/FMath::Max(.03f,ReloadCues.Z-.015f-From))*Snap;
}
FTransform UOperatorWeaponData::BoltMove(float ShotAge,float T,bool bEmpty,int32 Shots) const{
    const FVector Way=FVector::YAxisVector;
    auto Around=[&](float Degrees,const FVector& Line){const FQuat Q(Way,FMath::DegreesToRadians(Degrees));return FTransform(Q,Line-Q.RotateVector(Line));};
    if(BoltKind==EOperatorBolt::Cylinder){
        const float Turned=60*(Shots%6-1+Ease(ShotAge/.09f));   // A sixth of a turn with each shot.
        return Around(Turned,BoltAxis)*Around(SwingAngle*SwungOut(T,ReloadCues),Hinge);
    }
    float Back=BoltPull(T,bEmpty),Lift=0;
    if(BoltKind==EOperatorBolt::Turn){
        // Up, back, forward and down again, once the shot is over or the magazine is in.
        Back=0;
        auto Work=[&](float Part){Lift=FMath::Max(Lift,Ease(Part/.2f)*(1-Ease((Part-.8f)/.2f)));Back=FMath::Max(Back,Ease((Part-.18f)/.3f)*(1-Ease((Part-.52f)/.3f)));};
        Work((ShotAge-.26f)/FMath::Clamp(Interval()-.34f,.1f,.62f));if(T>=0)Work((T-ReloadCues.Y-.06f)/(ReloadCues.Z-ReloadCues.Y-.01f));
    }else if(BoltKind!=EOperatorBolt::Handle&&ShotAge>=0){
        const float Cycle=FMath::Clamp(Interval()*.85f,.05f,.09f),A=ShotAge/Cycle;
        static const FName M4(TEXT("DA_M4"));
        // The empty lock used to teleport the carrier straight to the rear.
        // Give it the same extraction stroke as a full magazine.
        if(GetFName()==M4&&T<0)Back=OperatorPresentation::Carrier(A,bBoltLock&&bEmpty);
        else Back=FMath::Max(Back,A<.3f?A/.3f:1-FMath::Clamp((A-.3f)/.7f,0.f,1.f));
    }
    FTransform Turned=Around(60*Lift,BoltAxis);Turned.AddToTranslation(Way*-BoltTravel*Back);return Turned;
}
