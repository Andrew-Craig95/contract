#include "ContractBot.h"
#include "ContractCharacter.h"
#include "ContractGame.h"
#include "ContractGrenade.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AContractBot::AContractBot(){
    bWantsPlayerState=true;
    PrimaryActorTick.bCanEverTick=true;
}
void AContractBot::Prepare(int32 SlotIndex,int32 Level,TSharedPtr<ContractBots::Routes> Field){
    Slot=SlotIndex;Skill=ContractBots::Difficulty(Level);Routes=Field;
}
void AContractBot::ResetFight(){
    Travel=FVector::ZeroVector;Enemy.Reset();BurstLeft=0;
    bOuterRoute=ContractBots::Routes::OuterSlot(Slot);
    ScanAt=GetWorld()->GetTimeSeconds()+Slot*.04f;
    FireAt=0.f;
}
void AContractBot::Tick(float Dt){
    Super::Tick(Dt);
    auto* Self=Cast<AContractCharacter>(GetPawn());
    if(!Self||!Self->CanAct()||!Routes.IsValid())return;
    const float Now=GetWorld()->GetTimeSeconds();
    if(Now>=ScanAt){ScanAt=Now+.05f;Think(Self,Now);}
    if(!Travel.IsNearlyZero())Self->AddMovementInput(Travel);
}
void AContractBot::Think(AContractCharacter* Self,float Now){
    Travel=FVector::ZeroVector;
    auto* GS=GetWorld()->GetGameState<AContractState>();
    if(!GS||GS->Phase!=EContractPhase::Live)return;
    Self->bWantsDevice=false;
    if(Self->BlindEndServerTime>GS->GetServerWorldTimeSeconds()&&Self->BlindStrength>.1f){
        Enemy.Reset();return;
    }
    const FVector Eye=Self->GetPawnViewLocation(),Here=Self->GetActorLocation();
    const bool Attacking=Self->Team==GS->AttackTeam;
    const int Site=GS->bBreach&&GS->ArmedSite>=0?GS->ArmedSite:
        ContractBots::Objective(Attacking,Slot,GS->Round,GS->ProgressA,GS->ProgressB);
    // Keep the split only for the opening. Rotate directly on objective pressure.
    if(!Attacking||GS->ArmedSite>=0||GS->ProgressA>=20||GS->ProgressB>=20)bOuterRoute=false;
    const auto Goal=Routes->AimPoint(Site,Slot,{float(Here.X),float(Here.Y)},bOuterRoute);
    const FVector Delta=FVector(Goal.x,Goal.y,Here.Z)-Here;
    FVector Separate=FVector::ZeroVector;
    AContractCharacter* Seen=nullptr;
    double Nearest=1.e12;
    const FVector Forward=Self->GetActorForwardVector();
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
        AContractCharacter* Other=*It;
        if(Other==Self||!Other->IsAlive())continue;
        const FVector Away=Here-Other->GetActorLocation();
        if(Other->Team==Self->Team){
            if(Away.SizeSquared2D()<115*115)Separate+=Away.GetSafeNormal2D();
            continue;
        }
        const FVector Target=Other->GetActorLocation()+FVector(0,0,18);
        const double D=Away.SizeSquared();
        if(D>=Nearest||(D>450*450&&FVector::DotProduct(Forward,-Away.GetSafeNormal2D())<.1))continue;
        bool Obscured=false;
        for(TActorIterator<AContractGrenade> G(GetWorld());G;++G){
            if(G->Type==2&&G->bDetonated&&FMath::PointDistToSegment(G->GetActorLocation(),Eye,Target)<AContractGrenade::SmokeRadius){
                Obscured=true;break;
            }
        }
        if(Obscured)continue;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ContractBotSight),true,Self);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,Query)&&Hit.GetActor()!=Other)continue;
        Seen=Other;Nearest=D;
    }
    if(GS->bBreach&&Self->UseSite==Site&&!Self->bReloading){
        const bool Desperate=GS->Seconds<=(Attacking?4:6);
        if(!Seen||Desperate||Self->UseStart>=0){
            Self->bWantsDevice=true;
            // A backup can take over on the next tick if the operator falls.
            return;
        }
    }
    if(Self->Ammo==0&&!Self->bReloading)Self->BotReload();
    if(Enemy.Get()!=Seen){
        Enemy=Seen;FireAt=Now+Skill.reaction;BurstLeft=0;
    }
    FVector Facing;
    if(Seen){
        Facing=Seen->GetActorLocation()+FVector(0,0,18)-Eye;
        if(Now>=FireAt&&!Self->bReloading&&Self->Ammo>0){
            if(BurstLeft<=0)BurstLeft=Self->WeaponIndex==0?2:FMath::RandRange(3,5);
            const FVector Shot=FMath::VRandCone(Facing.GetSafeNormal(),FMath::DegreesToRadians(Skill.scatter));
            SetControlRotation(Shot.Rotation());
            Self->BotShoot(Shot);
            const auto Gun=ContractWeapon::Get(static_cast<ContractWeapon::Type>(Self->WeaponIndex));
            FireAt=Now+(--BurstLeft>0?ContractWeapon::Interval(Gun):Skill.pause);
        }
    }else{
        const bool Moving=Delta.SizeSquared2D()>18*18;
        if(Moving)Travel=(Delta.GetSafeNormal2D()+Separate*.36f).GetSafeNormal2D();
        Facing=Moving?Travel:FVector(Attacking?1:-1,0,0);
    }
    const FRotator Aim=Facing.Rotation();
    SetControlRotation(Aim);
    Self->SetActorRotation(FRotator(0,Aim.Yaw,0));
}

void AContractGameMode::StartOffline(){
    if(GetNetMode()!=NM_Standalone||!bTakeover||bMatchStarted||!Bots.IsEmpty())return;
    auto* GS=GetGameState<AContractState>();
    auto* Local=GetWorld()->GetFirstPlayerController();
    if(!GS||!Local||!Local->GetPlayerState<AContractPlayerState>())return;
    auto Field=MakeShared<ContractBots::Routes>();
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
        if(!It->GetActorEnableCollision())continue;
        const FBox Box=It->GetComponentsBoundingBox(false);
        if(!Box.IsValid)continue;
        const FVector At=Box.GetCenter(),Size=Box.GetSize();
        Field->Block(At.X,At.Y,At.Z,Size.X,Size.Y,Size.Z);
        if(It->ActorHasTag(TEXT("OuterA")))Field->SetGate(0,{float(At.X),float(At.Y)});
        if(It->ActorHasTag(TEXT("OuterB")))Field->SetGate(1,{float(At.X),float(At.Y)});
    }
    if(!Field->Build(0,{float(GS->SiteA.X),float(GS->SiteA.Y)})||
       !Field->Build(1,{float(GS->SiteB.X),float(GS->SiteB.Y)})){
        UE_LOG(LogTemp,Error,TEXT("CONTRACT_BOTS no walking space at terminal"));return;
    }
    int32 Level=UGameplayStatics::GetIntOption(OptionsString,TEXT("Bots"),2);
    for(int32 Index=1;Index<10;++Index){
        auto* Bot=GetWorld()->SpawnActor<AContractBot>();
        auto* PS=Bot?Bot->GetPlayerState<AContractPlayerState>():nullptr;
        if(!PS){UE_LOG(LogTemp,Error,TEXT("CONTRACT_BOTS player state unavailable at %d"),Index);return;}
        PS->Team=Index/5;PS->SetPlayerName(FString::Printf(TEXT("BOT %s %d"),Index<5?TEXT("Blue"):TEXT("Orange"),Index%5+1));
        PS->bLobbyReady=true;
        Bot->Prepare(Index%5,Level,Field);
        Bots.Add(Bot);
    }
    StartMatch();
    UE_LOG(LogTemp,Display,TEXT("CONTRACT_BOTS start level=%d bots=%d blue=%d orange=%d"),Level,Bots.Num(),GS->BlueAlive,GS->OrangeAlive);
}

void AContractGameMode::ShopOffline(){
    if(Bots.IsEmpty())return;
    auto* GS=GetGameState<AContractState>();
    if(!GS)return;
    // Reserve the human's full share and first choice of crew service.
    const int32 Shares[]={FMath::Max(0,(Budgets[0].bank-2400)/4),Budgets[1].bank/5};
    for(const auto& Entry:Bots){
        auto* Bot=Entry.Get();
        auto* P=Cast<AContractCharacter>(Bot->GetPawn());
        if(!P)continue;
        Bot->ResetFight();
        const int32 Allowance=Shares[P->Team];
        const int32 Id=P->CarriedPrimary?0:ContractBots::Buy(Allowance,Bot->Slot,GS->Round);
        if(Id)BuyWeapon(P,Id);
        if(Allowance-ContractMatch::WeaponPrice(Id)>=ContractMatch::ArmourPrice)BuyArmour(P);
    }
    if(Budgets[1].bank>=ContractMatch::OrgPrice(1,5))Budgets[1].ChooseOrg(1);
    UE_LOG(LogTemp,Display,TEXT("CONTRACT_BOTS bought round=%d blueBank=%d orangeBank=%d"),GS->Round,Budgets[0].bank,Budgets[1].bank);
}
