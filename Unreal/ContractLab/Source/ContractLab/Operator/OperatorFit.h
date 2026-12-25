#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
/** How closely the hit volumes follow the body that is drawn, in the pose it has right now. Used by the scripted check. */
class AOperatorCharacter;class UPhysicsAsset;
namespace OperatorFit {
struct FScore {
    float Missed=1;   // Share of the visible body that a bullet passes through.
    float Extra=1;    // Share of the hit area with nothing visible there.
    int32 Cells=0;
};
/** Outlines both on a 1 cm grid, seen along Way. Carried gear is neither body nor a mistake. Saves the picture when Name is given. */
FScore Outline(AOperatorCharacter& Who,const FVector& Way,UPhysicsAsset* Instead=nullptr,const FString& Name=FString());
}
#endif
