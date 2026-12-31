// Tools/CheckMatch.ps1 -Tour Edge: what happens right at a deadline. Each case is laid out at an exact time against the fuse, with
// the server's next regular look put off until after it, as if it had just missed the moment. The rows with job 9 are the table from
// the review of 28 December 2026, played twice with different people; -Half 0 or 1 plays one of the two. -Job 9: a power cut at A against a bomb at B. 11: a bomb at A, a hit list at B. 19: a hit list at A, a VIP at B.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorDoubleCross.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorRules.h"
#include "OperatorSentry.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AOperatorMatch::EdgeCheck(){
#if !UE_BUILD_SHIPPING
    static FString Folder;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorEdge="),Folder);if(!Wanted)return;
    namespace OC=OperatorContracts;using namespace OperatorArmory;
    static int32 Step=0,Row=0,Good=0,Bad=0,Marks=0,Paid=0;static double At=0,EventAt=0;static float Was=0;static bool Fired=false;
    static TArray<AOperatorCharacter*> Side[2];static AOperatorCharacter *Def=nullptr,*Cut=nullptr;
    auto* S=State();const double Now=S->GetServerWorldTimeSeconds();
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    auto Put=[&](AOperatorCharacter* C,const FVector& To){C->TeleportTo(To+FVector(0,0,95),FRotator::ZeroRotator,false,true);C->GetCharacterMovement()->StopMovementImmediately();};
    auto Beside=[&](AOperatorCharacter* C,const FVector& Thing,float Far,EOperatorUse Want){   // Somewhere this can really be done from.
        for(int32 I=0;I<16;++I){const FVector P=Thing+FRotator(0,I*22.5f,0).RotateVector(FVector(Far,0,0));if(!Grid.Free(P))continue;Put(C,Grid.Snap(P));if(CanUse(C)==Want)return true;}
        return false;};
    const int32 Kind=ForceJob;
    static const bool Show=FParse::Param(FCommandLine::Get(),TEXT("OperatorFlagShow"));   // Tools/CheckFlag.ps1: slowly, for the people watching.
    if(Show&&Step==0){   // Wait for a person on each side. Whoever came second gets a seat with the next round, so don't play this one out.
        int32 Here[2]={0,0};bool Waiting=false;for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(const auto* P=It->Get()?It->Get()->GetPlayerState<AOperatorPlayer>():nullptr){if(P->Team>=0&&P->Team<2)++Here[P->Team];Waiting|=P->PendingTeam>=0;}
        if(!Here[0]||!Here[1]){if(Waiting&&S->Phase==EOperatorPhase::Live)EndRound(1-S->Attack,TEXT("Waiting for the other player"),AOperatorState::Clock);return;}
    }
    if(Step==0){   // Money first, while the shop is open. One rich player must not pay for the rest.
        if(S->Phase!=EOperatorPhase::Ready||!S->bLocked)return;
        const int32 T=S->Attack,Price=OC::Broker(0,OC::Person(Job[0])).Perk.Price,Bank_=Bank[T];const uint8 Deal_=Deal[T];int32 Purse_[5];FMemory::Memcpy(Purse_,Purse[T],sizeof(Purse_));
        Deal[T]=0;Bank[T]=4000;for(int32 I=0;I<5;++I)Purse[T][I]=I==4?4000:0;
        const bool Took=Settle(T,false);Check(FString::Printf(TEXT("a perk for $%d isn't taken from the one player with money, who has %d left"),Price,Purse[T][4]),!Took&&Purse[T][4]==4000&&Bank[T]==4000);
        Deal[T]=0;Bank[T]=5000;for(int32& P:Purse[T])P=1000;
        const bool Fair=Settle(T,false);bool Even=true;for(const int32 P:Purse[T])Even&=P==1000-Price/5;Check(TEXT("everyone pays the same share"),Fair&&Even&&Bank[T]==5000-Price);
        Deal[T]=Deal_;Bank[T]=Bank_;FMemory::Memcpy(Purse[T],Purse_,sizeof(Purse_));ShowMoney();++Step;return;
    }
    if(Step==1){
        if(S->Phase!=EOperatorPhase::Live)return;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(It->Team<0||!It->Controller)continue;Side[SideOf(It->Team)].Add(*It);
            if(auto* PC=Cast<APlayerController>(It->Controller))It->DisableInput(PC);else It->Controller->SetActorTickEnabled(false);
        }
        Check(TEXT("two teams of five"),Side[0].Num()==5&&Side[1].Num()==5);if(Bad){Step=99;return;}++Step;
    }
    // Everything back to how it was, so that each case starts from the same round.
    auto Again=[&]{
        S->Phase=EOperatorPhase::Live;S->Winner=-1;S->Reason.Reset();S->Blue=S->Orange=0;S->History.Reset();S->EndsAt=float(Now)+900;S->bLastPush=false;S->bLocked=true;
        S->FuseEnds=0;S->FuseSite=-1;S->RelaySite=-1;S->RelayEnds=0;Bomb->bPlanted=false;Bomb->Carrier=nullptr;HuntSite=-1;
        if(Decoy){Signals={};PublishSignals();Decoy->bPlanted=false;Decoy->Carrier=nullptr;for(auto* D:{Bomb.Get(),Decoy.Get()}){D->At=FVector(0,0,-2000);D->PickAfter=0;}}
        HuntFinished=0;bSecurePending=false;Hands.Reset();
        if(Turret)Turret->Destroy();Turret=nullptr;bTrap[0]=bTrap[1]=false;
        for(int32 I=0;I<2;++I){Bank[I]=5000;Losses[I]=0;Deal[I]=0;Fell[I]=0;Capture[I]=0;bPatched[I]=true;Orgs[I]=FOrg();Returning[I].Reset();Bets[I].State=0;}
        bVipDown=bDoubled=false;Vip.Reset();
        for(auto& G:Guns)if(G)G->Destroy();Guns.Reset();for(auto& K:Kits)if(K)K->Destroy();Kits.Reset();
        for(int32 T=0;T<2;++T)for(int32 I=0;I<5;++I){
            auto* C=Side[T][I];C->SetUsing(false);C->SetCanBeDamaged(true);C->Revive(Starts[T][I]);C->Health=100;C->Armor=100;C->bHelmet=true;C->bFrozen=C->bUnarmed=C->bHauling=false;C->bKit=T==1;
            if(C->NadeAim>=0)C->PutNadeAway();C->Nades[0]=1;C->Gun->Give(T?M4:Ak,P250);C->GetCharacterMovement()->StopMovementImmediately();
        }
        Hands.Reset();NextTick=GetWorld()->GetTimeSeconds()+5;
    };
    auto Arm=[&](int32 Where){Bomb->At=Grid.Snap(Site(Where));Bomb->bPlanted=true;Bomb->Site=uint8(Where);S->FuseSite=int8(Where);S->FuseEnds=Now+60;};

    // Job 8. Leave the planter inside the lethal radius. Check over a real
    // server tick, including a final kill closer to expiry than the next poll.
    if(Kind==8&&Step<99){
        auto* Planter=Side[0][0];const int32 A=S->Attack;
        if(Step==2){
            Again();
            if(Row==0){
                Arm(0);
                auto* Bare=Side[1][0];auto* Kit=Side[1][1];
                S->FuseEnds=Now+5;
                auto Start=[&](AOperatorCharacter* C,double Since,float Duration){
                    C->SetUsing(true);
                    auto& H=Hands.FindOrAdd(C);H.What=EOperatorUse::Defuse;H.Target=Bomb.Get();H.Since=Since;H.Duration=Duration;
                };
                Bare->bKit=false;Start(Bare,Now-6,10);Start(Kit,Now,5);
                Check(TEXT("viable bare hold beats a new kit on the deadline"),HoldingDefuser()==Bare);
                Bare->SetUsing(false);
                Check(TEXT("no viable hold after interruption"),HoldingDefuser()==nullptr);
                S->FuseEnds=Now+6;
                Check(TEXT("replacement can finish with time left"),HoldingDefuser()==Kit);
                Again();
            }
            if(Row!=5){
                Arm(Row%2);Put(Planter,Bomb->At);
                if(Row==1)S->FuseEnds=Now+.001;
                if(Row==2)S->FuseEnds=Now;
            }
            if(Row==3||Row==4)for(auto* C:Side[0])C->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
            if(Row!=3)for(auto* C:Side[1])C->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
            if(Row==5)Use(Planter,EOperatorUse::PlantBomb,Bomb.Get(),Now);
            NextTick=Row==1?float(Now+.15):0.f;At=Now+.3;++Step;return;
        }
        if(Now<At)return;
        const bool Won=S->Winner==A&&S->History.Num()==1&&!IsLive();
        if(Row==3)Check(TEXT("no attackers left, defender can still defuse"),IsLive()&&Bomb->bPlanted&&S->History.IsEmpty());
        else if(Row==5)Check(TEXT("late plant after a wipe cannot change the pay"),Won&&S->Reason==TEXT("Defenders eliminated")&&Bank[A]-5000==OC::PlainWin);
        else{
            const int32 I=Row%2;
            Check(TEXT("one objective payment at the planted site"),Won&&S->FuseSite==I&&Bank[A]-5000==Goal(I).Pay&&!Bomb->bPlanted&&S->FuseEnds==0);
            if(Row==2)Check(TEXT("expiry wins a wipe tie and deals damage"),S->Reason==TEXT("Site A blown up")&&!Planter->IsAlive());
            else{
                Check(TEXT("last defender down before expiry secures the site"),Won&&S->History[0]==OperatorRules::RoundMark(A,AOperatorState::Wiped,I));
                if(Row==4)Check(TEXT("a plant wins even if both sides fall"),!Planter->IsAlive());
                else Check(TEXT("planter keeps health, vest and rifle"),Planter->Health==100&&Planter->Armor==100&&Planter->Gun->Held(0)==Ak);
            }
        }
        Step=++Row==6?99:2;
        if(Step!=99)return;
    }

    // Exercise the real server prompts and completion queue in both directions.
    // Tools/CheckRelay.ps1: the same in real time, for an attacker and a defender on machines of their own. The defender's
    // machine presses the keys (GuestTour). This only sets the scene, and says what the server made of it.
    if((Kind==OC::DoubleCross||Kind==OC::DoubleCross+32)&&Step==2&&Show)Step=50;
    if(Step>=50&&Step<70){
        static TWeakObjectPtr<AOperatorCharacter> Me,Foe;static AOperatorCharacter* Pal=nullptr;static int32 Try=0,Leave=0,First=0;static double Since=0,PalSince=0;
        static const TCHAR* Ways[]={TEXT(""),TEXT("a shot"),TEXT("letting go"),TEXT("walking off"),TEXT("death"),TEXT("")};
        if(Now<At)return;
        const int32 I=Kind==OC::DoubleCross?0:1,Other=1-I;
        auto Go=[&](int32 To,double Wait){Step=To;At=Now+Wait;};
        auto Turn=[&](AOperatorCharacter* C,const FVector& To){if(auto* PC=Cast<APlayerController>(C->Controller)){const FRotator R=(To-C->Eye()).Rotation();PC->ClientSetRotation(R,true);PC->SetControlRotation(R);}};
        auto Stand=[&](AOperatorCharacter* C,int32 Where,EOperatorUse Want,bool bFar){for(int32 K=0;K<3;++K){static const float Far[]={85.f,160.f,240.f};if(Beside(C,Site(Where),Far[bFar?2-K:K],Want))return true;}return false;};
        auto Fail=[&](const TCHAR* What){Check(What,false);Step=99;};
        const auto* H=Foe.IsValid()?Hands.Find(Foe.Get()):nullptr;if(H&&H->What!=EOperatorUse::RemoteDefuse)H=nullptr;
        switch(Step){
        case 50:
            FParse::Value(FCommandLine::Get(),TEXT("OperatorEdgeHalf="),Leave);
            for(auto* C:Side[0])if(C->IsPlayerControlled())Me=C;
            for(auto* C:Side[1])if(C->IsPlayerControlled())Foe=C;else Pal=C;
            Check(TEXT("a person on each side"),Me.IsValid()&&Foe.IsValid()&&Pal);if(Bad){Step=99;break;}
            Again();First=S->Attack;S->Round=ContractMatch::RoundsPerHalf;S->EndsAt=float(Now)+300;NextTick=0;Me->SetCanBeDamaged(false);Bomb->Carrier=Me.Get();Go(51,2.5);break;
        case 51:Check(TEXT("no relay before planting"),S->RelaySite<0&&S->RelayEnds==0);Check(TEXT("a place to plant"),Stand(Me.Get(),I,EOperatorUse::PlantBomb,false));Turn(Me.Get(),Site(I)+FVector(0,0,60));Go(52,.5);break;
        case 52:Me->SetUsing(true);Go(53,.1);break;
        case 53:if(!Bomb->bPlanted){if(Now>At+12)Fail(TEXT("planted by hand"));break;}
            Me->SetUsing(false);Check(FString::Printf(TEXT("fuse %.2f s, relay at the other site and idle"),S->FuseEnds-Now),FMath::Abs(S->FuseEnds-Now-OperatorDoubleCross::Fuse)<.1&&S->RelaySite==Other&&S->RelayEnds==0);
            for(int32 K=0;K<16;++K){const FVector P=Site(Other)+FRotator(0,K*22.5f+11,0).RotateVector(FVector(650,0,0));if(!Grid.Free(P)||!Grid.Clear(Grid.Snap(P),Grid.Snap(Site(Other))))continue;Put(Me.Get(),Grid.Snap(P));break;}
            Turn(Me.Get(),Site(Other)+FVector(0,0,60));Go(54,0);break;
        case 54:++Try;S->FuseEnds=Now+OperatorDoubleCross::Fuse;S->ForceNetUpdate();   // A fresh fuse for each, or they wouldn't fit in one.
            if(!Foe->IsAlive()){Foe->Revive(Starts[1][0]);Foe->bFrozen=false;}
            if(Try==3){S->BlackAt=float(Now)-.5f;S->BlackBy=int8(S->Attack);}
            if(!Stand(Foe.Get(),Other,EOperatorUse::RemoteDefuse,false)){Fail(TEXT("a place to shut it down from"));break;}
            Turn(Foe.Get(),Site(Other)+FVector(0,0,20));Go(55,.3);break;
        case 55:if(!H||S->RelayEnds<=0){if(Now>At+10)Fail(*FString::Printf(TEXT("hold %d began"),Try));break;}
            Since=H->Since;Check(FString::Printf(TEXT("hold %d: 15 s of its own"),Try),FMath::Abs(S->RelayEnds-Since-15)<.001);Go(56,0);break;
        case 56:
            if(Try<4){
                if(S->RelayEnds>0){if(Now>At+8)Fail(*FString::Printf(TEXT("%s stops it"),Ways[Try]));break;}
                Check(FString::Printf(TEXT("%s stops it, after %.1f s"),Ways[Try],Now-Since),IsLive()&&!H);Go(54,1.5);
            }else if(Try==4){
                if(Now<Since+2)break;
                Foe->TakeDamage(500,FDamageEvent(),Me->GetController(),Me.Get());Go(57,.15);
            }else{
                if(Now<Since+3)break;
                const bool Ok=Stand(Pal,Other,EOperatorUse::RemoteDefuse,true);Pal->SetUsing(true);const auto* P=Hands.Find(Pal);PalSince=P?P->Since:0;UpdateRelay();
                Check(TEXT("a second hold leaves the first one's countdown alone"),Ok&&P&&FMath::Abs(S->RelayEnds-Since-15)<.001);Go(58,0);
            }break;
        case 57:Check(TEXT("death stops it"),!Foe->IsAlive()&&S->RelayEnds==0&&IsLive());Go(54,2);break;
        case 58:
            if(!Leave){if(IsLive()){if(Now>Since+17)Fail(TEXT("shut down by hand"));break;}}
            else{if(Foe.IsValid()&&Foe->Controller){if(Now>At+10)Fail(TEXT("the defender left"));break;}
                Go(59,.1);break;}
            Check(FString::Printf(TEXT("shut down by hand after %.2f s: %s"),Now-Since,*S->Reason),FMath::Abs(Now-Since-15)<.1&&S->Winner==1-First&&S->Reason.StartsWith(TEXT("Remote shutdown"))&&S->RelaySite<0&&S->RelayEnds==0);Go(60,0);break;
        case 59:
            if(IsLive()&&PalSince>0){Check(FString::Printf(TEXT("they left: the countdown is the other one's own, %.1f s"),S->RelayEnds-Now),FMath::Abs(S->RelayEnds-PalSince-15)<.001);PalSince=-PalSince;}
            if(IsLive()){if(Now>-PalSince+17)Fail(TEXT("the other one finished"));break;}
            Check(FString::Printf(TEXT("the other one took a full %.2f s: %s"),Now+PalSince,*S->Reason),FMath::Abs(Now+PalSince-15)<.1&&S->Winner==1-First&&S->RelaySite<0);Go(60,0);break;
        case 60:
            if(S->Phase!=EOperatorPhase::Live||S->Round<=ContractMatch::RoundsPerHalf){if(Now>At+60)Fail(TEXT("another round"));break;}
            Check(TEXT("next round: sides swapped, same contract, nothing left over"),S->Attack==1-First&&OC::IsDoubleCross(Job[0])&&S->RelaySite<0&&S->RelayEnds==0&&S->FuseSite<0&&!Bomb->bPlanted);Go(61,2);break;
        default:Step=99;
        }
        if(Step!=99)return;
    }

    if((Kind==OC::DoubleCross||Kind==OC::DoubleCross+32)&&Step==2){
        auto* Runner=Side[0][0];auto* Guard=Side[1][0];auto* Backup=Side[1][1];
        auto ReachRing=[&](AOperatorCharacter* Who,int32 I,EOperatorUse Want){
            for(float R:{85.f,160.f,240.f})if(Beside(Who,Site(I),R,Want))return true;
            return false;
        };
        auto HoldFor=[&](AOperatorCharacter* Who,double Seconds){
            Who->SetUsing(true);
            if(auto* H=Hands.Find(Who)){H->Since=Now-Seconds;return true;}
            return false;
        };
        auto Plant=[&](int32 I){
            Again();Bomb->Carrier=Runner;
            if(!ReachRing(Runner,I,EOperatorUse::PlantBomb)||!HoldFor(Runner,Goal(I).Arm))return false;
            Runner->SetUsing(false);
            return S->FuseSite==I&&S->RelaySite==1-I&&S->RelayEnds==0&&Bomb->bPlanted&&
                FMath::Abs(S->FuseEnds-Now-OperatorDoubleCross::Fuse)<.01;
        };
        Check(TEXT("Double Cross is the offered contract"),Job[0]==Kind&&!Decoy&&S->RelaySite<0);
        for(int32 I=0;I<2;++I){
            const int32 Other=1-I;
            const bool Armed=Plant(I);
            Check(FString::Printf(TEXT("plant at %d enables the other ring"),I),Armed);
            if(!Armed)continue;
            Guard->bKit=I!=0;
            const bool Ready=ReachRing(Guard,Other,EOperatorUse::RemoteDefuse);
            Put(Runner,Guard->GetActorLocation()-FVector(0,0,95));
            Check(TEXT("only defenders can use the relay"),Ready&&CanUse(Runner)!=EOperatorUse::RemoteDefuse);
            Put(Runner,Starts[0][0].GetLocation()-FVector(0,0,95));
            bool Ok=Ready&&HoldFor(Guard,7);
            TickHands();
            Check(TEXT("public 15 second shutdown with or without kit"),Ok&&FMath::Abs(S->RelayEnds-Now-8)<.01);
            Guard->SetUsing(false);TickHands();
            Check(TEXT("release resets the relay"),IsLive()&&!Hands.Contains(Guard)&&S->RelayEnds==0);
            Ok=HoldFor(Guard,9)&&ReachRing(Backup,Other,EOperatorUse::RemoteDefuse)&&HoldFor(Backup,7);
            TickHands();
            Check(TEXT("two shutdowns do not add together"),Ok&&IsLive()&&FMath::Abs(S->RelayEnds-Now-6)<.01);
            Guard->SetUsing(false);TickHands();
            Check(TEXT("second defender retains only their own work"),FMath::Abs(S->RelayEnds-Now-8)<.01);
            Put(Backup,Starts[1][1].GetLocation()-FVector(0,0,95));TickHands();
            Check(TEXT("leaving the ring cancels"),!Hands.Contains(Backup)&&S->RelayEnds==0);
            Backup->SetUsing(false);
            Ok=HoldFor(Guard,15.01);Guard->SetUsing(false);
            Check(TEXT("completed shutdown settles on release"),Ok&&S->Winner==1-S->Attack&&S->History.Num()==1&&
                S->RelaySite<0&&S->RelayEnds==0&&S->Reason.StartsWith(TEXT("Remote shutdown")));
            Ok=Plant(I)&&ReachRing(Guard,Other,EOperatorUse::RemoteDefuse)&&HoldFor(Guard,8)&&
                Beside(Backup,Bomb->Where(),75,EOperatorUse::Defuse)&&HoldFor(Backup,5.01);
            SettleWork();
            Check(TEXT("direct kit wins during remote shutdown"),Ok&&S->Reason==TEXT("Bomb defused")&&S->History.Num()==1);
            Ok=Plant(I)&&ReachRing(Guard,Other,EOperatorUse::RemoteDefuse);
            S->FuseEnds=Now+15;
            Check(TEXT("too late for a fresh remote start"),Ok&&CanUse(Guard)!=EOperatorUse::RemoteDefuse);
            S->FuseEnds=Now+30;
            Ok=HoldFor(Guard,8);TickHands();
            Guard->TakeDamage(500,FDamageEvent(),Runner->GetController(),Runner);
            TickHands();
            Check(TEXT("death clears a remote shutdown"),Ok&&!Guard->IsAlive()&&IsLive()&&S->RelayEnds==0);
            Ok=Plant(I)&&ReachRing(Guard,Other,EOperatorUse::RemoteDefuse)&&HoldFor(Guard,15);
            S->FuseEnds=Now;SettleWork();TickGoal(.1f);
            Check(TEXT("fuse wins exact shutdown tie"),Ok&&S->Winner==S->Attack&&S->History.Num()==1);
            Ok=Plant(I);
            for(auto* C:Side[1])C->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
            if(bSecurePending)EndSecuredSite();
            Check(TEXT("secured plant closes the relay and pays the planted site"),Ok&&S->Winner==S->Attack&&
                S->RelaySite<0&&S->RelayEnds==0&&Runner->Health==100&&Bank[S->Attack]-5000==Goal(I).Pay);
        }
        Step=99;
    }

    // Tools/CheckMatch.ps1 -Tour Edge -Job 13. Exercise the actual hand queue,
    // including releasing E on the frame the two-second inspection completes.
    if(Kind==OC::FalseFlag&&Step==2&&Show)Step=30;
    if(Kind==OC::FalseFlag&&Step==2){
        Check(TEXT("two distinct carriers"),Decoy&&Bomb->Carrier&&Decoy->Carrier&&Bomb->Carrier!=Decoy->Carrier);
        EachPlayer([&](AOperatorPlayer& P){
            Check(TEXT("only attackers get the device identity"),P.Team==S->Attack?
                P.Plan.DecoyDevice==Decoy:P.Plan.DecoyDevice==nullptr);
        });
        if(!Bad){
            Again();
            auto* Runner=Side[0][0];auto* Partner=Side[0][1];auto* Guard=Side[1][0];
            Bomb->Carrier=Runner;Decoy->Carrier=Partner;
            Put(Runner,Grid.Snap(Site(0)));
            LetGo(Runner);
            Check(TEXT("fallen carrier leaves real bomb"),!Bomb->Carrier&&Decoy->Carrier==Partner);
            Put(Runner,Grid.Snap(Site(1)));
            Put(Partner,Bomb->At);
            TickGoal(.1f);
            Check(TEXT("decoy carrier recovers real bomb without holding both"),Bomb->Carrier==Partner&&!Decoy->Carrier);
            Bomb->Carrier=Runner;Decoy->Carrier=Partner;
            auto Work=[&](AOperatorCharacter* Who,double Held){
                Who->SetUsing(true);
                auto* H=Hands.Find(Who);
                if(H)H->Since=Now-(Held<0?H->Duration:Held);
                const bool Started=H!=nullptr;
                Who->SetUsing(false);
                return Started;
            };
            auto PlantAt=[&](AOperatorCharacter* Who,int32 I){
                for(float R:{85.f,160.f,240.f})if(Beside(Who,Site(I),R,EOperatorUse::PlantBomb))return Work(Who,-1);
                return false;
            };
            Check(TEXT("fake produces an alarm without a live fuse"),PlantAt(Partner,0)&&
                Decoy->bPlanted&&S->SignalUntil[0]>Now&&RealFuse()==0&&Alarm(false)==0);
            Put(Runner,Decoy->Where());
            Check(TEXT("one device per site"),CanUse(Runner)!=EOperatorUse::PlantBomb);
            Check(TEXT("real plant at B behind the fake"),PlantAt(Runner,1)&&Bomb->bPlanted&&RealFuse()>Now);
            Check(TEXT("two public signals and no public answer"),S->SignalUntil[0]>Now&&S->SignalUntil[1]>Now&&S->FuseEnds==0&&S->FuseSite<0);
            if(Beside(Guard,Decoy->Where(),75,EOperatorUse::Defuse)){
                Check(TEXT("early release keeps the decoy"),Work(Guard,1.90)&&Decoy->bPlanted);
                const double Deadline=RealFuse();
                Check(TEXT("two seconds clears only the decoy"),Work(Guard,2.)&&!Decoy->bPlanted&&
                    S->SignalUntil[0]==0&&Alarm(false)==1&&IsLive()&&RealFuse()==Deadline);
            }else Check(TEXT("reach the decoy"),false);
            if(Beside(Guard,Bomb->Where(),75,EOperatorUse::Defuse)){
                Check(TEXT("inspection does not shorten a real defuse"),Work(Guard,2.)&&Bomb->bPlanted&&IsLive());
                Check(TEXT("full defuse wins for defence"),Work(Guard,-1)&&S->Winner==1-S->Attack&&S->FuseSite==1);
            }else Check(TEXT("reach the bomb"),false);
        }
        Step=Bad?99:20;Row=0;return;
    }
    if(Kind==OC::FalseFlag&&Step>=20&&Step<99){
        static double Seen[2][4];
        const int32 A=S->Attack;auto& Us=Side[0];auto& Them=Side[1];
        auto Hand=[&](int32 Real,int32 Fake){Again();Bomb->Carrier=Real<0?nullptr:Us[Real];Decoy->Carrier=Fake<0?nullptr:Us[Fake];};
        auto Reach=[&](AOperatorCharacter* Who,int32 I){for(float R:{40.f,85.f,160.f,240.f})if(Beside(Who,Site(I),R,EOperatorUse::PlantBomb))return true;return false;};
        // Holds E so that the work is, or would be, done this many seconds ago.
        auto Hold=[&](AOperatorCharacter* Who,double Ago=0){
            Who->SetUsing(true);auto* H=Hands.Find(Who);if(!H)return false;
            H->Since=Now-Ago-(H->What==EOperatorUse::Defuse&&H->Target.Get()==Decoy.Get()?OperatorFalseFlag::Inspect:H->Duration);return true;};
        auto PlantIt=[&](AOperatorCharacter* Who,int32 I){const bool Ok=Reach(Who,I)&&Hold(Who);SettleWork();Who->SetUsing(false);return Ok;};
        auto Look=[&](double* Out){Out[0]=S->SignalUntil[0]>0?S->SignalUntil[0]-Now:0;Out[1]=S->SignalUntil[1]>0?S->SignalUntil[1]-Now:0;Out[2]=S->FuseSite;Out[3]=S->FuseEnds;};
        auto Same=[&]{bool Ok=true;for(int32 I=0;I<4;++I)Ok&=FMath::IsNearlyEqual(Seen[0][I],Seen[1][I],.002);return Ok;};
        const TCHAR* Name[2]={TEXT("A"),TEXT("B")};
        auto Pay=[&](int32 I){return OC::GoalAt(0,Job[0],I).Pay;};
        auto Money=[&]{return Bank[A]-5000;};
        auto Beaten=[&](const TCHAR* Why){return S->Winner==1-A&&S->Reason==Why&&S->History.Num()==1&&Bank[1-A]-5000==OC::GoalAt(1,Job[1],0).Pay;};
        if(Step==20){
            // Who gets which must not follow from which device or player came first.
            {TArray<AOperatorCharacter*> Team;for(auto* C:Us)Team.Add(C);const auto* Actor=Decoy.Get();int32 Kept=0,Clash=0;
            for(int32 I=0;I<400;++I){AssignDevices(Team);Kept+=Decoy.Get()==Actor;Clash+=!Bomb->Carrier||!Decoy->Carrier||Bomb->Carrier==Decoy->Carrier;}
            Check(FString::Printf(TEXT("the same object is the decoy %d times in 400"),Kept),Kept>150&&Kept<250&&!Clash);}
            for(int32 I=0;I<2;++I){   // Both orders at both sites: the same picture for the defenders.
                for(int32 Fake=0;Fake<2;++Fake){
                    Hand(0,1);const bool Ok=PlantIt(Us[Fake],I);Look(Seen[Fake]);
                    Check(FString::Printf(TEXT("%s first at %s"),Fake?TEXT("fake"):TEXT("real"),Name[I]),Ok&&S->SignalUntil[I]>Now&&S->SignalUntil[1-I]==0&&(RealFuse()>0)==!Fake&&Alarm(false)==I);
                }
                Check(FString::Printf(TEXT("one alarm at %s looks the same either way"),Name[I]),Same()&&Seen[0][2]<0&&Seen[0][3]==0);
                for(int32 Fake=0;Fake<2;++Fake){
                    Hand(0,1);bool Ok=PlantIt(Us[Fake],I);Signals.Until[I]-=7;PublishSignals();Ok&=PlantIt(Us[1-Fake],1-I);Look(Seen[Fake]);
                    Check(FString::Printf(TEXT("%s at %s seven seconds before the other"),Fake?TEXT("fake"):TEXT("real"),Name[I]),Ok&&Bomb->bPlanted&&Decoy->bPlanted&&Signals.Real==(Fake?1-I:I)&&Signals.Fake==1-Signals.Real&&Alarm(false)==I);
                    // The real one goes off, whichever came first, and pays for its own site.
                    const int32 Live=Signals.Real;const bool Clear=Fake!=0;
                    if(Clear){ClearDecoy();Ok=S->SignalUntil[I]==0&&S->SignalUntil[1-I]>Now&&IsLive();}
                    Signals.Until[Live]=Now-.001;TickGoal(.1f);
                    Check(FString::Printf(TEXT("real at %s pays %d  [%s, %d]"),Name[Live],Pay(Live),*S->Reason,Money()),Ok&&S->Winner==A&&Money()==Pay(Live)&&S->FuseSite==Live&&S->History.Num()==1);
                }
                Check(FString::Printf(TEXT("two alarms, %s first, look the same either way"),Name[I]),Same()&&Seen[0][2]<0&&Seen[0][3]==0);
            }
            ++Step;return;
        }
        if(Step==21){
            for(int32 I=0;I<2;++I){   // Done in the same instant.
                Hand(0,1);bool Ok=Reach(Us[0],I)&&Reach(Us[1],1-I);Us[0]->SetUsing(true);Us[1]->SetUsing(true);Ok&=Hold(Us[0])&&Hold(Us[1]);SettleWork();
                Check(FString::Printf(TEXT("both planted at once, real at %s"),Name[I]),Ok&&Signals.Real==I&&Signals.Fake==1-I&&S->SignalUntil[0]==S->SignalUntil[1]&&S->SignalUntil[0]>Now&&!Bomb->Carrier&&!Decoy->Carrier);
                Signals.Until[0]=Signals.Until[1]=Now-.001;PublishSignals();TickGoal(.1f);
                Check(TEXT("both run out at once: the real one goes off"),S->Winner==A&&Money()==Pay(I));
            }
            {Hand(0,1);bool Ok=Reach(Us[0],0);const FVector P=Us[0]->GetActorLocation();Ok&=Reach(Us[1],0);
            if(FVector::Dist2D(P,Us[1]->GetActorLocation())<70)for(float R:{160.f,240.f,85.f})if(Beside(Us[1],Site(0),R,EOperatorUse::PlantBomb)&&FVector::Dist2D(P,Us[1]->GetActorLocation())>70)break;
            Us[0]->SetUsing(true);Us[1]->SetUsing(true);Ok&=Hold(Us[0])&&Hold(Us[1]);SettleWork();
            const bool Real=Bomb->bPlanted;auto* Left=Us[Real?1:0];auto* Rest=(Real?Decoy:Bomb).Get();
            Check(TEXT("both at the same site at once: only one goes down"),Ok&&Bomb->bPlanted!=Decoy->bPlanted&&Rest->Carrier==Left&&IsLive());
            Left->SetUsing(false);Check(TEXT("and the other can still be planted at the other site"),PlantIt(Left,1)&&Bomb->bPlanted&&Decoy->bPlanted);}
            // Defenders at both, and two at the same one.
            {Hand(0,1);bool Ok=PlantIt(Us[0],1)&&PlantIt(Us[1],0);Ok&=Beside(Them[0],Decoy->Where(),75,EOperatorUse::Defuse)&&Beside(Them[1],Bomb->Where(),75,EOperatorUse::Defuse);
            Them[0]->SetUsing(true);Them[1]->SetUsing(true);auto* H0=Hands.Find(Them[0]);auto* H1=Hands.Find(Them[1]);Ok&=H0&&H1;
            if(Ok){H0->Since=H1->Since=Now-1.99;TickHands();Check(TEXT("the same progress on both after 1.99 s"),Them[0]->PromptPart==Them[1]->PromptPart&&Them[0]->Prompt==Them[1]->Prompt&&Decoy->bPlanted);
                Hands.Find(Them[0])->Since=Hands.Find(Them[1])->Since=Now-2;SettleWork();TickHands();const auto* Still=Hands.Find(Them[1]);
                Check(TEXT("at 2 s the decoy is gone and the other defuse goes on"),!Decoy->bPlanted&&Bomb->bPlanted&&IsLive()&&Still&&Still->Since==Now-2);
                Hold(Them[1]);if(auto* H=Hands.Find(Them[1]))H->Since=Now-H->Duration;SettleWork();Check(TEXT("which wins when it is done"),Beaten(TEXT("Bomb defused")));
            }else Check(TEXT("reach both devices"),false);}
            {Hand(0,1);bool Ok=PlantIt(Us[1],0);const FVector D=Decoy->Where();Ok&=Beside(Them[0],D,75,EOperatorUse::Defuse);const FVector P=Them[0]->GetActorLocation();
            for(int32 K=0;K<16;++K){const FVector Q=D+FRotator(0,K*22.5f,0).RotateVector(FVector(100,0,0));if(!Grid.Free(Q)||FVector::Dist2D(Q,P)<90)continue;Put(Them[1],Grid.Snap(Q));if(CanUse(Them[1])==EOperatorUse::Defuse)break;}
            Them[0]->SetUsing(true);Them[1]->SetUsing(true);Ok&=Hold(Them[0])&&Hold(Them[1]);SettleWork();
            Check(TEXT("two on the same decoy: cleared once, nobody wins"),Ok&&!Decoy->bPlanted&&IsLive()&&S->History.IsEmpty()&&Bomb->Carrier==Us[0]);
            Check(TEXT("the real one can go where the decoy was"),PlantIt(Us[0],0)&&Signals.Real==0);}
            for(const bool Late:{false,true}){   // Killed while checking.
                Hand(0,1);bool Ok=PlantIt(Us[1],0)&&Beside(Them[0],Decoy->Where(),75,EOperatorUse::Defuse)&&Hold(Them[0],Late?.01:-.1);
                Them[0]->TakeDamage(500,FDamageEvent(),Us[0]->GetController(),Us[0]);
                Check(Late?TEXT("killed just after two seconds: cleared"):TEXT("killed just before two seconds: still there"),Ok&&!Them[0]->IsAlive()&&Decoy->bPlanted==!Late&&IsLive());
            }
            {Hand(0,1);const bool Ok=PlantIt(Us[1],0);Signals.Until[0]=Now;TickGoal(.1f);
            Check(TEXT("a decoy left alone runs out: no blast, no winner"),Ok&&IsLive()&&!Decoy->bPlanted&&S->SignalUntil[0]==0&&S->SignalUntil[1]==0&&S->History.IsEmpty()&&Us[1]->IsAlive());
            Check(TEXT("and can't be used twice"),!Signals.CanPlant(true,0)&&!Signals.CanPlant(true,1)&&Signals.CanPlant(false,0));}
            ++Step;return;
        }
        if(Step==22){   // On the ground.
            const FVector Mid=Grid.Snap(FVector(Sites[0])*.3f),Far=Grid.Snap(FVector(Sites[1])*.3f);
            auto Lay=[&](bool Real,bool Fake){Hand(0,1);for(int32 I=0;I<5;++I){Put(Us[I],Far);Put(Them[I],Far);}if(Real){Put(Us[0],Mid);LetGo(Us[0]);}if(Fake){Put(Us[1],Mid);LetGo(Us[1]);}Put(Us[0],Far);Put(Us[1],Far);};
            auto Walk=[&](AOperatorCharacter* Who){Put(Who,Mid);TickGoal(.1f);};
            Lay(false,true);Walk(Them[0]);Check(TEXT("defenders can't take a fallen decoy"),!Decoy->Carrier);Put(Them[0],Far);
            Walk(Us[0]);Check(TEXT("nor whoever has the real bomb"),!Decoy->Carrier&&Bomb->Carrier==Us[0]);Put(Us[0],Far);
            Walk(Us[2]);Check(TEXT("another attacker can"),Decoy->Carrier==Us[2]);
            Lay(true,false);Walk(Them[0]);Check(TEXT("defenders can't take a fallen bomb"),!Bomb->Carrier);Put(Them[0],Far);
            Walk(Us[2]);Check(TEXT("another attacker takes the bomb"),Bomb->Carrier==Us[2]&&Decoy->Carrier==Us[1]);
            Lay(true,true);Walk(Us[2]);Check(TEXT("both on one spot: one person ends up with the real one"),Bomb->Carrier==Us[2]&&!Decoy->Carrier);
            Put(Us[3],Mid);TickGoal(.1f);Check(TEXT("and the next one takes the decoy"),Decoy->Carrier==Us[3]);
            {Hand(0,1);for(int32 I=0;I<5;++I){Put(Us[I],Far);Put(Them[I],Far);}bool Ok=PlantIt(Us[0],1);Put(Us[1],Mid);LetGo(Us[1]);Put(Us[1],Far);Put(Us[0],Far);Walk(Us[2]);
            Check(TEXT("a decoy dropped after the real plant is picked up and planted"),Ok&&Decoy->Carrier==Us[2]&&PlantIt(Us[2],0)&&Signals.Fake==0&&Signals.Real==1);}
            {Hand(0,1);auto Bot=[&](AOperatorCharacter* C,FVector& W,bool& U){return DeviceErrand(C,W,U);};FVector W;bool U=false;
            for(int32 I=0;I<5;++I)Put(Them[I],Far);
            const bool Ok=PlantIt(Us[1],0)&&PlantIt(Us[0],1);int32 Sent[2]={0,0},Sent2[2]={0,0};
            for(auto* C:Them)if(Bot(C,W,U))++Sent[FVector::Dist2D(W,Sites[0])<FVector::Dist2D(W,Sites[1])?0:1];
            for(int32 I=1;I<5;++I)Them[I]->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
            Signals.Until[1]-=5;PublishSignals();if(Bot(Them[0],W,U))++Sent2[FVector::Dist2D(W,Sites[0])<FVector::Dist2D(W,Sites[1])?0:1];
            Check(FString::Printf(TEXT("defending bots go to both alarms, %d and %d, and one alone to the first to run out, %d and %d"),Sent[0],Sent[1],Sent2[0],Sent2[1]),Ok&&Sent[0]==1&&Sent[1]==1&&Sent2[0]==0&&Sent2[1]==1);}
            if(auto* PC=GetWorld()->GetFirstPlayerController())if(auto* Me=Cast<AOperatorCharacter>(PC->GetPawn());Me&&Me->Team==A)for(const bool Fake:{false,true}){   // Whoever has one leaves the game.
                Hand(0,1);auto* Mate=Us[0]==Me?Us[2]:Us[0];auto* Mine=(Fake?Decoy:Bomb).Get();auto* Other=(Fake?Bomb:Decoy).Get();Mine->Carrier=Me;Other->Carrier=Mate;
                auto* PS=PC->GetPlayerState<AOperatorPlayer>();Put(Me,Mid);const int32 Seat=PS->Team;Depart(PC);
                Check(Fake?TEXT("the decoy carrier leaves: it stays on the ground"):TEXT("the bomb carrier leaves: it stays on the ground"),!Mine->Carrier&&!Mine->bPlanted&&FVector::Dist2D(Mine->At,Mid)<100&&Other->Carrier==Mate);
                PS->Team=int8(Seat);
            }
            ++Step;Row=0;return;
        }
        // What the clock and the last player standing decide. These go through the regular look.
        struct FEnd{const TCHAR* Name;bool Real,Fake;int32 Dead;bool Clock;int32 Busy;const TCHAR* Why;int32 Won;};   // Dead: 0 attackers, 1 defenders. Busy: 0 real, 1 fake. Won: 0 attackers, 1 defenders, -1 goes on.
        static const FEnd Ends[]={
            {TEXT("attackers gone, only the decoy down"),false,true,0,false,-1,TEXT("Attackers eliminated"),1},
            {TEXT("attackers gone, real one down"),true,false,0,false,-1,TEXT(""),-1},
            {TEXT("attackers gone, both down"),true,true,0,false,-1,TEXT(""),-1},
            {TEXT("defenders gone, only the decoy down"),false,true,1,false,-1,TEXT("Defenders eliminated"),0},
            {TEXT("defenders gone, real only"),true,false,1,false,-1,TEXT("Site B secured"),0},
            {TEXT("defenders gone, both planted"),true,true,1,false,-1,TEXT("Site B secured"),0},
            {TEXT("time out, only the decoy down"),false,true,-1,true,-1,TEXT("Time ran out"),1},
            {TEXT("time out while planting the decoy"),false,false,-1,true,1,TEXT("Time ran out"),1},
            {TEXT("time out while planting the real one"),false,false,-1,true,0,TEXT(""),-1},
            {TEXT("time out while planting the real one, decoy down"),false,true,-1,true,0,TEXT(""),-1},
            {TEXT("time out, real one down"),true,false,-1,true,-1,TEXT(""),-1}};
        if(Step>=30){
            static int32 RealFirst=0;static AOperatorCharacter *Me=nullptr,*Mate=nullptr,*Foe=nullptr;
            if(Now<At)return;
            auto Turn=[&](AOperatorCharacter* C,const FVector& To){if(auto* PC=Cast<APlayerController>(C->Controller)){FRotator R=(To-C->Eye()).Rotation();PC->ClientSetRotation(R,true);PC->SetControlRotation(R);}};
            auto Watch=[&](AOperatorCharacter* C,const FVector& To,float Far){   // Somewhere with a clear view of it.
                for(int32 I=0;I<16;++I){const FVector P=To+FRotator(0,I*22.5f+11,0).RotateVector(FVector(Far,0,0));if(!Grid.Free(P)||!Grid.Clear(Grid.Snap(P),Grid.Snap(To)))continue;Put(C,Grid.Snap(P));break;}
                Turn(C,To+FVector(0,0,25));};
            auto Next=[&](double Wait){++Step;At=Now+Wait;};
            auto* One=RealFirst?Bomb.Get():Decoy.Get();auto* Two=RealFirst?Decoy.Get():Bomb.Get();
            switch(Step){
            case 30:FParse::Value(FCommandLine::Get(),TEXT("OperatorEdgeHalf="),RealFirst);
                for(auto* C:Us)(C->IsPlayerControlled()?Me:Mate)=C;for(auto* C:Them)if(C->IsPlayerControlled())Foe=C;
                Check(TEXT("a person on each side"),Me&&Mate&&Foe);if(Bad){Step=99;break;}
                Again();S->EndsAt=float(Now)+100;NextTick=0;One=RealFirst?Bomb.Get():Decoy.Get();Two=RealFirst?Decoy.Get():Bomb.Get();One->Carrier=Me;Two->Carrier=Mate;Next(2.5);break;
            case 31:{const FVector P=Grid.Snap(FMath::Lerp(Sites[0],Sites[1],.35f));Put(Mate,P);LetGo(Mate);Put(Mate,Grid.Snap(FVector(Sites[1])*.6f));Watch(Me,Two->At,330);Watch(Foe,Two->At,420);Next(2.5);break;}
            case 32:Put(Mate,FVector(Two->At));Next(2);break;
            case 33:Check(TEXT("picked up again"),Two->Carrier==Mate);Check(TEXT("a place to plant"),Reach(Me,0));Turn(Me,Site(0)+FVector(0,0,60));Watch(Foe,Feet(Me),450);Next(.5);break;
            case 34:Me->SetUsing(true);Next(.1);break;
            case 35:if(!One->bPlanted){if(Now>At+12){Check(TEXT("planted by hand"),false);Step=99;}break;}Me->SetUsing(false);Watch(Me,FVector(One->At),380);Watch(Foe,FVector(One->At),300);Next(2.5);break;
            case 36:Check(TEXT("the second one at the other site"),PlantIt(Mate,1));Next(2.5);break;
            case 37:Check(TEXT("reach the decoy"),Beside(Foe,Decoy->Where(),75,EOperatorUse::Defuse));Turn(Foe,Decoy->Where());Next(.5);break;
            case 38:Foe->SetUsing(true);Next(1.5);break;
            case 39:Foe->SetUsing(false);Check(TEXT("let go early: still there"),Decoy->bPlanted);Next(1.5);break;
            case 40:Foe->SetUsing(true);Next(2.2);break;
            case 41:Foe->SetUsing(false);Check(TEXT("cleared by hand"),!Decoy->bPlanted&&IsLive());Next(2.5);break;
            case 42:Check(TEXT("reach the real one"),Beside(Foe,Bomb->Where(),75,EOperatorUse::Defuse));Turn(Foe,Bomb->Where());Next(.5);break;
            case 43:Foe->SetUsing(true);Next(2.6);break;
            case 44:Check(TEXT("still working on the real one"),Bomb->bPlanted&&IsLive());Next(3.2);break;
            case 45:Check(TEXT("defused by hand"),!IsLive()&&S->Reason==TEXT("Bomb defused"));Next(2);break;
            default:Step=99;
            }
            if(Step!=99)return;
        }
        if(Step==23){
            if(Row>=int32(UE_ARRAY_COUNT(Ends))){Step=99;}
            else{
                const auto& E=Ends[Row];Hand(0,1);bool Ok=true;
                if(E.Real)Ok&=PlantIt(Us[0],1);if(E.Fake)Ok&=PlantIt(Us[1],0);
                if(E.Busy>=0)Ok&=Reach(Us[E.Busy],E.Busy?0:1);
                if(!Ok)Check(FString(TEXT("could not lay out: "))+E.Name,false);
                if(E.Busy>=0)Us[E.Busy]->SetUsing(true);
                if(E.Dead>=0)for(auto* C:Side[E.Dead])C->TakeDamage(500,FDamageEvent(),nullptr,nullptr);
                if(E.Clock)S->EndsAt=float(Now)+.15f;
                NextTick=0;At=Now+.6;++Step;return;
            }
        }
        if(Step==24){
            if(Now<At)return;const auto& E=Ends[Row];const int32 Want=E.Won<0?-1:E.Won?1-A:A;
            bool Ok=S->Winner==Want&&S->Reason==E.Why&&S->History.Num()==(Want<0?0:1)&&IsLive()==(Want<0);
            if(E.Won==0)Ok&=Money()==(E.Real?Pay(1):OC::PlainWin);
            if(E.Won==0&&E.Real)Ok&=S->FuseSite==1&&!Bomb->bPlanted&&!Decoy->bPlanted&&Us[0]->Health==100&&Us[1]->Health==100;
            if(E.Won==1)Ok&=Money()==9000;
            if(E.Busy==0)Ok&=S->bLastPush;
            Check(FString::Printf(TEXT("%s  [%s, %d]"),E.Name,S->Reason.IsEmpty()?TEXT("round goes on"):*S->Reason,Money()),Ok);
            for(auto* C:Us)C->SetUsing(false);
            ++Row;Step=23;return;
        }
    }

    // --- The bomb against the hands ---
    enum EEvent{None,Release,Death,Switch,Reload,Grenade,Drop,Leave,Run};
    enum EEnd{Defused,Blown,Cut_,Goes_on};
    // Times are seconds after the fuse runs out, 9 for "not in this case". The last look falls before Event, the next one at +0.06.
    struct FCase{const TCHAR* Name;double Event;EEvent What;double Defuse,Cutting;EEnd Want;bool bNoBomb=false,bBare=false;};
    static const FCase Cases[]={
        {TEXT("released before it was done: explosion"),-.05,Release,-.04,9,Blown},
        {TEXT("released after it was done: defused"),-.02,Release,-.04,9,Defused},
        {TEXT("the same without a kit"),-.02,Release,-.04,9,Defused,false,true},
        {TEXT("killed after it was done: defused, and nobody dies"),-.02,Death,-.04,9,Defused},
        {TEXT("killed before it was done: explosion"),-.05,Death,-.04,9,Blown},
        {TEXT("changed guns after it was done: defused"),-.02,Switch,-.04,9,Defused},
        {TEXT("changed guns before it was done: explosion"),-.05,Switch,-.04,9,Blown},
        {TEXT("reloaded after it was done: defused"),-.02,Reload,-.04,9,Defused},
        {TEXT("took out a grenade after it was done: defused"),-.02,Grenade,-.04,9,Defused},
        {TEXT("dropped the gun after it was done: defused"),-.02,Drop,-.04,9,Defused},
        {TEXT("ran off after it was done: defused"),-.02,Run,-.08,9,Defused},
        {TEXT("held to the end, done exactly with the fuse: explosion"),-.02,None,0,9,Blown},
        {TEXT("held to the end, 0.03 s late: explosion"),-.02,None,.03,9,Blown},
        {TEXT("released 0.03 s after the fuse, done 0.01 s after it: explosion"),.03,Release,.01,9,Blown},
        {TEXT("released after the fuse, done before it: defused"),.03,Release,-.04,9,Defused},
        {TEXT("last cut 0.02 s before the defuse: power cut"),-.02,None,-.04,-.06,Cut_},
        {TEXT("last cut 0.03 s after the defuse: defused"),-.005,None,-.04,-.01,Defused},
        {TEXT("last cut 0.03 s after the fuse: explosion"),-.02,None,9,.03,Blown},
        {TEXT("both let go, cut first: power cut"),-.02,Release,-.04,-.06,Cut_},
        {TEXT("cut done, then released: power cut"),-.02,Release,9,-.04,Cut_,true},
        {TEXT("cut done, then killed: power cut"),-.02,Death,9,-.04,Cut_,true},
        {TEXT("cut done, then changed guns: power cut"),-.02,Switch,9,-.04,Cut_,true},
        {TEXT("cut released too early: nothing"),-.05,Release,9,-.04,Goes_on,true},
        {TEXT("killed just before the cut is done: nothing"),-.05,Death,9,-.04,Goes_on,true},
        {TEXT("changed guns just before the cut is done: nothing"),-.05,Switch,9,-.04,Goes_on,true}};
    if(Kind==9){
        const int32 Of=UE_ARRAY_COUNT(Cases);static int32 Half=-1;static const bool One=FParse::Value(FCommandLine::Get(),TEXT("OperatorEdgeHalf="),Half);
        if(One&&Half==1&&Row<Of)Row=Of;
        if(Row>=(One&&Half==0?Of:Of*2)){Step=99;}
        else{
            // Twice over, with other people in other places in the actor list.
            const auto& C=Cases[Row%Of];const bool Second=Row>=Of;
            if(Step==2){
                Again();Def=Side[1][Second?4:0];Cut=Side[0][Second?0:4];Def->bKit=!C.bBare;
                AOperatorItem* Box=nullptr;int32 N=0;for(auto& B:Boxes)if(B&&B->Site==0){B->bOpen=++N==3;if(B->bOpen)Box=B;}
                Capture[0]=2.f/3;if(!C.bNoBomb)Arm(1);
                bool Ok=Box!=nullptr;if(C.Defuse<9)Ok&=Beside(Def,Bomb->At,75,EOperatorUse::Defuse);if(C.Cutting<9)Ok&=Box&&Beside(Cut,Box->At,95,EOperatorUse::CutBox);
                if(C.What==Reload)Def->Gun->Put(0,M4,FIntPoint(5,60));   // Now, as it counts as drawing the gun.
                if(!Ok){Check(FString(TEXT("could not lay out: "))+C.Name,false);++Row;return;}
                At=Now+.65;++Step;return;
            }
            if(Step==3){
                if(Now<At)return;
                // Run needs a frame between being done and leaving. The rest happen in this very frame.
                const double Lead=C.What==Run?-.02+.09:0,Fuse=Now-C.Event+Lead;
                if(!C.bNoBomb)S->FuseEnds=Fuse;
                // Both keys down first: pressing one hands out whatever the other had already finished.
                if(C.Defuse<9)Def->SetUsing(true);if(C.Cutting<9)Cut->SetUsing(true);
                auto Begin=[&](AOperatorCharacter* Who,double Done){if(auto* H=Hands.Find(Who)){H->Since=Fuse+Done-H->Duration;return true;}return false;};
                bool Ok=true;if(C.Defuse<9)Ok&=Begin(Def,C.Defuse);if(C.Cutting<9)Ok&=Begin(Cut,C.Cutting);
                if(!Ok){Check(FString(TEXT("could not begin: "))+C.Name,false);++Row;Step=2;return;}
                NextTick=float(Fuse+.06);EventAt=Fuse+C.Event;Fired=false;Was=100;++Step;
            }
            if(Step==4){
                auto* Who=C.Defuse<9?Def:Cut;
                if(!Fired&&Now>=EventAt-1e-6){
                    Fired=true;
                    if(C.What==Release){Who->SetUsing(false);if(C.Defuse<9&&C.Cutting<9)Cut->SetUsing(false);}
                    if(C.What==Death){auto* By=C.Defuse<9?Cut:Def;Who->TakeDamage(500,FDamageEvent(),By->GetController(),By);}
                    if(C.What==Switch){Who->Gun->Swap(1);Check(TEXT("other gun in hand"),Who->Gun->InHand()==1||S->Phase!=EOperatorPhase::Live);}
                    if(C.What==Reload){Who->Gun->Reload();Check(TEXT("reloading"),Who->Gun->IsReloading()||S->Phase!=EOperatorPhase::Live);}
                    if(C.What==Grenade)Who->ReadyNade(0);
                    if(C.What==Drop)DropKey(Who);
                }
                if(Fired&&C.What==Run&&S->Phase==EOperatorPhase::Live)Who->GetCharacterMovement()->Velocity=FVector(300,0,0);
                if(Now<EventAt+.18)return;
                const int32 A=S->Attack,Money=Bank[A]-5000,Theirs=Bank[1-A]-5000;const bool Alive_=Who->IsAlive()&&Who->Armor==100&&Who->bKit==(Who==Def&&!C.bBare);
                bool Ok=S->History.Num()==(C.Want==Goes_on?0:1)&&S->Blue+S->Orange==S->History.Num();
                if(C.Want==Defused)Ok&=S->Winner==1-A&&S->Reason==TEXT("Bomb defused")&&Alive_&&Theirs==OC::GoalAt(1,Job[1],0).Pay;
                if(C.Want==Blown)Ok&=S->Winner==A&&S->Reason==TEXT("Site B blown up")&&Money==25000;
                if(C.Want==Cut_)Ok&=S->Winner==A&&S->Reason==TEXT("Power cut at A")&&Money==18000&&Alive_;
                if(C.Want==Goes_on)Ok&=S->Phase==EOperatorPhase::Live&&CutAt(0)==2;
                Check(FString::Printf(TEXT("%s%s  [%s, %d and %d]"),C.Name,Second?TEXT(" (others)"):TEXT(""),S->Reason.IsEmpty()?TEXT("round goes on"):*S->Reason,Money,Theirs),Ok);
                ++Row;Step=2;return;
            }
        }
    }
    // --- A hit list with the other site's bomb ticking ---
    if(Kind==11&&Step<99){
        if(Row>1)Step=99;
        else if(Step==2){Again();Arm(0);Def=Side[1][0];Put(Def,Grid.Snap(Site(1)));Fell[1]=2;At=Now+.35;++Step;return;}
        else if(Step==3){
            if(Now<At)return;S->FuseEnds=Now+(Row?-.01:.03);NextTick=float(S->FuseEnds+.06);
            Def->TakeDamage(500,FDamageEvent(),Side[0][0]->GetController(),Side[0][0]);At=Now+.9;++Step;return;
        }else{
            if(Now<At)return;const int32 Money=Bank[S->Attack]-5000;
            Check(FString::Printf(TEXT("%s  [%s, %d]"),Row?TEXT("third kill 0.01 s after the fuse: explosion"):TEXT("third kill 0.03 s before the fuse: hit list"),*S->Reason,Money),
                S->History.Num()==1&&S->Winner==S->Attack&&(Row?S->Reason==TEXT("Site A blown up")&&Money==17000:S->Reason==TEXT("Site B cleared out")&&Money==25000));
            ++Row;Step=2;return;
        }
    }
    // --- The VIP walks out ---
    if(Kind==19&&Step<99){
        auto* PC=GetWorld()->GetFirstPlayerController();auto* PS=PC->GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(PC->GetPawn());const int8 T=S->Attack;
        auto Begin=[&]{PS->Team=T;Again();Vip=Me;Target=1;Put(Me,Grid.Snap(FVector(Sites[0])*.3f));Me->bKit=true;};
        auto On=[&](uint8 Item){int32 N=0;for(const auto& G:Guns)N+=G&&G->Site==Item;return N;};
        auto Die=[&]{Me->TakeDamage(500,FDamageEvent(),Side[1][0]->GetController(),Side[1][0]);};
        Begin();Depart(PC);
        Check(TEXT("a VIP who leaves in the round isn't replaced"),bVipDown&&(!Vip.IsValid()||Vip.Get()==Me));
        Check(TEXT("bots turn to the goal that is left"),Target==0);
        Check(FString::Printf(TEXT("what they carried stays: %d rifle, %d kit"),On(Ak),Kits.Num()),On(Ak)==1&&Kits.Num()==1);
        Depart(PC);Check(TEXT("leaving counts once, whichever callback comes second"),bVipDown&&On(Ak)==1&&Kits.Num()==1);
        Begin();Die();const bool Down=bVipDown;Depart(PC);
        Check(TEXT("a VIP who dies and then leaves isn't replaced"),Down&&bVipDown&&(!Vip.IsValid()||Vip.Get()==Me));
        Check(TEXT("nothing is dropped twice"),On(Ak)==1&&Kits.Num()==1);
        Begin();Deal[T]=1;Depart(PC);
        Check(TEXT("with Body Double, a teammate takes over"),!bVipDown&&bDoubled&&Vip.IsValid()&&Vip.Get()!=Me&&Vip->Team==T);
        auto* Next=Vip.Get();if(Next)Next->TakeDamage(500,FDamageEvent(),Side[1][0]->GetController(),Side[1][0]);
        Check(TEXT("but only once"),bVipDown);
        Begin();Deal[T]=1;Die();Next=Vip.Get();Depart(PC);
        Check(TEXT("dead with Body Double, then leaving: still the same double"),Next&&Next!=Me&&Vip.Get()==Next&&!bVipDown);
        Begin();Orgs[T].What=OC::Vanguard;Die();const bool Coming=Orgs[T].State==1;Depart(PC);
        Check(TEXT("a VIP waiting for Sixth Man who leaves isn't replaced"),Coming&&bVipDown&&(!Vip.IsValid()||Vip.Get()==Me)&&!Returning[T].IsValid());
        Check(TEXT("and bots turn to the goal that is left"),Target==0);
        Begin();S->Phase=EOperatorPhase::Ready;Depart(PC);
        Check(TEXT("before the round begins, somebody else becomes the VIP"),!bVipDown&&!bDoubled&&Vip.IsValid()&&Vip.Get()!=Me);
        PS->Team=T;Step=99;
    }
    if(Step==99){Step=100;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);if(auto* PC=GetWorld()->GetFirstPlayerController())PC->ConsoleCommand(TEXT("quit"));}
#endif
}
