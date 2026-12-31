#include "OperatorRange.h"

#if !UE_BUILD_SHIPPING
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorPen.h"
#include "OperatorWeaponData.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"

void AOperatorRange::BeginM4Trial(){
    const auto* W=OperatorArmory::Gun(OperatorArmory::M4);
    const auto* D=Dummy(0);
    if(GetNetMode()!=NM_Standalone||!D||!W||!FMath::IsNearlyEqual(W->Pierce,.75f)||
       !FMath::IsNearlyEqual(W->Damage,33.f)||W->FalloffStart<ContractM4Trial::LimitCm){
        UE_LOG(LogTemp,Warning,TEXT("M4 trial unavailable. Verify the range target and M4 weapon asset."));
        return;
    }
    if(!M4Trial.enabled){PreviousVest=D->Armor;bPreviousHelmet=D->bHelmet;}
    M4Trial.Begin(FMath::RandRange(0,5));
    M4TargetGear();
}

void AOperatorRange::M4TargetGear(){
    if(auto* D=Dummy(0)){
        D->Armor=M4Trial.Active()?100:PreviousVest;
        D->bHelmet=M4Trial.Active()||bPreviousHelmet;
        M4Trial.Fresh();
    }
}

bool AOperatorRange::M4Hit(const AOperatorCharacter* Shooter,const FDamageEvent& Event,FName Bone){
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Point=Event.IsOfType(FPointDamageEvent::ClassID);
    const bool M4=Point&&PC&&PC->IsLocalController()&&Shooter&&PC->GetPawn()==Shooter&&
        Shooter->Gun&&Shooter->Gun->InHand()==0&&Shooter->Gun->Held(0)==OperatorArmory::M4&&
        Shooter->Gun->Weapon();
    const float Distance=Point?static_cast<const FPointDamageEvent&>(Event).HitInfo.Distance:0.f;
    M4Trial.Hit(M4,M4&&AOperatorCharacter::ZoneScale(Bone,*Shooter->Gun->Weapon())==1.f,Distance);
    return M4;
}

void AOperatorRange::M4Key(AOperatorController* PC,ContractStartTrial::Action Action){
    using Key=ContractStartTrial::Action;
    auto& T=M4Trial;
    if(!T.enabled||GetNetMode()!=NM_Standalone||!PC||PC!=GetWorld()->GetFirstPlayerController()||
       PC->bShopOpen||PC->bSettingsOpen||!Dummy(0))return;
    auto* C=Cast<AOperatorCharacter>(PC->GetPawn());
    if(!C||!C->CanAct()||C->NadeAim>=0||!C->Gun||C->Gun->IsReloading()||C->Gun->HeatNow()>0)return;

    if(T.Done()){
        if(Action!=Key::Switch)return;
        BeginM4Trial();
    }else if(Action==Key::Switch){
        T.Switch();
    }else{
        if(!T.Ready())return;
        const TCHAR* Pick=Action==Key::Tie?TEXT("tie"):T.Changed()?TEXT("candidate"):TEXT("original");
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_M4 v=1 pair=%d active=%d choice=%s a=%d b=%d torsoA=%d torsoB=%d"),
            T.pair+1,T.side,Pick,T.downs[0],T.downs[1],T.clean[0],T.clean[1]);
        T.Vote(Action==Key::Tie);
    }
    // No partial damage, trigger buffer or magazine advantage carries across.
    C->Gun->Halt();
    if(T.Active())C->Gun->Give(OperatorArmory::M4,C->Gun->Held(1));
    else C->Gun->Refill();
    Dummy(0)->Revive(Dummies[0].Home);
    Dummies[0].DownAt=-1;
    M4TargetGear();
}

void AOperatorRange::DrawM4Trial(const FOperatorPen& Pen,const AOperatorCharacter* C) const{
    const auto& T=M4Trial;
    const float X=Pen.W*.5f;
    const FLinearColor Accent(.30f,.94f,.74f);
    Pen.Box(X-360,30,720,124,FOperatorPen::Plate(.92f));
    Pen.Box(X-360,30,4,124,Accent);
    if(T.Done()){
        Pen.Text(TEXT("M4    /    YOUR PICKS      |      NORMAL RANGE RESTORED"),X,41,18,Accent,.5f);
        Pen.Text(FString::Printf(TEXT("Original  %d       Higher penetration  %d       Tied  %d"),
            T.original,T.alternative,T.ties),X,73,23,FOperatorPen::Ink(),.5f);
        Pen.Text(FString::Printf(TEXT("Torso only    %d/%d original     %d/%d higher     |     K  Restart"),
            T.torso[0],T.totals[0],T.torso[1],T.totals[1]),X,116,18,FOperatorPen::Soft(),.5f);
        return;
    }
    Pen.Text(FString::Printf(TEXT("M4    /    %d OF %d      |      ACTIVE   %s"),
        T.pair+1,T.Pairs,T.side?TEXT("B"):TEXT("A")),X,41,20,Accent,.5f);
    for(int32 I=0;I<2;++I){
        const float Left=X-185+I*212;
        Pen.Text(I?TEXT("B"):TEXT("A"),Left,74,22,I==T.side?Accent:FOperatorPen::Soft());
        for(int32 J=0;J<T.Required;++J)
            Pen.Box(Left+34+J*61,83,54,9,J<T.downs[I]?Accent:FLinearColor(.17f,.23f,.26f));
    }
    const TCHAR* Prompt=TEXT("Aim for the marked chest within 20 m. Get two kills per side.   K  Swap");
    if(!C||!C->Gun||!C->IsAlive())Prompt=TEXT("Waiting for your return");
    else if(C->Gun->Held(C->Gun->InHand())!=OperatorArmory::M4)Prompt=TEXT("Equip the M4A1. Press T to reset a damaged target.");
    else if(!T.valid)Prompt=TEXT("Use only the M4 within 20 m. Press T for a fresh target.");
    else if(C->Gun->IsReloading()||C->Gun->HeatNow()>0)Prompt=TEXT("Release fire and let the rifle settle before switching or voting.");
    else if(T.Ready())Prompt=TEXT("K  Switch     L  Pick active rifle     N  No preference");
    else if(T.downs[T.side]>=T.Required)Prompt=TEXT("K  Try the other rifle");
    Pen.Text(Prompt,X,116,FMath::Min(18.f,680.f*18.f/FMath::Max(1.f,Pen.Measure(Prompt,18))),FOperatorPen::Ink(),.5f);
}
#endif
