#include "OperatorLiftLab.h"
#include "OperatorCharacter.h"
#include "OperatorLift.h"
#include "OperatorMatch.h"
#include "OperatorPen.h"
#include "OperatorContracts.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace OperatorLift;
namespace {constexpr double Shut=4,Long=12;}   // Seconds locked, then seconds of extraction, over and over.

bool UOperatorLiftLab::ShouldCreateSubsystem(UObject* Outer) const{
#if UE_BUILD_SHIPPING
    return false;
#else
    const auto* W=Cast<UWorld>(Outer);FString Shots;
    return W&&W->IsGameWorld()&&!IsRunningDedicatedServer()&&(FParse::Param(FCommandLine::Get(),TEXT("OperatorLifts"))||FParse::Value(FCommandLine::Get(),TEXT("OperatorLiftShots="),Shots))&&Super::ShouldCreateSubsystem(Outer);
#endif
}
void UOperatorLiftLab::OnWorldBeginPlay(UWorld& World){
    Super::OnWorldBeginPlay(World);if(!World.GetMapName().Contains(TEXT("Operator_Customs")))return;
    FParse::Value(FCommandLine::Get(),TEXT("OperatorLiftShots="),Folder);
    FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;int32 I=0;
    for(const auto& Place:AOperatorLift::Customs())if(auto* L=World.SpawnActor<AOperatorLift>(P)){L->Build(I++,Place);Lifts.Add(L);}
    Drawing=AHUD::OnHUDPostRender.AddUObject(this,&UOperatorLiftLab::Draw);
    OpensAt=World.GetTimeSeconds()+Shut;Deadline=OpensAt+Long;NextAt=World.GetTimeSeconds()+3;
}
void UOperatorLiftLab::Deinitialize(){AHUD::OnHUDPostRender.Remove(Drawing);Super::Deinitialize();}
void UOperatorLiftLab::Call(AOperatorLift* L){
    const double Now=L->Clock();auto C=L->GetCue();const EState S=L->State();
    if(S!=EState::Ready){if(S==EState::Locked)L->Refuse();return;}
    ++C.Cycle;C.CalledAt=Now;C.SealsAt=Now+Window;L->SetCue(C);
}
void UOperatorLiftLab::Tick(float Dt){
    Super::Tick(Dt);if(Lifts.Num()!=3)return;
    if(!Folder.IsEmpty()){Tour();return;}
    const double Now=Lifts[0]->Clock();
    if(Now>=Deadline+1.5){OpensAt=Now+Shut;Deadline=OpensAt+Long;}
    auto* PC=UGameplayStatics::GetPlayerController(this,0);const APawn* Me=PC?PC->GetPawn():nullptr;
    for(auto& L:Lifts){
        auto C=L->GetCue();C.bArmed=Now>=OpensAt;C.Deadline=Deadline;L->SetCue(C);
        if(C.SealsAt>0&&Now>=C.SealsAt&&LastCycle[L->Id]!=C.Cycle){   // Only to say so on screen. Nobody is moved.
            LastCycle[L->Id]=C.Cycle;
            if(Me&&L->Holds(Me->GetActorLocation())){LeftAt=Now;Aboard=0;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)Aboard+=It->IsAlive()&&L->Holds(It->GetActorLocation());}
        }
        if(Me&&L->Holds(Me->GetActorLocation())&&PC->WasInputKeyJustPressed(EKeys::E))Call(L);
    }
}
void UOperatorLiftLab::Draw(AHUD* Hud,UCanvas* Canvas){
    if(!Folder.IsEmpty()&&Stage!=7)return;
    if(!Canvas||!Hud||Hud->GetWorld()!=GetWorld()||Lifts.Num()!=3)return;
    const auto* PC=Hud->GetOwningPlayerController();const APawn* Me=PC?PC->GetPawn():nullptr;if(!Me)return;
    FOperatorPen Pen(Canvas);const double Now=Lifts[0]->Clock();const float X=Pen.W/2;
    Pen.Text(Now<OpensAt?FString::Printf(TEXT("LIFT TEST   opens in %.0f"),FMath::CeilToDouble(OpensAt-Now)):FString::Printf(TEXT("LIFT TEST   %.1f"),FMath::Max(0.,Deadline-Now)),X,112,26,Pen.Soft(),.5f);
    for(const auto& L:Lifts){
        if(!L->Holds(Me->GetActorLocation()))continue;
        const EState S=L->State();const auto& C=L->GetCue();FString Head,Line;FLinearColor Tone=Pen.Ink();
        switch(S){
        case EState::Locked:Head=C.bArmed?TEXT("TOO LATE TO CALL"):TEXT("LIFT LOCKED");Line=C.bArmed?TEXT("A trip needs 2 seconds"):TEXT("Opens when the job is decided");Tone=Pen.Warn();break;
        case EState::Ready:Head=TEXT("E   CALL LIFT");Line=C.Deadline>0?FString::Printf(TEXT("Last call in %.1f"),FMath::Max(0.,C.Deadline-Window-Now)):FString();break;
        case EState::Opening:case EState::Boarding:Head=FString::Printf(TEXT("DEPARTS IN %.1f"),C.SealsAt-Now);Line=TEXT("Stay inside the border");Tone=FLinearColor(.45f,1,.55f);break;
        case EState::Closing:Head=FString::Printf(TEXT("DOORS CLOSING %.1f"),C.SealsAt-Now);Line=TEXT("Stay inside the border");Tone=Pen.Alert();break;
        case EState::Sealed:Head=Now-LeftAt<Hold+.1?TEXT("YOU MADE IT"):TEXT("LIFT GONE");Line=Now-LeftAt<Hold+.1?FString::Printf(TEXT("%d aboard"),Aboard):TEXT("Wait for the doors");break;
        default:Head=TEXT("LIFT RETURNING");break;}
        Pen.Box(X-190,716,380,Line.IsEmpty()?50:82,Pen.Plate(.7f));Pen.Text(Head,X,722,40,Tone,.5f);Pen.Text(Line,X,762,26,Pen.Soft(),.5f,false);
        if(S==EState::Opening||S==EState::Boarding||S==EState::Closing){const float K=Left(C,Now);Pen.Box(X-190*K,800,380*K,6,Tone);}
    }
}
void UOperatorLiftLab::Expect(bool bOk,const FString& What){
    (bOk?Pass:Fail)++;
    if(bOk)UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK pass %s"),*What)
    else UE_LOG(LogTemp,Error,TEXT("OPERATOR_CHECK FAIL %s"),*What);
}
/** Level ground, room for a standing body all over the pad, and nothing of the lift that could push, block or be walked on. */
void UOperatorLiftLab::CheckPads(){
    UWorld* W=GetWorld();const FCollisionObjectQueryParams Solid(ECC_WorldStatic);FCollisionQueryParams Q;const FCollisionShape Body=FCollisionShape::MakeCapsule(34,88);
    for(const auto& L:Lifts){
        const FTransform T=L->GetActorTransform();const FString N=L->Place.Name;int32 Ghosts=0,Parts=0,Level=0,Room=0,Way=0;
        TInlineComponentArray<UPrimitiveComponent*> C(L);for(auto* P:C){++Parts;Ghosts+=P->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&!P->GetGenerateOverlapEvents()&&!P->CanEverAffectNavigation();}
        for(int32 I=0;I<25;++I){
            const FVector At=T.TransformPosition(FVector((I%5-2)*57,(I/5-2)*57,0));FHitResult H;
            Level+=W->LineTraceSingleByObjectType(H,At+FVector(0,0,150),At-FVector(0,0,50),Solid,Q)&&FMath::Abs(H.ImpactPoint.Z)<4&&H.ImpactNormal.Z>.99f;
            TArray<FOverlapResult> O;const bool bHit=W->OverlapMultiByObjectType(O,At+FVector(0,0,94),FQuat::Identity,Solid,Body,Q);Room+=!bHit;
            if(bHit)UE_LOG(LogTemp,Display,TEXT("OPERATOR lift %s blocked at %s by %s"),*N,*At.ToCompactString(),*GetNameSafe(O[0].GetActor()));
        }
        for(int32 I=-2;I<=2;++I){FHitResult H;const FVector A=T.TransformPosition(FVector(330,I*57,94)),B=T.TransformPosition(FVector(0,I*57,94));Way+=!W->SweepSingleByObjectType(H,A,B,FQuat::Identity,Solid,Body,Q);}
        Expect(Ghosts==Parts&&Parts>10,FString::Printf(TEXT("%s: none of its %d parts collide (%d)"),*N,Parts,Ghosts));
        Expect(Level==25,FString::Printf(TEXT("%s: level ground at %d of 25 points"),*N,Level));
        Expect(Room==25,FString::Printf(TEXT("%s: a standing body fits at %d of 25 points"),*N,Room));
        Expect(Way==5,FString::Printf(TEXT("%s: %d of 5 ways in from the front are clear"),*N,Way));
        float Clear[2]={0,0};for(int32 I=0;I<2;++I){FHitResult H;const FVector A=T.TransformPosition(FVector(0,0,94)),B=T.TransformPosition(FVector(0,I?600:-600,94));Clear[I]=W->SweepSingleByObjectType(H,A,B,FQuat::Identity,Solid,Body,Q)?H.Distance:600;}
        UE_LOG(LogTemp,Display,TEXT("OPERATOR lift %s at %s yaw %.0f, a body can go %.0f cm to its left and %.0f to its right"),*N,*T.GetLocation().ToCompactString(),L->Place.Yaw,Clear[0],Clear[1]);
    }
}
/** Every site layout in turn: does any reach a pad, and from how much ground can one person watch two lifts at once? */
void UOperatorLiftLab::CheckLayouts(){
    UWorld* W=GetWorld();auto* GS=W->GetGameState<AOperatorState>();if(!GS)return;
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);const FCollisionShape Body=FCollisionShape::MakeCapsule(34,88);constexpr float Grid=150;
    for(int32 N=0;N<OperatorContracts::Layouts().Num();++N){
        GS->SetLayout(N,N);const FString Name(OperatorContracts::Layouts()[N].Name);int32 Room=0;
        for(const auto& L:Lifts)for(int32 I=0;I<25;++I)Room+=!W->OverlapAnyTestByObjectType(L->GetActorTransform().TransformPosition(FVector((I%5-2)*57,(I/5-2)*57,94)),FQuat::Identity,Solid,Body);
        int32 Two[3]={0,0,0},Ground=0;FBox Where[3]={FBox(ForceInit),FBox(ForceInit),FBox(ForceInit)};
        for(float X=-4800;X<4800;X+=Grid)for(float Y=-3800;Y<3800;Y+=Grid){
            const FVector At(X,Y,0);FHitResult H;
            if(!W->LineTraceSingleByObjectType(H,At+FVector(0,0,180),At-FVector(0,0,30),Solid)||FMath::Abs(H.ImpactPoint.Z)>6||W->OverlapAnyTestByObjectType(At+FVector(0,0,94),FQuat::Identity,Solid,Body))continue;
            ++Ground;bool See[3];for(int32 I=0;I<3;++I)See[I]=!W->LineTraceTestByObjectType(At+FVector(0,0,164),Lifts[I]->GetActorLocation()+FVector(0,0,120),Solid);
            for(int32 I=0;I<3;++I)if(See[I]&&See[(I+1)%3]){++Two[I];Where[I]+=At;}
        }
        Expect(Room==75,FString::Printf(TEXT("layout %s: room at %d of 75 points on the pads"),*Name,Room));
        const float M2=Grid*Grid/1e4f;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR lift sight %s, of %.0f m2 open ground: west and mid %.0f m2 within %s to %s, mid and east %.0f m2, west and east %.0f m2"),*Name,Ground*M2,Two[0]*M2,*Where[0].Min.ToCompactString(),*Where[0].Max.ToCompactString(),Two[1]*M2,Two[2]*M2);
    }
}
void UOperatorLiftLab::Tour(){
#if !UE_BUILD_SHIPPING
    // Lift, seconds since the call (-1 ready, -2 locked), people aboard, camera and target in the lift's own space.
    struct FView{const TCHAR* Name;int32 Lift;float T;int32 People;FVector From,To;};
    static const FVector Chest(0,0,165),Front(640,-250,164),Low(620,330,164);
    static const FView Views[]={
        {TEXT("01-mid-locked"),1,-2,0,Front,Chest},{TEXT("02-mid-ready"),1,-1,0,Front,Chest},{TEXT("03-mid-opening"),1,.2f,0,Front,Chest},{TEXT("04-mid-boarding"),1,.95f,3,Front,Chest},
        {TEXT("05-mid-closing"),1,1.72f,3,Front,Chest},{TEXT("06-mid-sealed"),1,2.5f,0,Front,FVector(0,0,230)},{TEXT("07-mid-departure-far"),1,2.45f,0,FVector(1900,760,164),FVector(0,0,420)},
        {TEXT("08-west-ready"),0,-1,0,Front,Chest},{TEXT("09-west-boarding"),0,.95f,2,Low,Chest},{TEXT("10-west-closing"),0,1.72f,2,Front,Chest},
        {TEXT("11-east-ready"),2,-1,0,FVector(620,-120,164),FVector(0,0,215)},{TEXT("12-east-boarding"),2,.95f,4,Low,Chest},{TEXT("13-east-sealed"),2,2.4f,0,Front,FVector(0,0,230)},
        {TEXT("14-east-from-spawn"),2,-1,0,FVector(845,-75,164),FVector(-200,0,250)},{TEXT("15-panel"),1,-1,0,FVector(262,-108,140),FVector(150,-140,118)},
        {TEXT("16-inside-boarding"),1,.95f,3,FVector(95,-20,164),FVector(-200,10,165)},{TEXT("17-inside-closing"),1,1.72f,0,FVector(-95,0,164),FVector(150,0,150)},
        {TEXT("18-mid-in-the-square"),1,.95f,2,FVector(2060,900,164),FVector(0,100,200)},{TEXT("19-west-in-the-street"),0,.95f,2,FVector(1500,-330,164),FVector(0,0,200)}};
    UWorld* W=GetWorld();auto* PC=UGameplayStatics::GetPlayerController(this,0);const double Now=Lifts[0]->Clock();
    auto* Me=PC?Cast<AOperatorCharacter>(PC->GetPawn()):nullptr;if(Camera&&PC&&Stage>=10)PC->SetViewTarget(Camera);   // The match gives the view back to the player every frame.
    if(!Me||Now<NextAt)return;
    auto Crew=[&]{TArray<AOperatorCharacter*> R;for(TActorIterator<AOperatorCharacter> It(W);It;++It)if(*It!=Me&&It->IsAlive())R.Add(*It);return R;};
    auto Put=[&](AActor* A,const FVector& At,float Yaw){A->SetActorLocationAndRotation(At,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);};
    auto Cue=[&](int32 I,float T,double At){for(auto& L:Lifts){FCue C;C.Cycle=L->GetCue().Cycle+1;C.bArmed=T>-2;if(L->Id==I&&T>=0){C.CalledAt=At-T;C.SealsAt=C.CalledAt+Window;}L->SetCue(C);}};
    auto Snap=[&](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder,FString(Name)+TEXT(".png")),Stage==7,false);};
    if(Step<0){   // Ride one whole cycle first: nobody may be pushed, hurt or moved.
        if(Stage==0){CheckPads();Held=Lifts[1]->GetActorLocation()+FVector(0,0,Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+4);Put(Me,Held,180);Stage=1;NextAt=Now+.5;return;}
        if(Stage==1){Held=Me->GetActorLocation();Cue(1,0,Now);Lifts[1]->Tick(0);Expect(Lifts[1]->State()==EState::Opening,TEXT("a call opens the doors"));Stage=2;NextAt=Now+2.85;return;}
        Stage=8;Expect(Lifts[1]->State()==EState::Sealed||Lifts[1]->State()==EState::Resetting,TEXT("sealed after two seconds"));
        Expect(FVector::Dist(Held,Me->GetActorLocation())<1&&Me->IsAlive(),FString::Printf(TEXT("a closing lift moved someone inside by %.2f cm"),FVector::Dist(Held,Me->GetActorLocation())));
        Put(Me,FVector(-4350,-1600,Held.Z),0);if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;Camera=W->SpawnActor<ACameraActor>();Camera->GetCameraComponent()->SetFieldOfView(90);Camera->GetCameraComponent()->bConstrainAspectRatio=false;
        Step=0;Stage=10;NextAt=Now+.1;return;
    }
    if(Step>=int32(UE_ARRAY_COUNT(Views))){
        // Last, the same thing through a player's own eyes, once the round is live and the planning screen has gone.
        const auto* GS=W->GetGameState<AOperatorState>();if(!GS||GS->Phase!=EOperatorPhase::Live)return;
        if(Stage!=7){Stage=7;PC->SetViewTarget(Me);if(PC->GetHUD())PC->GetHUD()->bShowHUD=true;OpensAt=Now-1;Deadline=Now+8;Put(Me,Held,180);PC->SetControlRotation(FRotator(3,180,0));Cue(1,-1,Now);
            auto* L=Lifts[1].Get();auto Late=L->GetCue();Late.bArmed=true;Late.Deadline=Now+Window-.1;L->SetCue(Late);const int32 N=Late.Cycle;Call(L);Expect(L->GetCue().Cycle==N,TEXT("a call too late for a full trip is refused"));
            Late.Deadline=Now+8;L->SetCue(Late);Call(L);Expect(L->GetCue().Cycle==N+1&&L->State()==EState::Opening,TEXT("a call in time is taken"));
            const double Seals=L->GetCue().SealsAt;Call(L);Expect(L->GetCue().Cycle==N+1&&L->GetCue().SealsAt==Seals,TEXT("a second press doesn't extend the window"));
            for(auto* C:Crew())Put(C,FVector(-4350,-250,Held.Z),0);NextAt=Now+.9;return;}
        if(LastCycle[0]==0){LastCycle[0]=1;Snap(TEXT("20-first-person"));NextAt=Now+.5;return;}
        CheckLayouts();
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),Pass,Fail);NextAt=1e12;PC->ConsoleCommand(TEXT("quit"));return;}
    const FView& V=Views[Step];const FTransform T=Lifts[V.Lift]->GetActorTransform();
    if(Stage==10){
        const FVector At=T.TransformPosition(V.From),To=T.TransformPosition(V.To);Camera->SetActorLocationAndRotation(At,(To-At).Rotation());PC->SetViewTarget(Camera);
        static const FVector Spots[]={{-60,-62,0},{-25,58,0},{62,-10,0},{55,80,0}};const auto Who=Crew();
        for(int32 I=0;I<Who.Num();++I)if(I<V.People)Put(Who[I],T.TransformPosition(Spots[I]+FVector(0,0,Held.Z)),T.Rotator().Yaw+(I%2?25:-20));else Put(Who[I],FVector(-4350+I*90,-1700,Held.Z),0);
        Cue(V.Lift,V.T,Now+.6);Stage=11;NextAt=Now+.6;return;
    }
    Snap(V.Name);++Step;Stage=10;NextAt=Now+.15;
#endif
}
