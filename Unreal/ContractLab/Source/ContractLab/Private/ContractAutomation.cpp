#include "ContractArchitecture.h"
#include "ProceduralMeshComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ContractMoveMath.h"
#include "ContractWeaponMath.h"
#include "ContractMatchRules.h"
#include "ContractLobby.h"
#include "ContractCombatRules.h"
#include "ContractBreach.h"
#include "ContractSite.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerStart.h"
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
    bool Shell=true;
    TestTrue(TEXT("Fresh helmet saves rifle head hit"),ContractCombat::ApplyHelmet(Damage(Rifle,true,100),Shell)<100);
    TestFalse(TEXT("Helmet breaks on impact"),Shell);
    TestTrue(TEXT("Broken helmet cannot absorb a second hit"),ContractCombat::ApplyHelmet(Damage(Rifle,true,100),Shell)>100);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContractMatchTest,"ContractLab.Match.AuthorityRules",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FContractMatchTest::RunTest(const FString& Parameters){
    using namespace ContractMatch;
    ContractLobby::Room Room;
    Room.Add(0,true);Room.Add(1,false);
    TestFalse(TEXT("Host waits for remote player"),Room.CanStart(true,true));
    Room.ready[1]=1;
    TestFalse(TEXT("Only host can start"),Room.CanStart(true,false));
    TestTrue(TEXT("Ready duel can start"),Room.CanStart(true,true));
    Ledger Bank;Bank.Reset(5);TestEqual(TEXT("Start bank"),Bank.bank,7250);
    TestTrue(TEXT("Rifle purchased"),Bank.Change(0,WeaponPrice(2)));
    TestTrue(TEXT("Merc reserved"),Bank.ChooseOrg(1));const int Before=Bank.bank;Bank.Lock();
    TestFalse(TEXT("No live purchases"),Bank.Change(0,1));TestFalse(TEXT("No live contract refunds"),Bank.ChooseOrg(0));
    TestTrue(TEXT("Merc activates once"),Bank.Activate(1));TestFalse(TEXT("Merc cannot repeat"),Bank.Activate(1));
    Bank.Settle(1,5);Bank.Begin(5);TestEqual(TEXT("No Org refund at settlement"),Bank.bank,Before+6250);
    ContractBreach::Hold Device;
    Device.Update(90.f,1,true,true);
    TestTrue(TEXT("Arm before deadline"),Device.Complete(93.f,false,95.f));
    TestTrue(TEXT("After arm a defender must defuse even against zero attackers"),
        ContractBreach::Wipe(0,1,true)==ContractBreach::Result::Ongoing);
    Device.Cancel();
    Device.Update(123.f,1,true,true);
    TestFalse(TEXT("Charge wins an exact tie"),Device.Complete(128.f,true,128.f));
    Site S;for(int I=0;I<20;++I)S.Step(1,0,.25f);const float Existing=S.capture;
    for(int I=0;I<40;++I)S.Step(4,1,.25f);TestEqual(TEXT("Contested progress pauses"),S.capture,Existing);
    for(int I=0;I<40;++I)S.Step(0,1,.25f);TestEqual(TEXT("Defenders purge progress"),S.capture,0.f);
    for(int I=0;I<48;++I)S.Step(1,0,.25f);TestTrue(TEXT("Uncontested capture wins"),S.capture>.999f);
    TestEqual(TEXT("Halftime sides swap"),Attacker(6),1);TestTrue(TEXT("Knife faster than SMG"),Speed(Knife)>Speed(1));
    Inventory Inv;Inv.Reset();Inv.Save(2,4,10);Inv.Save(Knife,1,0);TestEqual(TEXT("Switching does not refill"),Inv.rounds[2],4);
    TestTrue(TEXT("Look away mitigates flash"),ContractCombat::FlashStrength(100,-1)<ContractCombat::FlashStrength(100,1));
    TestTrue(TEXT("HE damage falls off"),ContractCombat::BlastDamage(200)<ContractCombat::BlastDamage(100));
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
    for(const TCHAR* Name:{TEXT("HeavyRifleBody"),TEXT("HeavyRifleMag"),TEXT("MarksmanBody"),TEXT("KnifeBody"),TEXT("GrenadeBody"),TEXT("FieldSupport"),TEXT("FieldSight"),TEXT("FieldBlade"),TEXT("FieldBladeHand"),TEXT("FieldGlove"),TEXT("FieldSlide"),TEXT("FieldCompact"),TEXT("FieldLatch")}){
        const FString N=FString::Printf(TEXT("SM_%s"),Name),Path=TEXT("/Game/ContractArtV2/Weapons/")+N+TEXT(".")+N;
        if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path)){const FVector Size=Mesh->GetBounds().BoxExtent*2;TestTrue(*Path,Size.GetMax()>2&&Size.GetMax()<150);}else AddError(TEXT("Missing ")+Path);
    }
    for(const TCHAR* Part:{TEXT("Torso"),TEXT("Head"),TEXT("Pelvis"),TEXT("UpperArm"),TEXT("ForeArm"),TEXT("Thigh"),TEXT("Shin")}){
        const FString N=FString::Printf(TEXT("SM_OperatorField%s"),Part);
        const FString Path=TEXT("/Game/ContractArtV2/Operators/")+N+TEXT(".")+N;
        if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path)){
            const FVector Size=Mesh->GetBounds().BoxExtent*2;
            TestTrue(*Path,Size.GetMax()>10&&Size.GetMax()<80);
            if(TestNotNull(TEXT("Operator has physics body setup"),Mesh->GetBodySetup()))TestTrue(TEXT("Operator exact complex collision configured"),Mesh->GetBodySetup()->CollisionTraceFlag!=CTF_UseSimpleAsComplex);
        }else AddError(FString(TEXT("Missing "))+Path);
    }
    for(const TCHAR* Name:{TEXT("MovementLab_Industry"),TEXT("Skirmish_Industry"),TEXT("Takeover_Depot"),TEXT("Contract_Menu"),TEXT("Takeover_Depot_Art"),TEXT("Takeover_Cala_Art"),TEXT("MovementLab_Art"),TEXT("RifleDuel_Pressroom_Art")}){
        const FString Path=FString::Printf(TEXT("/Game/Maps/%s.%s"),Name,Name);
        auto* World=LoadObject<UWorld>(nullptr,*Path);TestNotNull(*Path,World);
        if(World&&World->PersistentLevel&&FString(Name)==TEXT("Takeover_Cala_Art")){
            int32 Groups=0;
            for(AActor* Entry:World->PersistentLevel->Actors)if(auto* Art=Cast<AContractArchitecture>(Entry)){
                ++Groups;
                TestTrue(TEXT("Cala sections loaded"),Art->Geometry && Art->Geometry->GetNumSections()>0);
            }
            TestTrue(TEXT("Cala includes authored architecture"),Groups>=14);
            TestNotNull(TEXT("Menu art"),LoadObject<UTexture2D>(nullptr,TEXT("/Game/ContractKit/HUD/T_Cala.T_Cala")));
        }
        if(World&&World->PersistentLevel&&FString(Name).StartsWith(TEXT("RifleDuel"))){
            int32 West=0,East=0;
            for(AActor* Actor:World->PersistentLevel->Actors)if(auto* Start=Cast<APlayerStart>(Actor)){
                West+=Start->PlayerStartTag==TEXT("Blue")&&Start->GetActorLocation().X<0;
                East+=Start->PlayerStartTag==TEXT("Orange")&&Start->GetActorLocation().X>0;
            }
            TestTrue(TEXT("Pressroom starts"),West==1&&East==1);
        }
        if(World&&World->PersistentLevel&&FString(Name).StartsWith(TEXT("Takeover"))){int32 ACount=0,BCount=0,Blue=0,Orange=0;for(AActor* A:World->PersistentLevel->Actors){
            if(auto* S=Cast<AContractSite>(A)){ACount+=S->SiteIndex==0;BCount+=S->SiteIndex==1;}
            if(auto* Start=Cast<APlayerStart>(A)){Blue+=Start->PlayerStartTag==TEXT("Blue");Orange+=Start->PlayerStartTag==TEXT("Orange");}
        }TestTrue(TEXT("Takeover map has exactly two sites and five starts per side"),ACount==1&&BCount==1&&Blue==5&&Orange==5);}
    }
    for(const TCHAR* Name:{TEXT("Concrete"),TEXT("Floor"),TEXT("Brick"),TEXT("RedBrick"),TEXT("Steel"),TEXT("Asphalt"),TEXT("Corrugated"),TEXT("Roof"),TEXT("Container"),TEXT("Plaster"),TEXT("Sandstone"),TEXT("YellowPlaster"),TEXT("Wood"),TEXT("Pavers"),TEXT("Tiles"),TEXT("CastConcrete"),TEXT("Terrazzo"),TEXT("HonedStone"),TEXT("SatinSteel"),TEXT("CrateWood")}){
        const FString Path=FString::Printf(TEXT("/Game/ContractKit/Materials/M_%s.M_%s"),Name,Name);TestNotNull(*Path,LoadObject<UMaterialInterface>(nullptr,*Path));
        for(const TCHAR* Channel:{TEXT("color"),TEXT("normal"),TEXT("rough")}){
            const FString N=FString::Printf(TEXT("T_%s_%s"),Name,Channel),TP=TEXT("/Game/ContractKit/Textures/")+N+TEXT(".")+N;
            TestNotNull(*TP,LoadObject<UTexture2D>(nullptr,*TP));
        }
    }
    for(const TCHAR* Name:{TEXT("pistol"),TEXT("smg"),TEXT("m4"),TEXT("ak"),TEXT("sniper"),TEXT("knife")}){
        const FString Path=FString::Printf(TEXT("/Game/ContractKit/HUD/T_%s.T_%s"),Name,Name);TestNotNull(*Path,LoadObject<UTexture2D>(nullptr,*Path));
    }
    for(int I=0;I<4;++I)for(int J=0;J<4;++J){
        const FString CueName=FString::Printf(TEXT("S_Foot%d_%d"),I,J);
        const FString Path=FString::Printf(TEXT("/Game/ContractArtV2/Audio/%s.%s"),*CueName,*CueName);
        TestNotNull(*Path,LoadObject<USoundWave>(nullptr,*Path));
    }
    for(const TCHAR* Cue:{TEXT("S_Wound"),TEXT("S_Shell"),TEXT("S_Notify"),TEXT("S_HeadConfirm"),TEXT("S_KillConfirm"),TEXT("S_Reload"),TEXT("S_Hit"),TEXT("S_MagOut"),TEXT("S_Bolt"),TEXT("S_HeavyRifle"),TEXT("S_Marksman"),TEXT("S_Knife"),TEXT("S_Grenade"),TEXT("S_Pin")}){
        const FString Path=FString::Printf(TEXT("/Game/ContractArtV2/Audio/%s.%s"),Cue,Cue);
        TestNotNull(*Path,LoadObject<USoundWave>(nullptr,*Path));
    }
    return true;
}
#endif
