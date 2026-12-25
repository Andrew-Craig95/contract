#include "OperatorRange.h"
#include "OperatorAudio.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorWeaponData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

AOperatorRange::AOperatorRange(){
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AOperatorCharacter::StaticClass();
    PlayerControllerClass=AOperatorController::StaticClass();
    HUDClass=AOperatorHUD::StaticClass();
}
void AOperatorRange::StartPlay(){
    Super::StartPlay();
    TArray<ATargetPoint*> Points;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("Dummy")))Points.Add(*It);
    // The last tag is the order, so check scripts always meet the same dummy.
    Points.Sort([](const ATargetPoint& A,const ATargetPoint& B){return A.Tags.Last().ToString()<B.Tags.Last().ToString();});
    for(const auto* Point:Points){
        FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        FDummy D;D.Home=Point->GetActorTransform();
        D.Body=GetWorld()->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),D.Home,P);
        D.Strafe=Point->ActorHasTag(TEXT("Strafe"))?1:0;
        D.bCrouch=Point->ActorHasTag(TEXT("Crouch"));D.bShooter=Point->ActorHasTag(TEXT("Shooter"));
        Dummies.Add(D);
    }
    UE_LOG(LogTemp,Display,TEXT("OPERATOR range dummies=%d"),Dummies.Num());
}
void AOperatorRange::ResetAll(){
    for(auto& D:Dummies)if(auto* B=D.Body.Get()){B->Revive(D.Home);D.DownAt=-1;}
}
void AOperatorRange::Tick(float Dt){
    Super::Tick(Dt);
    const float Now=GetWorld()->GetTimeSeconds();
    const APawn* Player=nullptr;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* PC=It->Get();auto* C=PC?Cast<AOperatorCharacter>(PC->GetPawn()):nullptr;if(!C)continue;
        if(!Player)Player=C;
        if(C->IsAlive()){Down.Remove(PC);continue;}
        float& Since=Down.FindOrAdd(PC,Now);
        if(Now-Since>2.5f){AActor* Start=FindPlayerStart(PC);C->Revive(Start?Start->GetActorTransform():C->GetActorTransform());Down.Remove(PC);}
    }
    for(auto& D:Dummies){
        auto* B=D.Body.Get();if(!B)continue;
        if(!B->IsAlive()){
            if(D.DownAt<0)D.DownAt=Now;
            if(Now-D.DownAt>3){B->Revive(D.Home);D.DownAt=-1;}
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
    // Keeps moving people sharp. The project default leaves a trail behind them.
    for(const TCHAR* Line:{TEXT("r.AntiAliasingMethod 4"),TEXT("r.Tonemapper.Sharpen 0.4")})ConsoleCommand(Line);
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("PracticeDamage"),IE_Pressed,this,&AOperatorController::ToggleShooter);
    InputComponent->BindAction(TEXT("PracticeReset"),IE_Pressed,this,&AOperatorController::ResetRange);
    InputComponent->BindAction(TEXT("PracticeRunway"),IE_Pressed,this,&AOperatorController::ToggleHelp);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Pressed,this,&AOperatorController::UsePressed);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Released,this,&AOperatorController::UseReleased);
    InputComponent->BindKey(EKeys::B,IE_Pressed,this,&AOperatorController::ShopToggle).bConsumeInput=false;
    InputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AOperatorController::ShopClick).bConsumeInput=false;
    InputComponent->BindKey(EKeys::G,IE_Pressed,this,&AOperatorController::DropPressed).bConsumeInput=false;
    // Planning. The same keys do their usual work once the round starts.
    static const FKey Votes[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four},Buys[]={EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
    auto Planning=[this](){const auto* GS=GetWorld()->GetGameState<AOperatorState>();return GS&&GS->Phase==EOperatorPhase::Ready&&!GS->bLocked&&!bSettingsOpen;};
    for(int32 I=0;I<8;++I){
        FInputKeyBinding Key(FInputChord(I<4?Votes[I]:Buys[I-4]),IE_Pressed);Key.bConsumeInput=false;
        Key.KeyDelegate.GetDelegateForManualSet().BindLambda([this,I,Planning](){if(!Planning()){if(I<5)ShopKey(I);else if(bShopOpen&&I<7)ServerPerk(I==6);return;}if(I<4)ServerVote(uint8(I));else ServerBuy(uint8(I-4));});
        InputComponent->KeyBindings.Add(Key);
    }
}
void AOperatorController::DropPressed(){if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->bHauling&&!bSettingsOpen)C->ServerDrop();}
void AOperatorController::UsePressed(){
    if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive()){if(!bSettingsOpen)C->SetUsing(true);}else WatchNext();
}
void AOperatorController::UseReleased(){if(auto* C=Cast<AOperatorCharacter>(GetPawn()))C->SetUsing(false);}
void AOperatorController::ServerVote_Implementation(uint8 Broker){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Vote(GetPlayerState<AOperatorPlayer>(),Broker);}
void AOperatorController::ServerBuy_Implementation(uint8 Service){if(auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>())M->Buy(GetPlayerState<AOperatorPlayer>(),Service);}
void AOperatorController::ToggleShooter(){if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>())R->bShooterActive=!R->bShooterActive;}
void AOperatorController::ResetRange(){
    if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>()){R->ResetAll();if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive())C->Gun->Refill();}
}
void AOperatorController::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    if(IsLocalController()){if(GetWorld()->GetGameState<AOperatorState>())Watch();ShopTick();}
#if !UE_BUILD_SHIPPING
    if(IsLocalController()){RunCheck(Dt);Tour();Album();}
#endif
}

