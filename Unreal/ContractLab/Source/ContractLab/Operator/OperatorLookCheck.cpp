#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorContracts.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRange.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/** Can you see people, and can you tell where a shot came from? Also: is anything handed out for free? */
void AOperatorController::LookTour(){
#if !UE_BUILD_SHIPPING
    static const bool Wanted=FParse::Value(FCommandLine::Get(),TEXT("OperatorLook="),CheckFolder);if(!Wanted)return;
    struct FScene{FVector Eye,Feet;FRotator Look;int32 Far;};
    static TArray<FScene> Scenes;static int32 Step=0,Good=0,Bad=0,Shown=0;static float At=0;
    static TWeakObjectPtr<AOperatorCharacter> Pair[2];static TWeakObjectPtr<ACameraActor> Cam;static FVector From;
    auto* GS=GetWorld()->GetGameState<AOperatorState>();auto* M=GetWorld()->GetAuthGameMode<AOperatorMatch>();auto* PS=GetPlayerState<AOperatorPlayer>();auto* Me=Cast<AOperatorCharacter>(GetPawn());
    const float Now=GetWorld()->GetTimeSeconds();if(!GS||!M||!PS||!Me||Now<At)return;
    Me->DisableInput(this);
    auto Check=[&](const FString& Name,bool Ok){(Ok?Good:Bad)++;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name);};
    auto Go=[&](float Wait){++Step;At=Now+Wait;};
    auto Put=[&](AOperatorCharacter* C,const FVector& Feet,float Yaw){C->TeleportTo(Feet+FVector(0,0,95),FRotator(0,Yaw,0),false,true);if(C->Controller)C->Controller->SetControlRotation(FRotator(0,Yaw,0));C->SetActorRotation(FRotator(0,Yaw,0));C->GetCharacterMovement()->StopMovementImmediately();};
    auto Hurt=[&](float Amount,float FromYaw){   // From a bearing, seen from where I look.
        Me->SetCanBeDamaged(true);FHitResult Hit;Hit.BoneName=TEXT("spine_03");const FVector Way=-FRotator(0,GetControlRotation().Yaw+FromYaw,0).Vector();
        Me->TakeDamage(Amount,FPointDamageEvent(Amount,Hit,Way,nullptr),Pair[1]->GetController(),Pair[1].Get());Me->SetCanBeDamaged(false);};
    switch(Step){
    case 0:if(IsPlanning())Shoot(TEXT("00-voting"));if(!IsPlanning())break;Go(.3f);break;
    case 1:{if(GS->Phase!=EOperatorPhase::Live)break;GS->EndsAt+=300;
        Check(TEXT("bought nothing, carry nothing"),PS->Own[0]==OperatorArmory::None&&!Me->Armor&&!Me->bHelmet&&!Me->bKit&&!Me->bQuick&&!Me->Nades[0]&&!Me->Nades[1]&&!Me->Nades[2]&&!Me->Nades[3]);
        Check(TEXT("no sentry gun"),!M->TheSentry());
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
            It->SetCanBeDamaged(false);if(*It==Me)continue;if(It->Controller)It->Controller->SetActorTickEnabled(false);It->GetCharacterMovement()->StopMovementImmediately();It->SetUsing(false);
            const int32 T=It->Team==PS->Team?0:1;if(!Pair[T].IsValid()){Pair[T]=*It;It->Gun->Give(OperatorArmory::Ak,OperatorArmory::Glock);}
        }
        Me->SetActorHiddenInGame(true);
        // From where bots stand and fight: at each distance the four views with a wall closest behind the two, no two from one spot.
        TArray<FVector> Eyes;for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("Post")))Eyes.Add(M->Grid.Snap(It->GetActorLocation()));
        Eyes.Sort([](const FVector& A,const FVector& B){return A.X!=B.X?A.X<B.X:A.Y<B.Y;});
        for(const int32 Far:{900,1800,2800}){
            struct FTry{FScene Scene;float Gap;};TArray<FTry> Tries;
            for(const FVector& O:Eyes){
                FScene Best;float Least=700;const FVector Eye=O+FVector(0,0,165);
                for(int32 K=0;K<48;++K){
                    const FVector Way=FRotator(0,K*7.5f,0).Vector(),Side(-Way.Y,Way.X,0),Feet=O+Way*Far;
                    if(!M->Grid.Free(Feet+Side*105)||!M->Grid.Free(Feet-Side*105))continue;
                    const FVector Ground=M->Grid.Snap(Feet);if(FVector::Dist2D(Ground,Feet)>60)continue;
                    bool Open=true;FHitResult H;const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
                    for(const float E:{-105.f,105.f})for(const float Z:{25.f,150.f})Open&=!GetWorld()->LineTraceTestByObjectType(Eye,Ground+Side*E+FVector(0,0,Z),Walls);
                    if(!Open||!GetWorld()->LineTraceSingleByObjectType(H,Ground+FVector(0,0,120),Ground+Way*700+FVector(0,0,120),Walls)||H.Distance>=Least)continue;
                    Least=H.Distance;Best={Eye,Ground,(Ground+FVector(0,0,95)-Eye).Rotation(),Far};
                }
                if(Least<700)Tries.Add({Best,Least});
            }
            Tries.StableSort([](const FTry& A,const FTry& B){return A.Gap<B.Gap;});int32 Taken=0;
            for(const auto& X:Tries){if(Taken>3)break;if(Scenes.ContainsByPredicate([&](const FScene& Y){return FVector::Dist(Y.Feet,X.Scene.Feet)<500;}))continue;Scenes.Add(X.Scene);++Taken;}
        }
        Check(FString::Printf(TEXT("%d places to look at"),Scenes.Num()),Scenes.Num()>=8&&Pair[0].IsValid()&&Pair[1].IsValid());
        Cam=GetWorld()->SpawnActor<ACameraActor>();Cam->GetCameraComponent()->SetConstraintAspectRatio(false);TourStep=1;SetViewTarget(Cam.Get());if(GetHUD())GetHUD()->bShowHUD=false;Go(.2f);break;}
    case 2:{if(!Scenes.IsValidIndex(Shown)){Step=5;break;}
        const auto& S=Scenes[Shown];const FVector Side=FRotationMatrix(FRotator(0,S.Look.Yaw,0)).GetUnitAxis(EAxis::Y);
        Cam->SetActorLocationAndRotation(S.Eye,S.Look);Cam->GetCameraComponent()->SetFieldOfView(S.Far>2000?45:S.Far>1000?60:90);
        for(int32 T=0;T<2;++T)Put(Pair[T].Get(),S.Feet+Side*(T?105.f:-105.f),S.Look.Yaw+180);Go(.6f);break;}
    case 3:{const auto& S=Scenes[Shown];const FString Name=FString::Printf(TEXT("%d-look-%dm"),10+Shown,S.Far/100);
        for(int32 T=0;T<2;++T){
            FVector2D Top,Low;const FVector Mid=Pair[T]->GetActorLocation();
            if(ProjectWorldLocationToScreen(Mid+FVector(0,0,84),Top)&&ProjectWorldLocationToScreen(Mid-FVector(0,0,90),Low))UE_LOG(LogTemp,Display,TEXT("OPERATOR_LOOK %s team=%d x=%.0f top=%.0f low=%.0f"),*Name,Pair[T]->Team,(Top.X+Low.X)/2,Top.Y,Low.Y);
        }
        Shoot(*Name);Go(.25f);break;}
    case 4:++Shown;Step=2;break;
    case 5:{SetViewTarget(Me);Me->SetActorHiddenInGame(false);if(GetHUD())GetHUD()->bShowHUD=true;
        const auto& S=Scenes[FMath::Min(1,Scenes.Num()-1)];From=S.Feet;Put(Me,M->Grid.Snap(S.Eye),S.Look.Yaw);SetControlRotation(FRotator(0,S.Look.Yaw,0));Put(Pair[1].Get(),S.Feet,S.Look.Yaw+180);Go(.8f);break;}
    case 6:Hurt(8,90);Go(.1f);break;
    case 7:Shoot(TEXT("30-hit-from-the-right"));Check(TEXT("one shooter, one mark"),Me->Hurts.Num()==1);Go(.2f);break;
    case 8:Hurt(8,92);Hurt(8,180);Go(.1f);break;
    case 9:Shoot(TEXT("31-hit-from-the-right-and-behind"));Check(TEXT("two shooters, two marks"),Me->Hurts.Num()==2);Go(.2f);break;
    case 10:SetControlRotation(GetControlRotation()+FRotator(0,90,0));Go(.12f);break;
    case 11:Shoot(TEXT("32-after-turning-right"));Go(.3f);break;
    case 12:{SetControlRotation(FRotator(0,Scenes[FMath::Min(1,Scenes.Num()-1)].Look.Yaw,0));Go(2.4f);break;}
    case 13:{FVector2D Kick;Pair[1]->Gun->BotShoot((Me->Eye()+FVector(0,0,45)-Pair[1]->Eye()).GetSafeNormal(),Kick);Go(.025f);break;}
    case 14:Shoot(TEXT("33-shot-at"));Go(1.f);break;
    case 15:Hurt(500,180);Go(1.4f);break;
    case 16:{Check(TEXT("down"),!Me->IsAlive());
        const float Off=FMath::Abs(FRotator::NormalizeAxis(PlayerCameraManager->GetCameraRotation().Yaw-GetControlRotation().Yaw-180));
        Check(FString::Printf(TEXT("the view from above turns to the shooter, %.0f degrees off"),Off),Off<15);Shoot(TEXT("34-killed-from-behind"));Go(.5f);break;}
    case 17:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Good,Bad);ConsoleCommand(TEXT("quit"));Go(99);break;
    }
#endif
}
