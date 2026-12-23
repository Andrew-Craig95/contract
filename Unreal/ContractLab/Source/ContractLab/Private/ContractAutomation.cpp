#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ContractMoveMath.h"
#include "ContractWeaponMath.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"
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
    for(const TCHAR* Gun:{TEXT("Pistol"),TEXT("SMG"),TEXT("Rifle")}){
        for(const TCHAR* Part:{TEXT("Body"),TEXT("Mag"),TEXT("ArmR"),TEXT("ArmL")}){
            const FString N=FString::Printf(TEXT("SM_%s%s"),Gun,Part);
            const FString Path=TEXT("/Game/ContractArtV2/Weapons/")+N+TEXT(".")+N;
            UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
            if(TestNotNull(*Path,Mesh)){
                const FVector Size=Mesh->GetBounds().BoxExtent*2;
                TestTrue(TEXT("Human-scale weapon part"),Size.GetMax()>2&&Size.GetMax()<150);
                if(FCString::Strcmp(Part,TEXT("Body"))==0)TestTrue(TEXT("Weapon forward axis X"),Size.X>=Size.Y);
            }
        }
        const FString Sound=FString::Printf(TEXT("/Game/ContractArtV2/Audio/S_%s.S_%s"),Gun,Gun);
        TestNotNull(*Sound,LoadObject<USoundWave>(nullptr,*Sound));
    }
    for(const TCHAR* Part:{TEXT("Torso"),TEXT("Head"),TEXT("Pelvis"),TEXT("UpperArm"),TEXT("ForeArm"),TEXT("Thigh"),TEXT("Shin")}){
        const FString N=FString::Printf(TEXT("SM_Operator%s"),Part);
        const FString Path=TEXT("/Game/ContractArtV2/Operators/")+N+TEXT(".")+N;
        if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path)){
            const FVector Size=Mesh->GetBounds().BoxExtent*2;
            TestTrue(*Path,Size.GetMax()>10&&Size.GetMax()<80);
            TestNotNull(TEXT("Operator has physics body setup"),Mesh->GetBodySetup());
        }else AddError(FString(TEXT("Missing "))+Path);
    }
    for(const TCHAR* Name:{TEXT("MovementLab_Industry"),TEXT("Skirmish_Industry")}){
        const FString Path=FString::Printf(TEXT("/Game/Maps/%s.%s"),Name,Name);
        TestNotNull(*Path,LoadObject<UWorld>(nullptr,*Path));
    }
    for(const TCHAR* Cue:{TEXT("S_Reload"),TEXT("S_Hit"),TEXT("S_MagOut"),TEXT("S_Bolt")}){
        const FString Path=FString::Printf(TEXT("/Game/ContractArtV2/Audio/%s.%s"),Cue,Cue);
        TestNotNull(*Path,LoadObject<USoundWave>(nullptr,*Path));
    }
    return true;
}
#endif
