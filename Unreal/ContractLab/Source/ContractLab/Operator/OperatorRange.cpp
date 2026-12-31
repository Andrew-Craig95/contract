#include "OperatorRange.h"
#include "OperatorAudio.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorWeaponData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/** The targets of the hit test: one stands, one strafes, one keeps ducking, one strafes past a wall. The rest wait indoors. */
namespace OperatorHits{
bool Wanted(){static const bool On=FParse::Param(FCommandLine::Get(),TEXT("OperatorHits"));return On;}
static const FVector Homes[]={{0,-450,92},{0,0,92},{0,450,92},{0,-900,92},{-2300,1550,92},{-1700,1550,92}};
void Cover(UWorld* World){   // Built alike on both ends.
    auto* Wall=World->SpawnActor<AStaticMeshActor>(FVector(-150,-820,115),FRotator::ZeroRotator);auto* M=Wall->GetStaticMeshComponent();
    M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));Wall->SetActorScale3D(FVector(.2,1.1,2.3));
}
}
AOperatorRange::AOperatorRange(){
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AOperatorCharacter::StaticClass();
    PlayerControllerClass=AOperatorController::StaticClass();
    HUDClass=AOperatorHUD::StaticClass();
}
void AOperatorRange::StartPlay(){
    Super::StartPlay();
#if !UE_BUILD_SHIPPING
    if(GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("OperatorStartTrial")))
        StartTrial.Begin(FMath::RandRange(0,5));
#endif
    TArray<ATargetPoint*> Points;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("Dummy")))Points.Add(*It);
    // The last tag is the order, so check scripts always meet the same dummy.
    Points.Sort([](const ATargetPoint& A,const ATargetPoint& B){return A.Tags.Last().ToString()<B.Tags.Last().ToString();});
    for(const auto* Point:Points){
        FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        FDummy D;D.Home=Point->GetActorTransform();if(OperatorHits::Wanted())D.Home.SetLocation(OperatorHits::Homes[FMath::Min(Dummies.Num(),5)]);
        D.Body=GetWorld()->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),D.Home,P);
        D.Strafe=Point->ActorHasTag(TEXT("Strafe"))?1:0;
        if(D.Body.IsValid())D.Body->SetTeam(1,Dummies.Num());   // Practise on what you meet in a match.
        D.bCrouch=Point->ActorHasTag(TEXT("Crouch"));D.bShooter=Point->ActorHasTag(TEXT("Shooter"));
        if(OperatorHits::Wanted()){D.Strafe=Dummies.Num()==1||Dummies.Num()==3;D.bCrouch=D.bShooter=false;if(D.Body.IsValid())D.Body->SetCanBeDamaged(false);}
        Dummies.Add(D);
    }
    if(OperatorHits::Wanted())OperatorHits::Cover(GetWorld());
#if !UE_BUILD_SHIPPING
    if(GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("OperatorWeaponTrial"))){
        if(StartTrial.enabled||OperatorHits::Wanted()){
            UE_LOG(LogTemp,Warning,TEXT("M4 trial disabled while another range experiment is active"));
        }else BeginM4Trial();
    }
#endif
    UE_LOG(LogTemp,Display,TEXT("OPERATOR range dummies=%d"),Dummies.Num());
}
void AOperatorRange::ResetAll(){
    for(auto& D:Dummies)if(auto* B=D.Body.Get()){B->Revive(D.Home);D.DownAt=-1;}
#if !UE_BUILD_SHIPPING
    if(M4Trial.Active())M4TargetGear();
#endif
}
void AOperatorRange::Tick(float Dt){
    Super::Tick(Dt);
#if !UE_BUILD_SHIPPING
    if(StartTrial.enabled && GetNetMode()==NM_Standalone)
        UpdateTrial(Cast<AOperatorController>(GetWorld()->GetFirstPlayerController()));
#endif
    const float Now=GetWorld()->GetTimeSeconds();
    const APawn* Player=nullptr;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* PC=It->Get();auto* C=PC?Cast<AOperatorCharacter>(PC->GetPawn()):nullptr;if(!C)continue;
        if(C->Team<0)C->SetTeam(0,0);
        if(!Player)Player=C;
        if(OperatorHits::Wanted()&&C->Gun->Loaded()<5)C->Gun->Refill();
        if(C->IsAlive()){Down.Remove(PC);continue;}
        float& Since=Down.FindOrAdd(PC,Now);
        if(Now-Since>2.5f){AActor* Start=FindPlayerStart(PC);C->Revive(Start?Start->GetActorTransform():C->GetActorTransform());Down.Remove(PC);}
    }
    if(OperatorHits::Wanted()&&Dummies.Num()>2)Dummies[2].bCrouch=FMath::Fmod(Now,1.5f)<.75f;
    for(auto& D:Dummies){
        auto* B=D.Body.Get();if(!B)continue;
        if(!B->IsAlive()){
            if(D.DownAt<0)D.DownAt=Now;
            float Wait=3.f;
#if !UE_BUILD_SHIPPING
            if(M4Trial.Active()&&B==Dummy(0))Wait=1.f;
#endif
            if(Now-D.DownAt>Wait){
                B->Revive(D.Home);D.DownAt=-1;
#if !UE_BUILD_SHIPPING
                if(M4Trial.Active()&&B==Dummy(0))M4TargetGear();
#endif
            }
            continue;
        }
        if(D.bCrouch!=B->bIsCrouched){if(D.bCrouch)B->Crouch();else B->UnCrouch();}
        if(D.Strafe!=0){
            const float Along=FVector::DotProduct(B->GetActorLocation()-D.Home.GetLocation(),B->GetActorRightVector());
            if(FMath::Abs(Along)>260&&Along*D.Strafe>0)D.Strafe=-D.Strafe;
            B->AddMovementInput(B->GetActorRightVector(),D.Strafe);
        }
        if(D.bShooter&&bShooterActive&&Player&&Now>=D.NextShot){
            // Deliberate near misses, for judging direction, distance and crack.
            const FVector Side=B->GetActorRightVector()*(D.Burst%2?95:-95)+FVector(0,0,FMath::FRandRange(-20.f,45.f));
            B->Gun->FireAt(Player->GetPawnViewLocation()+Side,true);
            D.NextShot=Now+(++D.Burst%5?.1f:1.4f);
        }
    }
}

void AOperatorController::SetupInputComponent(){
    Super::SetupInputComponent();
#if !UE_BUILD_SHIPPING
    if(GetNetMode()==NM_Standalone && (FParse::Param(FCommandLine::Get(),TEXT("OperatorStartTrial"))||
        FParse::Param(FCommandLine::Get(),TEXT("OperatorWeaponTrial")))){
        auto BindTrial=[this](FKey Button,ContractStartTrial::Action Action){
            FInputKeyBinding Binding(FInputChord(Button),IE_Pressed);
            Binding.bConsumeInput=false;
            Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([this,Action](){
                if(auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>()){
                    if(Range->M4Trial.enabled)Range->M4Key(this,Action);
                    else Range->TrialKey(this,Action);
                }
            });
            InputComponent->KeyBindings.Add(Binding);
        };
        BindTrial(EKeys::K,ContractStartTrial::Action::Switch);
        BindTrial(EKeys::L,ContractStartTrial::Action::Prefer);
        BindTrial(EKeys::N,ContractStartTrial::Action::Tie);
    }
    bCombat=FParse::Param(FCommandLine::Get(),TEXT("OperatorCombat"));
    FInputKeyBinding Overlay(FInputChord(EKeys::F6),IE_Pressed);Overlay.KeyDelegate.GetDelegateForManualSet().BindLambda([this]{if(!bSettingsOpen)bCombat=!bCombat;});
    InputComponent->KeyBindings.Add(Overlay);
#endif
    InputComponent->BindAction(TEXT("PracticeDamage"),IE_Pressed,this,&AOperatorController::ToggleShooter);
    InputComponent->BindAction(TEXT("PracticeReset"),IE_Pressed,this,&AOperatorController::ResetRange);
    InputComponent->BindAction(TEXT("PracticeRunway"),IE_Pressed,this,&AOperatorController::ToggleHelp);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Pressed,this,&AOperatorController::UsePressed);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Released,this,&AOperatorController::UseReleased);
    InputComponent->BindKey(EKeys::Y,IE_Pressed,this,&AOperatorController::RespondPressed);
    InputComponent->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AOperatorController::GoOn).bConsumeInput=false;
    InputComponent->BindKey(EKeys::B,IE_Pressed,this,&AOperatorController::ShopToggle).bConsumeInput=false;
    InputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AOperatorController::ShopClick).bConsumeInput=false;
    InputComponent->BindKey(EKeys::G,IE_Pressed,this,&AOperatorController::DropPressed).bConsumeInput=false;
    // Planning. The same keys do their usual work once the round starts.
    static const FKey Votes[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four},Buys[]={EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
    // F1 to F3 are view modes in development builds. Here they are the Org Contracts.
    if(PlayerInput)PlayerInput->DebugExecBindings.RemoveAll([](const FKeyBind& B){return B.Key==EKeys::F1||B.Key==EKeys::F2||B.Key==EKeys::F3||B.Key==EKeys::F5;});
    static const FKey More[]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::Nine,EKeys::Zero,EKeys::F};
    for(int32 I=0;I<6;++I){
        FInputKeyBinding Key(FInputChord(More[I]),IE_Pressed);Key.bConsumeInput=false;
        Key.KeyDelegate.GetDelegateForManualSet().BindLambda([this,I](){
            if(I==5){if(!bSettingsOpen)ServerFireOrg();return;}
            const auto* PS=GetPlayerState<AOperatorPlayer>();if(!IsPlanning()||!PS)return;
            // The first key steps through the three kits.
            if(!I){const bool Has=PS->Plan.Org==OperatorContracts::Vanguard;PlanKey(320+(Has?FMath::Min(2,PS->Plan.Kit+1):0));}else PlanKey(I<3?322+I:327+I);
        });
        InputComponent->KeyBindings.Add(Key);
    }
    for(int32 I=0;I<8;++I){
        FInputKeyBinding Key(FInputChord(I<4?Votes[I]:Buys[I-4]),IE_Pressed);Key.bConsumeInput=false;
        Key.KeyDelegate.GetDelegateForManualSet().BindLambda([this,I](){if(!IsPlanning()){if(I<6)ShopKey(I);else if(bShopOpen)ServerPerk(I==7);return;}if(I<4)ServerVote(uint8(I));else ServerBuy(uint8(I-4));});
        InputComponent->KeyBindings.Add(Key);
    }
}
void AOperatorController::DropPressed(){if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&!bSettingsOpen)C->ServerDrop();}
void AOperatorController::UsePressed(){
    if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive()){if(!bSettingsOpen)C->SetUsing(true);}else WatchNext();
}
void AOperatorController::UseReleased(){if(auto* C=Cast<AOperatorCharacter>(GetPawn()))C->SetUsing(false);}
void AOperatorController::ServerVote_Implementation(uint8 Broker){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Vote(GetPlayerState<AOperatorPlayer>(),Broker);}
void AOperatorController::ServerBuy_Implementation(uint8 Service){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Buy(GetPlayerState<AOperatorPlayer>(),Service);}
bool AOperatorController::IsPlanning() const{const auto* GS=GetWorld()->GetGameState<AOperatorState>();const auto* PS=GetPlayerState<AOperatorPlayer>();return GS&&PS&&PS->Team>=0&&GS->Phase==EOperatorPhase::Ready&&!GS->bLocked&&!GS->bBriefing&&!bSettingsOpen;}
void AOperatorController::PawnLeavingGame(){
    // Unreal may destroy the pawn before GameMode::Logout sees it.
    if(auto* Match=GetWorld()->GetAuthGameMode<AOperatorMatch>())Match->Depart(this);
    Super::PawnLeavingGame();
}
void AOperatorController::RespondPressed(){
    const auto* PS=GetPlayerState<AOperatorPlayer>();
    if(!bSettingsOpen&&!bGuide&&!bScoreboard&&PS&&PS->Plan.RequestId)ServerRespond(PS->Plan.RequestId);
}
void AOperatorController::ServerRespond_Implementation(int32 Id){
    if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Respond(GetPlayerState<AOperatorPlayer>(),Id);
}
void AOperatorController::GoOn(){
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();if(!GS||bSettingsOpen)return;
    if(bGuide)bGuide=false;
    else if(GS->bLobby||GS->bBriefing||IsPlanning())ServerReady();
    else if(GS->Phase==EOperatorPhase::Ready&&GS->bLocked&&CanShop()){bShopOpen=false;ServerReady();}
}
void AOperatorController::PlanKey(int32 Z){
    if(Z<310)ServerVote(uint8(Z-300));else if(Z<320)ServerBuy(uint8(Z-310));else if(Z<323)ServerBook(OperatorContracts::Vanguard,uint8(Z-320));else if(Z<330)ServerBook(uint8(Z-322),0);else ServerClause(uint8(Z-330));
}
void AOperatorController::ServerBook_Implementation(uint8 What,uint8 Kit){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->TakeOrg(GetPlayerState<AOperatorPlayer>(),What,Kit);}
void AOperatorController::ServerClause_Implementation(uint8 I){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->PickClause(GetPlayerState<AOperatorPlayer>(),I);}
void AOperatorController::ServerFireOrg_Implementation(){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())if(const auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive()&&C->Team>=0)M->FireOrg(C->Team);}
void AOperatorController::ToggleShooter(){if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>())R->bShooterActive=!R->bShooterActive;}
void AOperatorController::ResetRange(){
    if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>()){R->ResetAll();if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive())C->Gun->Refill();}
}
void AOperatorController::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    if(IsLocalController()){if(GetWorld()->GetGameState<AOperatorState>())Watch();ShopTick();}
#if !UE_BUILD_SHIPPING
    if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->Gun&&IsLocalController())C->Gun->Note(bCombat);   // A new body starts without it.
    if(IsLocalController()){RunCheck(Dt);Tour();Album();OrgTour();LootTour();GiftTour();KitTour();RuleTour();LookTour();MoveTour();HitTour();TrialTour();M4Tour();GuestTour();ShopTour();GuideTour();MidTour();}
#endif
}

