// Tools/CheckMatch.ps1 -Tour Edge: what happens right at a deadline. Each case is laid out at an exact time against the fuse, with
// the server's next regular look put off until after it, as if it had just missed the moment. The rows with job 9 are the table from
// the review of 28 December 2026, played twice with different people; -Half 0 or 1 plays one of the two. -Job 9: a power cut at A against a bomb at B. 11: a bomb at A, a hit list at B. 19: a hit list at A, a VIP at B.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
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
        S->FuseEnds=0;S->FuseSite=-1;Bomb->bPlanted=false;Bomb->Carrier=nullptr;HuntSite=-1;HuntFinished=0;Hands.Reset();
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

    // Tools/CheckMatch.ps1 -Tour Edge -Job 13. Exercise the actual hand queue,
    // including releasing E on the frame the two-second inspection completes.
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
        Step=99;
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
