#include "ContractGame.h"
#include "ContractCharacter.h"
#include "ContractHUD.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Components/InputComponent.h"
#include "Misc/ConfigCacheIni.h"

void AContractState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractState,Phase);DOREPLIFETIME(AContractState,Seconds);
    DOREPLIFETIME(AContractState,BlueScore);DOREPLIFETIME(AContractState,OrangeScore);
    DOREPLIFETIME(AContractState,BlueAlive);DOREPLIFETIME(AContractState,OrangeAlive);
    DOREPLIFETIME(AContractState,Result);
}
void AContractPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractPlayerState,Team);DOREPLIFETIME(AContractPlayerState,PreferredWeapon);
    DOREPLIFETIME(AContractPlayerState,Kills);DOREPLIFETIME(AContractPlayerState,Deaths);
}
void AContractController::BeginPlay(){
    Super::BeginPlay();
    if(IsLocalController()){
        const TCHAR* Section=TEXT("ContractLab.Player");
        if(GConfig){
            GConfig->GetFloat(Section,TEXT("Sensitivity"),Sensitivity,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("Fov"),Fov,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("Volume"),Volume,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("CrosshairSize"),CrosshairSize,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("CrosshairGap"),CrosshairGap,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("InvertY"),bInvertY,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("DynamicCrosshair"),bDynamicCrosshair,GGameUserSettingsIni);
        }
        Sensitivity=FMath::Clamp(Sensitivity,.02f,1.5f);Fov=FMath::Clamp(Fov,80.f,120.f);
        Volume=FMath::Clamp(Volume,0.f,1.f);CrosshairSize=FMath::Clamp(CrosshairSize,3.f,16.f);CrosshairGap=FMath::Clamp(CrosshairGap,2.f,18.f);
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor=false;
    }
}
void AContractController::SetupInputComponent(){
    Super::SetupInputComponent();if(InputComponent)InputComponent->BindAction(TEXT("Settings"),IE_Pressed,this,&AContractController::ToggleSettings);
}
void AContractController::ToggleSettings(){
    if(!IsLocalController())return;
    bSettingsOpen=!bSettingsOpen;bShowMouseCursor=bSettingsOpen;bEnableClickEvents=bSettingsOpen;
    if(bSettingsOpen){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);SetInputMode(Mode);}
    else{SetInputMode(FInputModeGameOnly());SaveSettings();}
}
void AContractController::SaveSettings(){
    if(!GConfig)return;const TCHAR* S=TEXT("ContractLab.Player");
    GConfig->SetFloat(S,TEXT("Sensitivity"),Sensitivity,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("Fov"),Fov,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("Volume"),Volume,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("CrosshairSize"),CrosshairSize,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("CrosshairGap"),CrosshairGap,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("InvertY"),bInvertY,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("DynamicCrosshair"),bDynamicCrosshair,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
void AContractController::AdjustSetting(FName Name){
    if(!bSettingsOpen)return;
    if(Name==TEXT("Close")){ToggleSettings();return;}
    if(Name==TEXT("SensLess"))Sensitivity-=.02f;else if(Name==TEXT("SensMore"))Sensitivity+=.02f;
    else if(Name==TEXT("FovLess"))Fov-=2;else if(Name==TEXT("FovMore"))Fov+=2;
    else if(Name==TEXT("VolLess"))Volume-=.10f;else if(Name==TEXT("VolMore"))Volume+=.10f;
    else if(Name==TEXT("SizeLess"))CrosshairSize-=1;else if(Name==TEXT("SizeMore"))CrosshairSize+=1;
    else if(Name==TEXT("GapLess"))CrosshairGap-=1;else if(Name==TEXT("GapMore"))CrosshairGap+=1;
    else if(Name==TEXT("Invert"))bInvertY=!bInvertY;else if(Name==TEXT("Dynamic"))bDynamicCrosshair=!bDynamicCrosshair;
    else if(Name==TEXT("Reset")){Sensitivity=.18f;Fov=103;Volume=1;CrosshairSize=8;CrosshairGap=5;bInvertY=false;bDynamicCrosshair=true;}
    Sensitivity=FMath::Clamp(Sensitivity,.02f,1.5f);Fov=FMath::Clamp(Fov,80.f,120.f);Volume=FMath::Clamp(Volume,0.f,1.f);
    CrosshairSize=FMath::Clamp(CrosshairSize,3.f,16.f);CrosshairGap=FMath::Clamp(CrosshairGap,2.f,18.f);
    SaveSettings();
}
AContractGameMode::AContractGameMode(){
    DefaultPawnClass=AContractCharacter::StaticClass();
    PlayerControllerClass=AContractController::StaticClass();
    PlayerStateClass=AContractPlayerState::StaticClass();
    GameStateClass=AContractState::StaticClass();
    HUDClass=AContractHUD::StaticClass();
    bStartPlayersAsSpectators=false;
}
void AContractGameMode::BeginPlay(){
    Super::BeginPlay();
    bPractice=!GetWorld()->GetMapName().Contains(TEXT("Skirmish"));
    if(auto* GS=GetGameState<AContractState>()){
        GS->Phase=bPractice?EContractPhase::Practice:EContractPhase::Waiting;
        GS->Seconds=0;
    }
    GetWorldTimerManager().SetTimer(Clock,this,&AContractGameMode::UpdateClock,1.f,true);
}
bool AContractGameMode::IsPractice() const{return bPractice;}
void AContractGameMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& Error){
    Super::PreLogin(Options,Address,ID,Error);
    if(Error.IsEmpty()&&GetNumPlayers()>=10) Error=TEXT("Server full (10 players)");
}
void AContractGameMode::PostLogin(APlayerController* C){
    // Assign to the smaller crew, including reconnects; caps at five per side.
    int32 N[2]={0,0};
    if(auto* GS=GetGameState<AContractState>())
        for(APlayerState* P:GS->PlayerArray)if(P!=C->GetPlayerState<APlayerState>())
            if(auto* PS=Cast<AContractPlayerState>(P))++N[FMath::Clamp(PS->Team,0,1)];
    int32 Team=N[0]<=N[1]?0:1;
    if(auto* PS=C->GetPlayerState<AContractPlayerState>())PS->Team=Team;
    Super::PostLogin(C);
    if(auto* Pawn=Cast<AContractCharacter>(C->GetPawn()))Pawn->SetTeam(Team);
    if(auto* GS=GetGameState<AContractState>()){
        if(GS->Phase==EContractPhase::Live||GS->Phase==EContractPhase::Settlement){
            // Late joiners spectate the static spawn view until the next round.
            if(auto* Pawn=Cast<AContractCharacter>(C->GetPawn())){
                Pawn->SetFrozen(true);Pawn->Health=0.f;Pawn->Destroy();
            }
            C->ChangeState(NAME_Spectating);
            if(C->GetPlayerState<APlayerState>())C->GetPlayerState<APlayerState>()->SetIsSpectator(true);
        }
    }
    if(auto* GS=GetGameState<AContractState>();GS&&GS->Phase==EContractPhase::Prep)
        if(auto* Pawn=Cast<AContractCharacter>(C->GetPawn()))Pawn->SetFrozen(true);
    CountAlive();
}
void AContractGameMode::Logout(AController* C){
    Super::Logout(C);CountAlive();
}
AActor* AContractGameMode::ChoosePlayerStart_Implementation(AController* C){
    int32 Team=0;if(C)if(auto* PS=C->GetPlayerState<AContractPlayerState>())Team=PS->Team;
    FName Wanted=Team==0?TEXT("Blue"):TEXT("Orange");
    APlayerStart* Backup=nullptr;
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It){
        APlayerStart* S=*It;
        if(S->PlayerStartTag!=Wanted&&!bPractice)continue;
        Backup=S;
        bool bFree=true;
        for(TActorIterator<AContractCharacter> Pawn(GetWorld());Pawn;++Pawn){
            if(Pawn->IsAlive()&&Pawn->GetController()!=C&&FVector::DistSquared(Pawn->GetActorLocation(),S->GetActorLocation())<FMath::Square(100.f)){bFree=false;break;}
        }
        if(bFree)return S;
    }
    return Backup?Backup:Super::ChoosePlayerStart_Implementation(C);
}
void AContractGameMode::CountAlive(){
    auto* GS=GetGameState<AContractState>();if(!GS)return;
    GS->BlueAlive=0;GS->OrangeAlive=0;
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)
        if(It->IsAlive()&&It->GetController()){
            if(It->Team==0)++GS->BlueAlive;else ++GS->OrangeAlive;
        }
}
void AContractGameMode::SetPlayersFrozen(bool bFrozen){
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)
        if(It->IsAlive())It->SetFrozen(bFrozen);
}
void AContractGameMode::StartRound(){
    auto* GS=GetGameState<AContractState>();if(!GS)return;
    GS->Phase=EContractPhase::Prep;GS->Seconds=8;GS->Result=-1;
    // Destroy previous pawns before allocating any new start position.
    TArray<APlayerController*> Players;
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=It->Get()){Players.Add(PC);if(APawn* P=PC->GetPawn()){PC->UnPossess();P->Destroy();}}
    for(auto* PC:Players){
        PC->ChangeState(NAME_Playing);
        if(PC->GetPlayerState<APlayerState>())PC->GetPlayerState<APlayerState>()->SetIsSpectator(false);
        RestartPlayer(PC);
        if(auto* P=Cast<AContractCharacter>(PC->GetPawn())){
            if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){P->SetTeam(PS->Team);P->ApplyRoundWeapon(PS->PreferredWeapon);}
            P->SetFrozen(true);
        }
    }
    CountAlive();
}
void AContractGameMode::EndRound(int32 Winner){
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live)return;
    GS->Phase=EContractPhase::Settlement;GS->Seconds=5;GS->Result=Winner;
    if(Winner==0)++GS->BlueScore;else if(Winner==1)++GS->OrangeScore;
    SetPlayersFrozen(true);
}
void AContractGameMode::UpdateClock(){
    auto* GS=GetGameState<AContractState>();if(!GS||bPractice)return;
    CountAlive();
    int32 Count[2]={0,0};
    for(APlayerState* P:GS->PlayerArray)if(auto* PS=Cast<AContractPlayerState>(P))++Count[FMath::Clamp(PS->Team,0,1)];
    if(Count[0]==0||Count[1]==0){
        GS->Phase=EContractPhase::Waiting;GS->Seconds=0;SetPlayersFrozen(false);return;
    }
    if(GS->Phase==EContractPhase::Waiting){StartRound();return;}
    if(GS->Phase==EContractPhase::Prep&&--GS->Seconds<=0){
        GS->Phase=EContractPhase::Live;GS->Seconds=100;SetPlayersFrozen(false);return;
    }
    if(GS->Phase==EContractPhase::Live){
        if(GS->BlueAlive==0||GS->OrangeAlive==0){
            EndRound(GS->BlueAlive==GS->OrangeAlive?-1:(GS->BlueAlive>GS->OrangeAlive?0:1));return;
        }
        if(--GS->Seconds<=0){
            EndRound(GS->BlueAlive==GS->OrangeAlive?-1:(GS->BlueAlive>GS->OrangeAlive?0:1));return;
        }
    }
    if(GS->Phase==EContractPhase::Settlement&&--GS->Seconds<=0){
        if(FMath::Max(GS->BlueScore,GS->OrangeScore)>=7){GS->BlueScore=GS->OrangeScore=0;}
        StartRound();
    }
}
bool AContractGameMode::CanDamage(const AController* A,const AController* B) const{
    auto* GS=GetGameState<AContractState>();
    if(!A||!B||A==B||!GS||GS->Phase!=EContractPhase::Live)return false;
    auto* AS=A->GetPlayerState<AContractPlayerState>();
    auto* BS=B->GetPlayerState<AContractPlayerState>();
    return AS&&BS&&AS->Team!=BS->Team;
}
void AContractGameMode::OnEliminated(AContractCharacter* Victim,AController* Killer){
    if(auto* PS=Victim->GetPlayerState<AContractPlayerState>())++PS->Deaths;
    if(Killer&&Killer!=Victim->GetController())if(auto* PS=Killer->GetPlayerState<AContractPlayerState>())++PS->Kills;
    if(bPractice){if(auto* C=Victim->GetController()){C->UnPossess();Victim->Destroy();RestartPlayer(C);}return;}
    CountAlive();
    auto* GS=GetGameState<AContractState>();
    if(GS&&GS->Phase==EContractPhase::Live&&(GS->BlueAlive==0||GS->OrangeAlive==0))
        EndRound(GS->BlueAlive==GS->OrangeAlive?-1:(GS->BlueAlive>GS->OrangeAlive?0:1));
}
