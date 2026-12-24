#include "OperatorRange.h"
#include "OperatorAudio.h"
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorWeaponData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

AOperatorRange::AOperatorRange(){
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AOperatorCharacter::StaticClass();
    PlayerControllerClass=AOperatorController::StaticClass();
    HUDClass=AOperatorHUD::StaticClass();
}
void AOperatorRange::StartPlay(){
    Super::StartPlay();
    TArray<ATargetPoint*> Points;
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("Dummy")))Points.Add(*It);
    // The last tag is the order, so check scripts always meet the same dummy.
    Points.Sort([](const ATargetPoint& A,const ATargetPoint& B){return A.Tags.Last().ToString()<B.Tags.Last().ToString();});
    for(const auto* Point:Points){
        FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        FDummy D;D.Home=Point->GetActorTransform();
        D.Body=GetWorld()->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),D.Home,P);
        D.Strafe=Point->ActorHasTag(TEXT("Strafe"))?1:0;
        D.bCrouch=Point->ActorHasTag(TEXT("Crouch"));D.bShooter=Point->ActorHasTag(TEXT("Shooter"));
        Dummies.Add(D);
    }
    UE_LOG(LogTemp,Display,TEXT("OPERATOR range dummies=%d"),Dummies.Num());
}
void AOperatorRange::ResetAll(){
    for(auto& D:Dummies)if(auto* B=D.Body.Get()){B->Revive(D.Home);D.DownAt=-1;}
}
void AOperatorRange::Tick(float Dt){
    Super::Tick(Dt);
    const float Now=GetWorld()->GetTimeSeconds();
    const APawn* Player=nullptr;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* PC=It->Get();auto* C=PC?Cast<AOperatorCharacter>(PC->GetPawn()):nullptr;if(!C)continue;
        if(!Player)Player=C;
        if(C->IsAlive()){Down.Remove(PC);continue;}
        float& Since=Down.FindOrAdd(PC,Now);
        if(Now-Since>2.5f){AActor* Start=FindPlayerStart(PC);C->Revive(Start?Start->GetActorTransform():C->GetActorTransform());Down.Remove(PC);}
    }
    for(auto& D:Dummies){
        auto* B=D.Body.Get();if(!B)continue;
        if(!B->IsAlive()){
            if(D.DownAt<0)D.DownAt=Now;
            if(Now-D.DownAt>3){B->Revive(D.Home);D.DownAt=-1;}
            continue;
        }
        if(D.bCrouch!=B->bIsCrouched){if(D.bCrouch)B->Crouch();else B->UnCrouch();}
        if(D.Strafe!=0){
            const float Along=FVector::DotProduct(B->GetActorLocation()-D.Home.GetLocation(),B->GetActorRightVector());
            if(FMath::Abs(Along)>260&&Along*D.Strafe>0)D.Strafe=-D.Strafe;
            B->AddMovementInput(B->GetActorRightVector(),D.Strafe);
        }
        if(D.bShooter&&bShooterActive&&Player&&Now>=D.NextShot){
            // Deliberate near misses, for judging direction, distance and crack.
            const FVector Side=B->GetActorRightVector()*(D.Burst%2?95:-95)+FVector(0,0,FMath::FRandRange(-20.f,45.f));
            B->Gun->FireAt(Player->GetPawnViewLocation()+Side,true);
            D.NextShot=Now+(++D.Burst%5?.1f:1.4f);
        }
    }
}

void AOperatorController::SetupInputComponent(){
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("PracticeDamage"),IE_Pressed,this,&AOperatorController::ToggleShooter);
    InputComponent->BindAction(TEXT("PracticeReset"),IE_Pressed,this,&AOperatorController::ResetRange);
    InputComponent->BindAction(TEXT("PracticeRunway"),IE_Pressed,this,&AOperatorController::ToggleHelp);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Pressed,this,&AOperatorController::WatchNext);
}
void AOperatorController::ToggleShooter(){if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>())R->bShooterActive=!R->bShooterActive;}
void AOperatorController::ResetRange(){
    if(auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>()){R->ResetAll();if(auto* C=Cast<AOperatorCharacter>(GetPawn());C&&C->IsAlive())C->Gun->Refill();}
}
void AOperatorController::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    if(IsLocalController()&&GetWorld()->GetGameState<AOperatorState>())Watch();
#if !UE_BUILD_SHIPPING
    if(IsLocalController()){RunCheck(Dt);Tour();}
#endif
}

void AOperatorHUD::DrawHUD(){
    auto* PC=Cast<AOperatorController>(PlayerOwner);
    if(PC&&PC->bSettingsOpen){Super::DrawHUD();return;}
    AHUD::DrawHUD();
    // While spectating, the readouts belong to whoever is being watched.
    const auto* C=PC?Cast<AOperatorCharacter>(PC->GetViewTarget()):nullptr;
    if(PC&&!C)C=Cast<AOperatorCharacter>(PC->GetPawn());
    if(!Canvas)return;
    const float W=Canvas->ClipX,H=Canvas->ClipY,S=H/1080.f,X=W/2,Y=H/2,Now=GetWorld()->GetTimeSeconds();
    const FLinearColor Ink(.95f,.97f,.97f),Dim(.75f,.8f,.82f,.85f),Shade(0,0,0,.55f);
    auto Text=[&](const FString& V,float TX,float TY,float Size,FLinearColor Color,float Align){
        UFont* Font=Size>1.3f?GEngine->GetLargeFont():GEngine->GetMediumFont();const float K=Size*S*(Size>1.3f?.8f:1);
        float TW,TH;GetTextSize(V,TW,TH,Font,K);
        DrawText(V,Shade,TX-TW*Align+1.5f*S,TY+1.5f*S,Font,K);DrawText(V,Color,TX-TW*Align,TY,Font,K);
    };
    if(const auto* GS=GetWorld()->GetGameState<AOperatorState>())DrawMatch(PC,GS,[&](const FString& V,float TX,float TY,float Size,FLinearColor Color,float Align){Text(V,TX,TY,Size*1.3f,Color,Align);});
    if(!C)return;
    if(C->IsAlive()){
        // The gap is the real spread cone, projected at the current field of view.
        const float Cone=FMath::Tan(FMath::DegreesToRadians(C->Gun->SpreadNow()))/FMath::Tan(FMath::DegreesToRadians(PC->Fov*.5f))*W*.5f;
        const float Gap=PC->bDynamicCrosshair?PC->CrosshairGap*S*.6f+Cone:PC->CrosshairGap*S,Len=PC->CrosshairSize*S;
        const float T=FMath::Max(1.f,FMath::RoundToFloat(2*S));
        auto Bar=[&](float BX,float BY,float BW,float BH){DrawRect(Shade,BX-1,BY-1,BW+2,BH+2);DrawRect(Ink,BX,BY,BW,BH);};
        Bar(X-Gap-Len,Y-T/2,Len,T);Bar(X+Gap,Y-T/2,Len,T);Bar(X-T/2,Y-Gap-Len,T,Len);Bar(X-T/2,Y+Gap,T,Len);
    }
    if(const float Age=Now-C->HitAt;Age<.22f){
        FLinearColor M=C->bHitKill?FLinearColor(1,.25f,.18f):C->bHitHead?FLinearColor(1,.8f,.3f):Ink;M.A=1-Age/.22f;
        const float In=(9+Age*22)*S,Out=In+9*S;
        for(int32 I=0;I<4;++I){const float A=I&1?1:-1,B=I&2?1:-1;DrawLine(X+A*In,Y+B*In,X+A*Out,Y+B*Out,M,2.4f*S);}
    }
    if(const float Age=Now-C->HurtAt;Age<.45f)DrawRect(FLinearColor(.5f,.02f,.01f,.24f*(1-Age/.45f)),0,0,W,H);
    if(const float Age=Now-C->HurtAt;Age<1.6f&&C->IsAlive()){   // Points at whoever fired.
        const float Yaw=FMath::DegreesToRadians(FRotator::NormalizeAxis((-C->HurtFrom).Rotation().Yaw-PC->GetControlRotation().Yaw));
        const FLinearColor Red(1,.2f,.12f,FMath::Min(1.f,(1.6f-Age)*1.4f));
        for(int32 I=-6;I<6;++I){const float A=Yaw+I*.045f,B=A+.05f,Ring=150*S;DrawLine(X+FMath::Sin(A)*Ring,Y-FMath::Cos(A)*Ring,X+FMath::Sin(B)*Ring,Y-FMath::Cos(B)*Ring,Red,5*S);}
    }
    const auto* G=C->Gun->Weapon();
    Text(FString::Printf(TEXT("%d"),FMath::CeilToInt(C->Health)),60*S,H-92*S,2.6f,C->Health<35?FLinearColor(1,.35f,.28f):Ink,0);
    if(G){
        const int32 Rounds=C->Gun->Loaded();
        Text(FString::Printf(TEXT("%d"),Rounds),W-130*S,H-92*S,2.6f,Rounds<=G->Magazine/5?FLinearColor(1,.6f,.3f):Ink,1);
        Text(FString::Printf(TEXT("/ %d"),C->Gun->Spare()),W-118*S,H-72*S,1.2f,Dim,0);
        Text(C->Gun->IsReloading()?TEXT("Reloading"):G->DisplayName.ToString(),W-60*S,H-120*S,1.1f,Dim,1);
    }
    if(!GetWorld()->GetGameState<AOperatorState>())Text(FString::Printf(TEXT("%.1f m/s"),C->GetVelocity().Size2D()/100),X,H-60*S,1.1f,Dim,.5f);
    if(!PC->bHelp||GetWorld()->GetGameState<AOperatorState>())return;
    const TCHAR* Lines[]={TEXT("WASD move   Space or wheel jump   Shift walk   Ctrl crouch"),TEXT("1 rifle   2 pistol   Q last   R reload"),TEXT("F8 incoming fire   T reset   F10 settings   F5 hide help")};
    for(int32 I=0;I<3;++I)Text(Lines[I],60*S,(48+I*28)*S,1.05f,Dim,0);
}
