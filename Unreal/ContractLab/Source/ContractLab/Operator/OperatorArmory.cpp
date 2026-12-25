#include "OperatorArmory.h"
#include "OperatorWeaponData.h"

namespace OperatorArmory {
const FColumn& Column(int32 I){
    static const FColumn All[Columns]={{TEXT("PISTOLS"),Glock,5},{TEXT("SMGS"),Mac10,4},{TEXT("RIFLES"),G36c,4},{TEXT("HEAVY"),M249,2},{TEXT("ARMOUR"),Vest,2}};
    return All[FMath::Clamp(I,0,Columns-1)];
}
UOperatorWeaponData* Gun(uint8 Item){
    static const TCHAR* Names[Guns]={TEXT("Glock"),TEXT("USP"),TEXT("P250"),TEXT("Revolver"),TEXT("Deagle"),TEXT("MAC10"),TEXT("UMP"),TEXT("MP5"),TEXT("P90"),TEXT("G36C"),TEXT("AK"),TEXT("M4"),TEXT("FAL"),TEXT("M249"),TEXT("Scout")};
    const TCHAR* Name=Item<Guns?Names[Item]:Item==RangeRifle?TEXT("Rifle"):Item==RangePistol?TEXT("Pistol"):nullptr;
    if(!Name)return nullptr;
    static TMap<uint8,TWeakObjectPtr<UOperatorWeaponData>> Known;
    if(auto* Found=Known.Find(Item);Found&&Found->IsValid())return Found->Get();
    auto* W=LoadObject<UOperatorWeaponData>(nullptr,*FString::Printf(TEXT("/Game/Operator/Weapons/DA_%s.DA_%s"),Name,Name));
    if(W){W->AddToRoot();Known.Add(Item,W);}
    else{UE_LOG(LogTemp,Error,TEXT("OPERATOR missing DA_%s. Run Tools/SetupOperator.ps1"),Name);}
    return W;
}
}
