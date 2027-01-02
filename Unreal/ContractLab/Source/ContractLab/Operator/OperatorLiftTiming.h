#pragma once
#include "CoreMinimal.h"

/** What a lift looks like at a given moment. Pure, and worked out from two server times, so late joiners and replays see the same thing. */
namespace OperatorLift {
    enum class EState : uint8 {Locked,Ready,Opening,Boarding,Closing,Sealed,Resetting};
    /** All a screen needs to draw one lift. Whoever owns extraction fills this in; the lift never decides anything. */
    struct FCue {
        int32 Cycle=0;             // Counts up with every accepted call.
        double CalledAt=0,SealsAt=0;   // Server times. SealsAt is when whoever is inside departs. 0 before the first call.
        double Deadline=0;         // End of extraction, 0 for none. Only for the last safe call on the board.
        bool bArmed=false;         // Takes calls.
    };
    constexpr double Window=2,Open=.35,Close=.7,Hold=1.5,Reset=.6;
    constexpr float HalfPad=130;       // Inside the painted border, from the pad's middle.

    inline EState StateAt(const FCue& C,double Now){
        if(C.SealsAt>0&&Now>=C.CalledAt){
            if(Now<C.SealsAt)return Now>=C.SealsAt-Close?EState::Closing:Now<C.CalledAt+Open?EState::Opening:EState::Boarding;
            if(Now<C.SealsAt+Hold)return EState::Sealed;
            if(Now<C.SealsAt+Hold+Reset)return EState::Resetting;
        }
        return C.bArmed&&(C.Deadline<=0||Now+Window<=C.Deadline)?EState::Ready:EState::Locked;
    }
    /** How far the doors to the car stand open. */
    inline float Doors(const FCue& C,double Now){
        switch(StateAt(C,Now)){
        case EState::Opening:return FMath::SmoothStep(0.,1.,(Now-C.CalledAt)/Open);
        case EState::Boarding:return 1;
        case EState::Closing:return 1-FMath::SmoothStep(0.,1.,(Now-C.SealsAt+Close)/Close);
        default:return 0;}
    }
    /** How far down the shutters are. They reach the floor exactly at the seal. */
    inline float Shutters(const FCue& C,double Now){
        switch(StateAt(C,Now)){
        case EState::Closing:return float(FMath::Square((Now-C.SealsAt+Close)/Close));
        case EState::Sealed:return 1;
        case EState::Resetting:return 1-FMath::SmoothStep(0.,1.,(Now-C.SealsAt-Hold)/Reset);
        default:return 0;}
    }
    /** What is left of the boarding window, 1 to 0. */
    inline float Left(const FCue& C,double Now){return C.SealsAt>C.CalledAt?float(FMath::Clamp((C.SealsAt-Now)/(C.SealsAt-C.CalledAt),0.,1.)):0;}
}
