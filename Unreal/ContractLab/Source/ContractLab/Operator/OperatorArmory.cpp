#include "OperatorArmory.h"
#include "OperatorWeaponData.h"

namespace OperatorArmory {
const FColumn& Column(int32 I){
    static const FColumn All[Columns]={{TEXT("PISTOLS"),Glock,5},{TEXT("SMGS"),Mac10,4},{TEXT("RIFLES"),G36c,4},{TEXT("HEAVY"),M249,2},{TEXT("ARMOUR"),Vest,2},{TEXT("GEAR"),Flash,5}};
    return All[FMath::Clamp(I,0,Columns-1)];
}
const FNade& Nade(int32 Kind){
    static const FNade All[Grenades]={
        {TEXT("Flash"),TEXT("Z"),TEXT("Blinds whoever is looking at it, you included"),200,2},
        {TEXT("Smoke"),TEXT("C"),TEXT("Blocks the view for 16 seconds"),300,1},
        {TEXT("Frag"),TEXT("X"),TEXT("Hurts most up close. Armour takes some of it"),300,1},
        {TEXT("Fire"),TEXT("V"),TEXT("Burns on the ground for 6 seconds. Clears a ring"),500,1}};
    return All[FMath::Clamp(Kind,0,Grenades-1)];
}
FString NameOf(uint8 Item){
    if(Item<Guns){const auto* W=Gun(Item);return W?W->DisplayName.ToString():TEXT("?");}
    if(Item==Knife)return TEXT("Knife");
    if(Item==Toolkit)return TEXT("Kit");
    if(Item>=Items)return TEXT("?");
    return Item==Vest?TEXT("Vest"):Item==FullArmour?TEXT("Vest + helmet"):FString(Nade(Item-Flash).Name);
}
UOperatorWeaponData* Gun(uint8 Item){
    static const TCHAR* Names[Guns]={TEXT("Glock"),TEXT("USP"),TEXT("P250"),TEXT("Revolver"),TEXT("Deagle"),TEXT("MAC10"),TEXT("UMP"),TEXT("MP5"),TEXT("P90"),TEXT("G36C"),TEXT("AK"),TEXT("M4"),TEXT("FAL"),TEXT("M249"),TEXT("Scout")};
    const TCHAR* Name=Item<Guns?Names[Item]:Item==RangeRifle?TEXT("Rifle"):Item==RangePistol?TEXT("Pistol"):Item==Knife?TEXT("Knife"):nullptr;
    if(!Name)return nullptr;
    static TMap<uint8,TWeakObjectPtr<UOperatorWeaponData>> Known;
    if(auto* Found=Known.Find(Item);Found&&Found->IsValid())return Found->Get();
    auto* W=LoadObject<UOperatorWeaponData>(nullptr,*FString::Printf(TEXT("/Game/Operator/Weapons/DA_%s.DA_%s"),Name,Name));
    if(W){W->AddToRoot();Known.Add(Item,W);}
    else{UE_LOG(LogTemp,Error,TEXT("OPERATOR missing DA_%s. Run Tools/SetupOperator.ps1"),Name);}
    return W;
}
}
