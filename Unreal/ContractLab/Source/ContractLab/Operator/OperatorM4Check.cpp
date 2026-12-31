#include "OperatorRange.h"

#if !UE_BUILD_SHIPPING
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorWeaponData.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

// Exercise input and the real point damage handler. Inject torso impacts to
// remove trace and aim variance. This cannot check recoil feel or hit tracing.
void AOperatorController::M4Tour(){
    static FString Folder;
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorM4Check="),Folder);
    if(!Wanted||!IsLocalController())return;
    static double At=0;
    static int32 Stage=0,Completed=0;
    static bool FirstChanged=false;
    auto* C=Cast<AOperatorCharacter>(GetPawn());
    const double Now=GetWorld()->GetTimeSeconds();
    if(Stage<0||!C||!C->Gun||!C->Gun->Weapon()||Now<At)return;
    if(!At){
        CheckFolder=Folder;At=Now+2;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_M4CHECK mode=%s"),GetNetMode()==NM_ListenServer?TEXT("host"):GetNetMode()==NM_Client?TEXT("client"):TEXT("solo"));
        return;
    }
    At=Now+.25;
    auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>();
    auto Tap=[&](FKey Button){
        for(const EInputEvent Event:{IE_Pressed,IE_Released})
            InputKey(FInputKeyEventArgs::CreateSimulated(Button,Event,Event==IE_Pressed?1.f:0.f));
    };
    auto Finish=[&]{
        Stage=-1;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),CheckPass,CheckFail);
        if(GetNetMode()!=NM_ListenServer){
            FTimerHandle Handle;
            GetWorld()->GetTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(this,[this]{ConsoleCommand(TEXT("quit"));}),1,false);
        }
    };
    const bool Solo=GetNetMode()==NM_Standalone;
    if(!Solo||!FParse::Param(FCommandLine::Get(),TEXT("OperatorWeaponTrial"))){
        if(!Stage){Tap(EKeys::K);Tap(EKeys::L);Tap(EKeys::N);++Stage;return;}
        Expect(!R||!R->M4Trial.enabled,TEXT("trial absent without flag or in multiplayer"));
        if(R)Expect(R->Dummy(0)&&R->Dummy(0)->Armor==0,TEXT("ordinary target has no vest"));
        Finish();return;
    }
    if(!R||!R->M4Trial.enabled||!R->Dummy(0)){
        Expect(false,TEXT("solo trial initialised"));Finish();return;
    }
    auto& T=R->M4Trial;
    auto* D=R->Dummy(0);
    const auto* W=C->Gun->Weapon();
    auto Impact=[&](float Distance){
        FPointDamageEvent Event;
        Event.HitInfo.BoneName=TEXT("spine_03");Event.HitInfo.Distance=Distance;
        Event.ShotDirection=FVector::ForwardVector;
        Event.Damage=W->DamageAt(Distance,1.f);
        D->TakeDamage(Event.Damage,Event,this,C);
    };
    switch(Stage){
    case 0:
        Expect(!R->StartTrial.enabled&&T.Active()&&T.pair==0&&T.side==0,TEXT("only the rifle trial is active"));
        Expect(C->Gun->Held(C->Gun->InHand())==OperatorArmory::M4&&D->Armor==100&&D->bHelmet,TEXT("M4 and fresh target"));
        Shoot(TEXT("1-start"));Tap(EKeys::L);Tap(EKeys::N);++Stage;break;
    case 1:
        Expect(!T.pair&&!T.Ready(),TEXT("early votes ignored"));
        for(int I=0;I<6;++I)Impact(3000);
        Expect(!D->IsAlive()&&!T.downs[0],TEXT("long-range kill does not count"));
        ++Stage;At=Now+1.4;break;
    case 2:
        Expect(D->Health==100&&D->Armor==100&&D->bHelmet&&T.valid,TEXT("automatic revival restores target"));
        Impact(1500);FirstChanged=T.Changed();Tap(EKeys::K);++Stage;break;
    case 3:
        Expect(T.side==1&&FirstChanged!=T.Changed()&&D->Health==100&&D->Armor==100,TEXT("swap clears damage and changes profile"));
        Tap(EKeys::K);++Stage;break;
    case 4:{
        if(!T.Active()||T.pair!=Completed){Expect(false,TEXT("correct pair in progress"));Finish();return;}
        const int32 Side=T.side,Before=T.downs[Side];
        const bool Changed=T.Changed();
        Expect(D->Health==100&&D->Armor==100&&FMath::IsNearlyEqual(W->Pierce,.75f),TEXT("fresh dummy and unmodified M4 data"));
        for(int I=0;I<4;++I)Impact(1500);
        Expect(Changed?!D->IsAlive():FMath::IsNearlyEqual(D->Health,1.f),TEXT("four torso hits give the expected health"));
        if(!Changed)Impact(1500);
        Expect(!D->IsAlive()&&T.downs[Side]==Before+1,TEXT("one credited elimination"));
        if(CheckFail){Finish();return;}
        ++Stage;break;}
    case 5:
        if(T.Ready()){
            if(!Completed)Shoot(TEXT("2-ready"));
            ++Stage;
        }else if(T.downs[0]==T.Required&&!T.side){
            Tap(EKeys::N);Tap(EKeys::K);Stage=4;
        }else{R->ResetAll();Stage=4;}
        break;
    case 6:
        if(Completed&&T.Changed()!=(Completed!=2)){Tap(EKeys::K);break;}
        Tap(Completed?EKeys::L:EKeys::N);++Completed;Stage=Completed<4?4:7;break;
    case 7:
        Expect(T.Done()&&!T.Active()&&T.ties==1&&T.original==1&&T.alternative==2,TEXT("votes and results"));
        Expect(!D->Armor&&!D->bHelmet&&D->Health==100,TEXT("ordinary range restored"));
        Shoot(TEXT("3-results"));++Stage;break;
    case 8:
        D->Armor=100;Impact(1500);
        Expect(FMath::IsNearlyEqual(D->Health,75.25f),TEXT("ordinary armoured hit after trial"));
        Tap(EKeys::K);++Stage;break;
    case 9:
        Expect(T.Active()&&!T.pair&&!T.ties&&!T.original&&!T.alternative&&D->Health==100&&D->Armor==100,TEXT("K restarts cleanly"));
        Finish();break;
    }
}
#endif
