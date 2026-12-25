#pragma once
#include "CoreMinimal.h"

class UOperatorWeaponData;

/** Everything in the shop. Guns are /Game/Operator/Weapons/DA_<Name>, where price and handling are edited. */
namespace OperatorArmory {
    enum EItem : uint8 {Glock,Usp,P250,Revolver,Deagle, Mac10,Ump,Mp5,P90, G36c,Ak,M4,Fal, M249,Scout, Guns, Vest=Guns,FullArmour, Items};
    constexpr uint8 None=255,RangeRifle=200,RangePistol=201;
    constexpr int32 VestPrice=700,HelmetPrice=300,GiveStep=500;

    struct FColumn {const TCHAR* Name;uint8 First,Num;};
    constexpr int32 Columns=5;
    CONTRACTLAB_API const FColumn& Column(int32 I);
    CONTRACTLAB_API UOperatorWeaponData* Gun(uint8 Item);
    /** Pistols go in the second hand slot, everything else in the first. */
    inline int32 SlotOf(uint8 Item){return Item<=Deagle||Item==RangePistol?1:0;}
    /** What everyone starts with for free. */
    inline uint8 Free(bool bAttack){return bAttack?Glock:Usp;}
}
