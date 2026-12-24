#include "ContractBreach.h"
#include "ContractGame.h"
#include "ContractCharacter.h"
#include "ContractSite.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void AContractGameMode::ReleaseDevice(AContractCharacter* User){
    if(!User)return;
    for(int I=0;I<2;++I)if(DeviceUsers[I].Get()==User){
        DeviceHolds[I].Cancel();DeviceUsers[I].Reset();
    }
    if(User->UseStart>=0){User->UseStart=-1;User->ForceNetUpdate();}
}
void AContractGameMode::ResetDevices(){
    for(int I=0;I<2;++I){
        if(auto* User=DeviceUsers[I].Get())User->UseStart=-1;
        DeviceHolds[I].Cancel();DeviceUsers[I].Reset();
    }
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
        It->UseSite=-1;It->bWantsDevice=false;It->ForceNetUpdate();
    }
}
void AContractGameMode::TickBreach(AContractState* State){
    const float Now=State->GetServerWorldTimeSeconds();
    const bool Armed=State->ArmedSite>=0;
    State->Seconds=FMath::Max(0,FMath::CeilToInt(State->Deadline-Now));
    // Existing users keep priority. A second player can cover or take over,
    // but cannot inherit elapsed work or multiply the rate.
    AContractCharacter* Candidate[2]={nullptr,nullptr};
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
        auto* P=*It;
        int32 Nearby=-1;
        if(P->CanAct()&&P->GetController())for(int I=0;I<2;++I){
            if(!ContractBreach::Eligible(P->Team==State->AttackTeam,I,State->ArmedSite))continue;
            const auto* Site=Sites[I].Get();
            if(!Site)continue;
            const FVector At=Site->GetActorLocation(),Offset=P->GetActorLocation()-At;
            if(Offset.SizeSquared2D()>FMath::Square(Site->CaptureRadius)||FMath::Abs(Offset.Z)>170)continue;
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ContractDevice),true,P);
            Query.AddIgnoredActor(Site);
            if(GetWorld()->LineTraceSingleByObjectType(Hit,P->GetPawnViewLocation(),At+FVector(0,0,15),
                FCollisionObjectQueryParams(ECC_WorldStatic),Query))continue;
            Nearby=I;break;
        }
        if(P->UseSite!=Nearby){P->UseSite=Nearby;P->ForceNetUpdate();}
        if(Nearby<0||!P->bWantsDevice||!P->CanUseDevice())continue;
        if(!Candidate[Nearby]||DeviceUsers[Nearby].Get()==P||
            (P->IsPlayerControlled()&&!DeviceUsers[Nearby].IsValid()))Candidate[Nearby]=P;
    }
    for(int I=0;I<2;++I){
        auto* User=Candidate[I];
        auto& Hold=DeviceHolds[I];
        if(User!=DeviceUsers[I].Get()||!User){
            if(auto* Previous=DeviceUsers[I].Get())ReleaseDevice(Previous);
            Hold.Cancel();DeviceUsers[I]=User;
        }
        if(!User)continue;
        if(Hold.Update(Now,I,true,true)){
            User->bScoped=false;User->UseStart=Now;User->ForceNetUpdate();User->MulticastTool();
        }
        if(!Hold.Complete(Now,Armed,State->Deadline))continue;
        if(Armed){
            State->MulticastDevice(I,2);
            EndRound(1-State->AttackTeam,TEXT("Charge defused"));
        }else{
            State->ArmedSite=I;State->Deadline=Now+ContractBreach::FuseSeconds;
            State->Seconds=int32(ContractBreach::FuseSeconds);
            ResetDevices();State->ForceNetUpdate();
            State->MulticastDevice(I,1);
        }
        return;
    }
    if(Now>=State->Deadline){
        if(Armed)State->MulticastDevice(State->ArmedSite,3);
        EndRound(Armed?State->AttackTeam:1-State->AttackTeam,Armed?TEXT("Charge detonated"):TEXT("Sites secured"));
    }
}

void AContractState::MulticastDevice_Implementation(int32 Site,uint8 EventType){
    if(GetNetMode()==NM_DedicatedServer)return;
    const auto* PC=Cast<AContractController>(GetWorld()->GetFirstPlayerController());
    if(!PC)return;
    const TCHAR* Name=EventType==3?TEXT("S_Grenade"):EventType==2?TEXT("S_Bolt"):TEXT("S_Pin");
    const FString Path=FString::Printf(TEXT("/Game/ContractArtV2/Audio/%s.%s"),Name,Name);
    if(auto* Cue=LoadObject<USoundBase>(nullptr,*Path)){
        if(EventType==3)UGameplayStatics::PlaySoundAtLocation(this,Cue,Site==0?SiteA:SiteB,PC->Volume,.73f);
        else UGameplayStatics::PlaySound2D(this,Cue,PC->Volume,.85f);
    }
}
