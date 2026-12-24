#pragma once
#include "CoreMinimal.h"

/** Damped spring with a fixed step, so the motion is the same at 60 and 360 fps. */
struct FOperatorSpring {
    FVector Value=FVector::ZeroVector,Speed=FVector::ZeroVector;
    float Carry=0;
    void Step(const FVector& Target,float Stiffness,float Damping,float Dt){
        constexpr float H=1.f/240.f;
        for(Carry=FMath::Min(Carry+Dt,.1f);Carry>=H;Carry-=H){
            Speed+=((Target-Value)*Stiffness-Speed*Damping)*H;
            Value+=Speed*H;
        }
    }
};
/** First-person gun motion. Cosmetic: nothing here moves the camera or the bullet. */
struct FOperatorView {
    FOperatorSpring Sway,KickMove,KickTurn,Landing,Lean;
    FRotator LastAim=FRotator::ZeroRotator;
    bool bPrimed=false;

    void Kick(const FVector& Amount,FRandomStream& Dice){
        KickMove.Speed+=FVector(-Amount.X*46,Dice.FRandRange(-.25f,.25f)*Amount.X*18,Amount.X*7);
        KickTurn.Speed+=FVector(Amount.Y*62,Dice.FRandRange(-.55f,.55f)*Amount.Y*40,Dice.FRandRange(-1.f,1.f)*Amount.Z*70);
    }
    void Land(float FallSpeed){Landing.Speed.Z-=FMath::Clamp(FallSpeed*.085f,0.f,75.f);}

    /** Offset in camera space: X forward, Y right, Z up. */
    FTransform Update(const FRotator& Aim,const FVector2f& Velocity,float RunSpeed,float Gait,bool bGround,float Crouch,float Clock,float Dt){
        if(!bPrimed){LastAim=Aim;bPrimed=true;}
        const FRotator Turn=(Aim-LastAim).GetNormalized();LastAim=Aim;
        const float Rate=1.f/FMath::Max(Dt,.001f);
        // The gun trails a fast turn slightly, then catches up.
        Sway.Step(FVector(FMath::Clamp(-Turn.Pitch*Rate*.0085f,-2.6f,2.6f),FMath::Clamp(-Turn.Yaw*Rate*.0085f,-3.2f,3.2f),0),190,21,Dt);
        KickMove.Step(FVector::ZeroVector,310,25,Dt);
        KickTurn.Step(FVector::ZeroVector,260,22,Dt);
        Landing.Step(FVector::ZeroVector,170,19,Dt);
        const float Along=Velocity.X/FMath::Max(1.f,RunSpeed),Across=Velocity.Y/FMath::Max(1.f,RunSpeed);
        Lean.Step(FVector(Along,Across,bGround?0.f:1.f),120,20,Dt);
        const float Pace=bGround?FMath::Clamp(FVector2f(Along,Across).Size(),0.f,1.f):0.f;
        const float Step=Gait*2*PI;
        const FVector Bob(0,FMath::Sin(Step)*.55f*Pace,-FMath::Abs(FMath::Cos(Step))*.62f*Pace+.3f*Pace);
        const float Breath=FMath::Sin(Clock*1.7f)*.07f*(1-Pace);
        const FVector Move=Bob+KickMove.Value+FVector(-.7f*Lean.Value.X,-.55f*Lean.Value.Y,Breath-.9f*Lean.Value.Z+Landing.Value.Z-.5f*Crouch);
        const FRotator Rot(Sway.Value.X+KickTurn.Value.X+Landing.Value.Z*.55f+1.1f*Lean.Value.Z,
            Sway.Value.Y+KickTurn.Value.Y+FMath::Sin(Step)*.25f*Pace,
            KickTurn.Value.Z+Lean.Value.Y*2.1f+Sway.Value.Y*.6f-2.2f*Crouch);
        return FTransform(Rot,Move);
    }
};
