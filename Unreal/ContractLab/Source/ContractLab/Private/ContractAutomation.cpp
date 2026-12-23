#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ContractMoveMath.h"
#include "ContractWeaponMath.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Sound/SoundWave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContractMotorTest,"ContractLab.Movement.Motor",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FContractMotorTest::RunTest(const FString& Parameters){
    using namespace ContractMotor;
    V2 v{0,0};for(int i=0;i<128;i++)v=Step(v,{1,0},1,550,true,1.f/128.f);
    TestTrue(TEXT("Run reaches 550 cm/s"),std::abs(Length(v)-550.f)<1.f);
    V2 hop=Step(v,{1,0},1,550,false,1.f/128.f);
    TestTrue(TEXT("Forward jump does not add speed"),std::abs(Length(v)-Length(hop))<.01f);
    for(int i=0;i<128;i++)v=Step(v,{0,0},0,550,true,1.f/128.f);
    TestTrue(TEXT("Release friction stops"),Length(v)<1.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContractWeaponTest,"ContractLab.Weapons.Math",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FContractWeaponTest::RunTest(const FString& Parameters){
    using namespace ContractWeapon;
    auto Rifle=Get(Type::Rifle), SMG=Get(Type::SMG);
    TestTrue(TEXT("SMG fires faster"),Interval(SMG)<Interval(Rifle));
    TestTrue(TEXT("Standing still has tighter spread"),Spread(Rifle,0,false,0)<Spread(Rifle,1,false,0));
    TestTrue(TEXT("Airborne penalty"),Spread(Rifle,1,false,0)<Spread(Rifle,1,true,0));
    TestTrue(TEXT("Rifle headshot lethal close"),Damage(Rifle,true,100)>100);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContractContentTest,"ContractLab.Content.Imported",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FContractContentTest::RunTest(const FString& Parameters){
    for(const TCHAR* Name:{TEXT("Pistol"),TEXT("SMG"),TEXT("Rifle"),TEXT("PistolFP"),TEXT("SMGFP"),TEXT("RifleFP")}){
        const FString Path=FString::Printf(TEXT("/Game/ContractArt/Weapons/SM_%s.SM_%s"),Name,Name);
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(TestNotNull(*Path,Mesh)){
            const FVector Size=Mesh->GetBounds().BoxExtent*2;
            TestTrue(TEXT("Imported weapon is human-scale"),Size.GetMax()>10&&Size.GetMax()<150);
            if(!FString(Name).EndsWith(TEXT("FP")))TestTrue(TEXT("Weapon forward axis X"),Size.X>=Size.Y);
        }
    }
    for(const TCHAR* Name:{TEXT("MovementLab"),TEXT("Skirmish")}){
        const FString Path=FString::Printf(TEXT("/Game/Maps/%s.%s"),Name,Name);
        TestNotNull(*Path,LoadObject<UWorld>(nullptr,*Path));
    }
    TestNotNull(TEXT("Rifle audio"),LoadObject<USoundWave>(nullptr,TEXT("/Game/ContractArt/Audio/S_Rifle.S_Rifle")));
    return true;
}
#endif
