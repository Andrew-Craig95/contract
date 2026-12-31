// Tools/CheckMatch.ps1 -Tour Weapons: the weapon faults from the review of 31 December 2026 (Reviews/weapon_review.md), played in a real
// match on this machine. The team pool when it is full, a shot into a teammate, drawing another gun after a slow one, a computer
// player's first scoped shot, and a computer player whose main gun has nothing left.
#include "OperatorArmory.h"
#include "OperatorBot.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AOperatorMatch::WeaponCheck(){
#if !UE_BUILD_SHIPPING
    static FString Folder;static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorWeapons="),Folder);if(!Wanted)return;
    using namespace OperatorArmory;using EFate=UOperatorGun::EFate;
    static int32 Step=0,Good=0,Bad=0,Row=0,Rounds=0,Before=0;static double At=0,Began=0,Shot=0;static bool Wrong=false,Clicked=false;
    static AOperatorCharacter *Me=nullptr,*Mate=nullptr,*Foe=nullptr;static FVector From,To,Near;
    auto* S=State();const double Now=GetWorld()->GetTimeSeconds();
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    auto Next=[&](double Wait){++Step;At=Now+Wait;};
    auto Stand=[&](AOperatorCharacter* C,const FVector& P,const FVector& Look){
        C->TeleportTo(P+FVector(0,0,95),FRotator(0,(Look-P).Rotation().Yaw,0),false,true);C->GetCharacterMovement()->StopMovementImmediately();
        if(C->Controller)C->Controller->SetControlRotation(FRotator(0,(Look-P).Rotation().Yaw,0));C->Health=100;};
    auto Face=[&](AOperatorCharacter* C,AOperatorCharacter* Who){C->Controller->SetControlRotation((Who->GetMesh()->GetBoneLocation(TEXT("spine_03"))-C->Eye()).Rotation());};
    auto Bot=[](AOperatorCharacter* C){return Cast<AOperatorBot>(C->Controller);};
    if(Now<At||Step>=99){if(Step==99){Step=100;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);if(auto* PC=GetWorld()->GetFirstPlayerController())PC->ConsoleCommand(TEXT("quit"));}return;}

    if(Step==0){   // The pool, while the shop is open. Sixteen guns lie on the ground, a team each in turn.
        if(S->Phase!=EOperatorPhase::Ready||!S->bLocked||S->bBriefing)return;
        TArray<AOperatorPlayer*> Who[2];for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(auto* P=It->GetPlayerState<AOperatorPlayer>();P&&P->Team>=0&&It->IsAlive())Who[P->Team].Add(P);
        Check(TEXT("two teams are here"),Who[0].Num()&&Who[1].Num());if(Bad){Step=99;return;}
        const uint8 Kinds[]={Ump,Mp5,M4,Fal,P90,Mac10,G36c,Scout};
        auto Fill=[&]{for(auto& G:Guns)if(G)G->Destroy();Guns.Reset();
            for(int32 I=0;I<16;++I){auto* G=GetWorld()->SpawnActor<AOperatorItem>();G->Rounds=FIntPoint(I+1,I);G->Place(AOperatorItem::Gun,Kinds[I/2],Grid.Snap(FVector(Sites[0])));G->Pool=int8(I%2);Guns.Add(G);}};
        auto All=[&](AOperatorPlayer* P){TArray<int32> L;for(const auto& G:Guns)if(G)L.Add(G->Site+1000*G->Pool);L.Add(P->Own[0]+1000*P->Team);L.Sort();return L;};
        auto Hold=[&](AOperatorPlayer* P){P->Own[0]=Ak;Cast<AOperatorCharacter>(P->GetPawn())->Gun->Give(Ak,Glock);};
        for(int32 T=0;T<2;++T)for(const int32 Pick:{T,8+T,14+T}){   // The oldest, one in the middle and the newest of each team's own.
            Fill();auto* P=Who[T][0];Hold(P);const auto Was=All(P);const uint8 Want=Guns[Pick]->Site;const bool Took=TakeFromPool(P,Guns[Pick]);const auto Is=All(P);
            Check(FString::Printf(TEXT("full pool, team %d swaps an AK for gun %d of 16: nobody's gun is lost (%d of %d left)"),T,Pick+1,Is.Num(),Was.Num()),Took&&P->Own[0]==Want&&Is==Was);
        }
        for(int32 T=0;T<2;++T){
            Fill();auto* P=Who[T][0];Hold(P);const auto Was=All(P);PutInPool(P);auto Is=All(P);Is.Remove(int32(None)+1000*T);
            auto Had=Was;Check(FString::Printf(TEXT("full pool, team %d adds an AK: nobody's gun is lost (%d of %d left)"),T,Is.Num(),Had.Num()),Is==Had);
        }
        for(auto& G:Guns)if(G)G->Destroy();Guns.Reset();for(auto& L:Who)for(auto* P:L)if(P->Own[0]==None)Hold(P);
        Next(0);return;
    }
    if(Step==1){
        if(S->Phase!=EOperatorPhase::Live)return;
        S->EndsAt=float(S->GetServerWorldTimeSeconds())+900;
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            if(It->Team<0||!It->Controller)continue;
            if(auto* PC=Cast<APlayerController>(It->Controller)){Me=*It;Me->DisableInput(PC);}else It->Controller->SetActorTickEnabled(false);}
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(Me&&*It!=Me&&It->Team>=0&&It->Controller){if(It->Team==Me->Team){if(!Mate)Mate=*It;}else if(!Foe)Foe=*It;}
        Check(TEXT("a player, a teammate and an opponent"),Me&&Mate&&Foe);
        // A long clear line for the two ends, with room for somebody four metres out.
        TArray<FVector> Places;for(const auto& P:Sites)for(int32 R=300;R<=1800;R+=300)for(int32 A=0;A<360;A+=30){const FVector Q=FVector(P)+FRotator(0,A,0).RotateVector(FVector(R,0,0));if(Grid.Free(Q))Places.Add(Grid.Snap(Q));}
        float Best=0;for(const auto& A:Places)for(const auto& B:Places){const float D=FVector::Dist2D(A,B);if(D>Best&&D<3000&&FMath::Abs(A.Z-B.Z)<30&&Grid.Clear(A,B)){Best=D;From=A;To=B;}}
        Near=From+(To-From).GetSafeNormal2D()*400;Check(FString::Printf(TEXT("a clear line of %.0f m"),Best/100),Best>1800);
        if(Bad>8||!Me||!Mate||!Foe||Best<=1800){Step=99;return;}
        // Everyone else out of the way.
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=Me&&*It!=Mate&&*It!=Foe&&It->Team>=0){It->SetActorEnableCollision(false);It->SetActorLocation(FVector(0,0,-3000));It->GetCharacterMovement()->DisableMovement();}
        Me->Gun->Give(Ak,Glock);Row=0;Next(1.2);return;
    }
    S->EndsAt=float(S->GetServerWorldTimeSeconds())+900;
    // --- A shot into a teammate, then the same one into an opponent ---
    if(Step==2){auto* Hit=Row?Foe:Mate;auto* Rest=Row?Mate:Foe;Stand(Me,From,To);Stand(Hit,Near,From);Stand(Rest,Near+(To-Near).GetSafeNormal2D()*400,From);Hit->Armor=Rest->Armor=0;Face(Me,Hit);Next(.6);return;}
    if(Step==3){auto* Hit=Row?Foe:Mate;Face(Me,Hit);Me->HitAt=-10;Me->Gun->Press();Me->Gun->Release();Next(.3);return;}
    if(Step==4){
        auto* Hit=Row?Foe:Mate;auto* Rest=Row?Mate:Foe;const auto& Notes=Me->Gun->Notes();const bool Told=Notes.Num()==Row+1;
        const auto N=Told?Notes.Last():UOperatorGun::FNote();const bool Wound=[&](EFate F){return F==EFate::Body||F==EFate::Head;}(N.Mine)||N.Server==EFate::Body||N.Server==EFate::Head;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_WEAPONS fate mate=%d mine=%d server=%d saw=%d met=%d health=%.0f behind=%.0f"),!Row,int32(N.Mine),int32(N.Server),N.Saw,N.Met,Hit->Health,Rest->Health);
        if(!Row){
            Check(TEXT("a teammate stops the bullet, and nobody is hurt"),Told&&Hit->Health==100&&Rest->Health==100);
            Check(TEXT("both ends agree on who it met"),Told&&N.Saw==UOperatorGun::TraceId(Mate)&&N.Met==N.Saw);
            Check(TEXT("a teammate isn't called a hit"),Told&&!Wound);
        }else{Check(TEXT("an opponent is called a hit, and is hurt"),Told&&Wound&&N.Server==N.Mine&&Hit->Health<100);Check(TEXT("the hit is confirmed"),Now-Me->HitAt<1);}
        if(++Row<2){Step=2;return;}Row=0;Next(0);return;
    }
    // --- Another gun after a slow one ---
    if(Step==5){Stand(Me,From,To);Stand(Mate,To,From);Stand(Foe,To+(From-To).GetSafeNormal2D()*150,From);Foe->SetCanBeDamaged(false);Me->Gun->Give(Scout,Glock);Wrong=Clicked=false;Next(1.2);return;}
    if(Step==6){Me->Controller->SetControlRotation(FRotator(30,Me->GetControlRotation().Yaw,0));Before=Me->Gun->AmmoIn(0).X;Me->Gun->Press();Me->Gun->Release();Shot=Now;Check(TEXT("the Scout fires"),Me->Gun->AmmoIn(0).X==Before-1);Me->Gun->Swap(1);Next(.45);return;}
    if(Step==7){Rounds=Me->Gun->AmmoIn(1).X;Me->Gun->Press();Me->Gun->Release();Next(.12);return;}
    if(Step==8){
        Check(FString::Printf(TEXT("the Glock fires %.2f s after the Scout, once it is drawn"),.45),Me->Gun->AmmoIn(1).X==Rounds-1);
        Me->Gun->Swap(0);Before=Me->Gun->AmmoIn(0).X;Began=Now;Next(0);return;}
    if(Step==9){   // Straight back to the Scout, clicking all the time. It must take as long as it always did.
        if(Me->Gun->AmmoIn(0).X==Before){Me->Gun->Press();Me->Gun->Release();if(Now-Shot<4)return;}
        Check(FString::Printf(TEXT("back to the Scout: its next shot came %.3f s after the last, drawn after %.3f s"),Now-Shot,Now-Began),Me->Gun->AmmoIn(0).X==Before-1&&Now-Shot>=Gun(Scout)->Interval()-.005&&Now-Began>=Gun(Scout)->EquipTime-.005);
        Next(1.3);return;}
    if(Step==10){Before=Me->Gun->AmmoIn(0).X;Me->Gun->Press();Me->Gun->Release();Shot=Now;Me->Gun->Swap(1);Me->Gun->Swap(0);Next(0);return;}
    if(Step==11){   // Away and back at once.
        if(Me->Gun->AmmoIn(0).X==Before-1){Me->Gun->Press();Me->Gun->Release();if(Now-Shot<4&&Me->Gun->AmmoIn(0).X==Before-1)return;}
        Check(FString::Printf(TEXT("away and straight back doesn't hurry the Scout, %.3f s"),Now-Shot),Me->Gun->AmmoIn(0).X==Before-2&&Now-Shot>=Gun(Scout)->Interval()-.005);Row=0;Next(1);return;}
    // --- A computer player's first shot with a scope: at a distance, after changing guns, and close up ---
    if(Step==12){
        Stand(Mate,From+FVector(0,0,-3000),To);Mate->GetCharacterMovement()->DisableMovement();Mate->SetActorEnableCollision(false);
        Me->SetCanBeDamaged(false);Foe->SetCanBeDamaged(true);Stand(Me,From,To);Stand(Foe,Row==2?Near:To,From);Foe->GetCharacterMovement()->DisableMovement();Me->Gun->Give(Ak,Glock);Foe->Gun->Give(Scout,Glock);Foe->Gun->Put(0,Scout,FIntPoint(10,30));
        for(auto& N:Foe->Nades)N=0;Bot(Foe)->NewRound(S->Attack==Foe->Team,0,0,1,3);Bot(Foe)->SetActorTickEnabled(true);Before=Foe->Gun->ShotsFired();Began=Shot=Now;Next(0);return;}
    if(Step==13){
        Me->Health=100;
        if(Foe->Gun->ShotsFired()==Before){if(Row==1&&Now-Began<.9)Foe->Gun->Halt();if(Now-Shot<18){
                // It can't walk off, and looks this way for most of a second, long enough to notice somebody. Then its aim is its own.
                // If it still looked away, the same again, and the time starts anew.
                const FRotator Way(0,(From-(Row==2?Near:To)).Rotation().Yaw,0);const bool Away=FMath::Abs(FMath::FindDeltaAngleDegrees(Foe->GetControlRotation().Yaw,Way.Yaw))>50;
                if(Now-Began>1.2&&Away&&!Foe->Gun->IsScoped())Began=Now;
                if(Now-Began<.8&&Away)Foe->Controller->SetControlRotation(Way);
                return;}
            UE_LOG(LogTemp,Display,TEXT("OPERATOR_WEAPONS silent row=%d apart=%.0f hand=%d rounds=%d turned=%.1f speed=%.0f sees=%d scoped=%d"),Row,FVector::Dist(Foe->GetActorLocation(),Me->GetActorLocation()),Foe->Gun->InHand(),Foe->Gun->AmmoIn(0).X,
                FMath::FindDeltaAngleDegrees(Foe->GetControlRotation().Yaw,(Me->GetActorLocation()-Foe->GetActorLocation()).Rotation().Yaw),Foe->GetVelocity().Size2D(),!GetWorld()->LineTraceTestByObjectType(Foe->Eye(),Me->Eye(),FCollisionObjectQueryParams(ECC_WorldStatic)),Foe->Gun->IsScoped());
            Check(FString::Printf(TEXT("a computer player with a Scout shoots within 18 s, case %d"),Row),false);}
        else{
            const auto* W=Foe->Gun->Weapon();const float Cone=Foe->Gun->TraceSpread();const bool Hip=Cone>=W->SpreadHip;
            const TCHAR* Names[]={TEXT("at a distance"),TEXT("at a distance, after losing the scope"),TEXT("at four metres")};
            if(Row<2)Check(FString::Printf(TEXT("first Scout shot %s: scope up and settled (cone %.2f, %.2f s after seeing somebody was possible)"),Names[Row],Cone,Now-Began),!Hip);
            else Check(FString::Printf(TEXT("first Scout shot %s comes without waiting for the scope (%.2f s, cone %.2f)"),Names[Row],Now-Began,Cone),Now-Began<3.5);
        }
        Bot(Foe)->SetActorTickEnabled(false);Foe->GetCharacterMovement()->SetMovementMode(MOVE_Walking);if(++Row<3){Step=12;At=Now+.2;return;}Row=0;Next(.2);return;
    }
    // --- A main gun with nothing left. Nobody is in sight. ---
    if(Step==14){
        Stand(Me,From+FVector(0,0,-3000),To);Me->GetCharacterMovement()->DisableMovement();Stand(Foe,To,From);
        Foe->Gun->Give(Ak,Glock);Foe->Gun->Put(0,Ak,Row==2?FIntPoint(0,30):FIntPoint::ZeroValue);if(Row!=1)Foe->Gun->Swap(1);
        Bot(Foe)->NewRound(S->Attack==Foe->Team,0,0,1,3);Bot(Foe)->SetActorTickEnabled(true);Began=Now;Wrong=false;Next(0);return;}
    if(Step==15){
        if(Row==0)Wrong|=Foe->Gun->InHand()==0;
        if(Now-Began<2.5)return;
        const int32 Hand=Foe->Gun->InHand();
        if(Row==0)Check(TEXT("a computer player keeps the pistol when the main gun has no rounds at all"),!Wrong&&Hand==1);
        if(Row==1)Check(TEXT("and takes it out when left holding that gun"),Hand==1);
        if(Row==2)Check(TEXT("a main gun with rounds to load is still taken back"),Hand==0);
        Bot(Foe)->SetActorTickEnabled(false);if(++Row<3){Step=14;return;}Step=99;return;
    }
#endif
}
