#include "ContractLobby.h"
#include "ContractGame.h"
#include "ContractCharacter.h"
#include "Engine/World.h"

void AContractController::ToggleReady(){
    if(!bSettingsOpen) ServerLobby(ContractLobby::Ready);
}
void AContractController::SwitchCrew(){
    if(!bSettingsOpen) ServerLobby(ContractLobby::Switch);
}
void AContractController::StartPrivate(){
    if(!bSettingsOpen) ServerLobby(ContractLobby::Start);
}
void AContractController::ServerLobby_Implementation(uint8 Action){
    if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>()) GM->LobbyAction(this,Action);
}

void AContractGameMode::LobbyAction(AContractController* PC,uint8 Action){
    auto* GS=GetGameState<AContractState>();
    auto* PS=PC?PC->GetPlayerState<AContractPlayerState>():nullptr;
    if(GS&&PS&&!Bots.IsEmpty()&&GS->Phase==EContractPhase::Prep&&Action==ContractLobby::Start){
        GS->Seconds=1;
        return;
    }
    if(!GS||!PS||bPractice||bMatchStarted||GS->Phase!=EContractPhase::Waiting) return;
    ContractLobby::Room Room;
    AContractPlayerState* Partner=nullptr;
    APlayerController* PartnerPC=nullptr;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* Member=It->Get();
        auto* Other=Member?Member->GetPlayerState<AContractPlayerState>():nullptr;
        if(!Other) return; // a controller is still joining
        Room.Add(Other->Team,Other->bLobbyReady);
        if(Other->Team!=PS->Team&&Other->bWantsSwap&&!Partner){
            Partner=Other;
            PartnerPC=Member;
        }
    }
    switch(Action){
    case ContractLobby::Ready:
        PS->bWantsSwap=false;
        PS->bLobbyReady=!PS->bLobbyReady;
        UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET ready team=%d value=%d"),PS->Team,int(PS->bLobbyReady));
        break;
    case ContractLobby::Switch:
        if(bDuel)return;
        if(PS->bWantsSwap){PS->bWantsSwap=false;break;}
        if(Partner){
            Partner->Team=PS->Team;
            Partner->bLobbyReady=false;
            Partner->bWantsSwap=false;
            if(auto* PartnerPawn=Cast<AContractCharacter>(PartnerPC->GetPawn())) PartnerPawn->SetTeam(PS->Team);
        }else if(!Room.CanSwitch(PS->Team)){
            PS->bWantsSwap=true;
            PS->bLobbyReady=false;
            Feedback(PC,TEXT("Waiting for someone on the other crew to switch"));
            break;
        }
        PS->Team=1-PS->Team;
        PS->bLobbyReady=false;
        if(auto* Pawn=Cast<AContractCharacter>(PC->GetPawn())) Pawn->SetTeam(PS->Team);
        break;
    case ContractLobby::Start:
        if(bDuel&&(Room.count[0]!=1||Room.count[1]!=1))return;
        if(!Room.CanStart(GS->Phase==EContractPhase::Waiting,PS->bRoomHost)){
            Feedback(PC,PS->bRoomHost?TEXT("Balance crews and wait for everyone to ready up"):TEXT("Only the host can start"));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET lobby_start blue=%d orange=%d"),Room.count[0],Room.count[1]);
        StartMatch();
        return;
    default: return;
    }
    SyncTeams();
}

void AContractGameMode::ReturnToLobby(){
    ResetDevices();
    if(auto* ResetState=GetGameState<AContractState>()){ResetState->ArmedSite=-1;ResetState->Deadline=0;}
    auto* GS=GetGameState<AContractState>();
    if(!GS) return;
    CancelServices();
    bMatchStarted=false;
    GS->Phase=EContractPhase::Waiting;
    GS->Seconds=0;
    GS->NoticeSeconds=0;
    GS->bOvertime=false;
    GS->AttackTeam=0;
    GS->BlueScore=GS->OrangeScore=0;
    GS->Round=1;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        if(auto* PC=It->Get()) if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){
            PS->bLobbyReady=false;
            PS->bWantsSwap=false;
            PS->IntelSeconds=0;
        }
    }
    SetPlayersFrozen(true);
    SyncTeams();
    GS->OnRep_Phase();
    GS->ForceNetUpdate();
}
