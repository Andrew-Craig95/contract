#include "ContractGame.h"
#include "Sound/SoundBase.h"
#include "ContractLobby.h"
#include "ContractBot.h"
#include "ContractCombatRules.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "ContractTarget.h"
#include "ContractDuelCheck.h"
#include "ContractCharacter.h"
#include "ContractHUD.h"
#include "ContractSite.h"
#include "ContractGrenade.h"
#include "Engine/PointLight.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Engine/Engine.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Components/InputComponent.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "UnrealClient.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

void AContractState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractState,bRifleDuel);
    DOREPLIFETIME(AContractState,bBreach);DOREPLIFETIME(AContractState,ArmedSite);DOREPLIFETIME(AContractState,Deadline);
    DOREPLIFETIME(AContractState,Phase);DOREPLIFETIME(AContractState,Seconds);
    DOREPLIFETIME(AContractState,BlueScore);DOREPLIFETIME(AContractState,OrangeScore);
    DOREPLIFETIME(AContractState,BlueAlive);DOREPLIFETIME(AContractState,OrangeAlive);DOREPLIFETIME(AContractState,Result);
    DOREPLIFETIME(AContractState,Round);DOREPLIFETIME(AContractState,AttackTeam);DOREPLIFETIME(AContractState,bTakeover);DOREPLIFETIME(AContractState,bOvertime);
    DOREPLIFETIME(AContractState,ProgressA);DOREPLIFETIME(AContractState,ProgressB);DOREPLIFETIME(AContractState,StatusA);DOREPLIFETIME(AContractState,StatusB);
    DOREPLIFETIME(AContractState,SiteA);DOREPLIFETIME(AContractState,SiteB);DOREPLIFETIME(AContractState,Notice);DOREPLIFETIME(AContractState,NoticeSeconds);
    DOREPLIFETIME(AContractState,ResultReason);DOREPLIFETIME(AContractState,BlackoutSeconds);
}
void AContractState::MulticastElimination_Implementation(const FString& Killer,const FString& Victim,int32 Crew,uint8 Weapon,bool Headshot){
    if(GetNetMode()==NM_DedicatedServer)return;
    if(Feed.Num()>=4)Feed.RemoveAt(0);
    Feed.Add(FContractFeedItem{Killer.Left(14),Victim.Left(14),Crew,Weapon,Headshot,GetWorld()->GetTimeSeconds()});
}
void AContractState::OnRep_Phase(){if(Phase==EContractPhase::Prep)Feed.Reset();UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET phase=%d"),static_cast<int32>(Phase));}
void AContractState::SetBlackout(int32 Time){BlackoutSeconds=Time;OnRep_Blackout();ForceNetUpdate();}
void AContractState::OnRep_Blackout(){
    if(GetNetMode()==NM_DedicatedServer)return;
    for(TActorIterator<APointLight> It(GetWorld());It;++It){
        auto* Light=*It;if(!Light->ActorHasTag(TEXT("ContractCircuit")))continue;
        auto* C=Light->FindComponentByClass<UPointLightComponent>();if(!C)continue;
        const TWeakObjectPtr<APointLight> Key(Light);
        if(!OriginalLights.Contains(Key))OriginalLights.Add(Key,C->Intensity);
        C->SetIntensity(OriginalLights[Key]*(BlackoutSeconds>0?.14f:1.f));
    }
}
void AContractPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractPlayerState,bLobbyReady);DOREPLIFETIME(AContractPlayerState,bRoomHost);DOREPLIFETIME(AContractPlayerState,bWantsSwap);
    DOREPLIFETIME(AContractPlayerState,Team);DOREPLIFETIME(AContractPlayerState,Kills);DOREPLIFETIME(AContractPlayerState,Deaths);
    DOREPLIFETIME_CONDITION(AContractPlayerState,PreferredWeapon,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractPlayerState,Bank,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractPlayerState,Org,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractPlayerState,bOrgUsed,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractPlayerState,bCaptain,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractPlayerState,TeamSize,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractPlayerState,IntelA,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AContractPlayerState,IntelB,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractPlayerState,IntelSeconds,COND_OwnerOnly);DOREPLIFETIME_CONDITION(AContractPlayerState,LastAward,COND_OwnerOnly);
}
void AContractController::BeginPlay(){
    Super::BeginPlay();
    if(IsLocalController()){
#if !UE_BUILD_SHIPPING
        FString Id;
        FGuid Run;
        if(FParse::Value(FCommandLine::Get(),TEXT("ContractCapture="),Id)
            && FGuid::ParseExact(Id,EGuidFormats::Digits,Run)){
            ValidationDir=FPaths::ConvertRelativePathToFull(FPaths::Combine(
                FPaths::ProjectSavedDir(),TEXT("LocalQA"),Run.ToString(EGuidFormats::Digits)));
            ValidationNext=GetWorld()->GetTimeSeconds()+5.f;
        }
#endif
        HurtSound=LoadObject<USoundBase>(nullptr,TEXT("/Game/ContractArtV2/Audio/S_Wound.S_Wound"));
        ShellSound=LoadObject<USoundBase>(nullptr,TEXT("/Game/ContractArtV2/Audio/S_Shell.S_Shell"));
        const TCHAR* Section=TEXT("ContractLab.Player");
        if(GConfig){
            GConfig->GetFloat(Section,TEXT("ExposureEV"),ExposureEV,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("Sensitivity"),Sensitivity,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("Fov"),Fov,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("Volume"),Volume,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("CrosshairSize"),CrosshairSize,GGameUserSettingsIni);
            GConfig->GetFloat(Section,TEXT("CrosshairGap"),CrosshairGap,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("InvertY"),bInvertY,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("DynamicCrosshair"),bDynamicCrosshair,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("FastRender"),bFastRender,GGameUserSettingsIni);
            GConfig->GetBool(Section,TEXT("FrameStats"),bFrameStats,GGameUserSettingsIni);
        }
        Sensitivity=FMath::Clamp(Sensitivity,.02f,1.5f);Fov=FMath::Clamp(Fov,80.f,120.f);
        Volume=FMath::Clamp(Volume,0.f,1.f);CrosshairSize=FMath::Clamp(CrosshairSize,3.f,16.f);CrosshairGap=FMath::Clamp(CrosshairGap,2.f,18.f);
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor=false;
        const FString Map=GetWorld()->GetMapName();
        ApplyRenderProfile();
        if(Map.Contains(TEXT("Contract_Menu")))ShowFrontEnd();
        else if(!Map.Contains(TEXT("Operator_")))SoftenOldLight();
    }
}
void AContractController::ClientImpact_Implementation(uint8 Bearing,uint8 Loss,uint8 HpLeft,uint8 Absorbed,uint8 Flags){
    const float Now=GetWorld()->GetTimeSeconds();
    const bool Shell=(Flags&1)!=0;
    const bool Head=(Flags&2)!=0;
    Incoming.Push({Now,Bearing,Loss,Absorbed,Shell,Head,HpLeft==0},HpLeft);
    auto* Cue=Shell?ShellSound.Get():HurtSound.Get();
    if(Cue)UGameplayStatics::PlaySound2D(this,Cue,Volume*(Shell?1.f:.90f),Shell?1.f:Absorbed>0?.86f:1.f);
    UE_LOG(LogTemp,Verbose,TEXT("CONTRACT_IMPACT local loss=%d remaining=%d"),int32(Loss),int32(HpLeft));
}
void AContractController::SetupInputComponent(){
    Super::SetupInputComponent();if(!InputComponent)return;
    InputComponent->BindAction(TEXT("LobbyReady"),IE_Pressed,this,&AContractController::ToggleReady);
    InputComponent->BindAction(TEXT("LobbySwitch"),IE_Pressed,this,&AContractController::SwitchCrew);
    InputComponent->BindAction(TEXT("LobbyStart"),IE_Pressed,this,&AContractController::StartPrivate);
    InputComponent->BindAction(TEXT("Settings"),IE_Pressed,this,&AContractController::ToggleSettings);
    InputComponent->BindAction(TEXT("Fullscreen"),IE_Pressed,this,&AContractController::ToggleFullscreen);
    InputComponent->BindAction(TEXT("OrgNone"),IE_Pressed,this,&AContractController::SelectOrgNone);
    InputComponent->BindAction(TEXT("OrgMerc"),IE_Pressed,this,&AContractController::SelectOrgMerc);
    InputComponent->BindAction(TEXT("OrgIntel"),IE_Pressed,this,&AContractController::SelectOrgIntel);
    InputComponent->BindAction(TEXT("OrgBlackout"),IE_Pressed,this,&AContractController::SelectOrgBlackout);
    InputComponent->BindAction(TEXT("OrgActivate"),IE_Pressed,this,&AContractController::ActivateOrg);
    InputComponent->BindAction(TEXT("Scoreboard"),IE_Pressed,this,&AContractController::ScorePress);
    InputComponent->BindAction(TEXT("Scoreboard"),IE_Released,this,&AContractController::ScoreRelease);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Pressed,this,&AContractController::InteractPress);
    InputComponent->BindAction(TEXT("SpectateNext"),IE_Released,this,&AContractController::InteractRelease);
}
void AContractController::ToggleSettings(){
    if(!IsLocalController())return;
    if(FrontEndWidget.IsValid()){RemoveFrontEnd();bEnableClickEvents=false;}
    bSettingsOpen=!bSettingsOpen;
    if(bSettingsOpen)InteractRelease();
    if(!bSettingsOpen){
        SaveSettings();
        if(GetWorld()->GetMapName().Contains(TEXT("Contract_Menu"))){ShowFrontEnd();return;}
    }
    RefreshCursorMode();
}
void AContractController::RefreshCursorMode(){
    if(!IsLocalController()||FrontEndWidget.IsValid())return;
    const auto* State=GetWorld()->GetGameState<AContractState>();
    const auto* Buyer=Cast<AContractCharacter>(GetPawn());
    bBuyCursor=State&&(State->Phase==EContractPhase::Waiting||(State->Phase==EContractPhase::Prep&&!State->bRifleDuel&&Buyer&&Buyer->IsAlive()));
    const bool Show=bSettingsOpen||bBuyCursor;
    if(Show==bShowMouseCursor&&Show==bEnableClickEvents)return;
    bShowMouseCursor=Show;bEnableClickEvents=Show;
    if(Show){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);SetInputMode(Mode);}
    else SetInputMode(FInputModeGameOnly());
}
void AContractController::ToggleFullscreen(){
    if(!IsLocalController()||!GEngine)return;auto* Settings=GEngine->GetGameUserSettings();if(!Settings)return;
    const bool Window=Settings->GetFullscreenMode()==EWindowMode::Windowed;
    Settings->SetFullscreenMode(Window?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);
    if(Window)Settings->SetScreenResolution(Settings->GetDesktopResolution());
    else{
        const auto Desk=Settings->GetDesktopResolution();
        Settings->SetScreenResolution(Desk.X>1600&&Desk.Y>900?FIntPoint(1600,900):FIntPoint(1280,720));
    }
    Settings->ApplyResolutionSettings(false);Settings->ConfirmVideoMode();Settings->SaveSettings();
}
void AContractController::StepResolution(int32 Direction){
    auto* Settings=GEngine?GEngine->GetGameUserSettings():nullptr;
    if(!Settings||!IsLocalController())return;
    TArray<FIntPoint> Sizes;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
    const auto Desk=Settings->GetDesktopResolution();
    const auto Current=Settings->GetScreenResolution();
    const bool Full=Settings->GetFullscreenMode()==EWindowMode::Fullscreen;
    Sizes.AddUnique(Desk);
    if(!Full)for(auto Size:{FIntPoint(1280,720),FIntPoint(1600,900),FIntPoint(1920,1080),FIntPoint(2560,1440),FIntPoint(3840,2160)})Sizes.AddUnique(Size);
    Sizes.RemoveAll([Desk](FIntPoint R){return R.X<1024||R.Y<720||R.X>Desk.X||R.Y>Desk.Y;});
    if(Sizes.IsEmpty())return;
    Sizes.Sort([](FIntPoint A,FIntPoint B){return A.X==B.X?A.Y<B.Y:A.X<B.X;});
    int32 Index=Sizes.Find(Current);
    if(Index==INDEX_NONE)Index=Direction>0?-1:0;
    const auto Selected=Sizes[(Index+Direction+Sizes.Num())%Sizes.Num()];
    // Borderless uses the desktop size. Windowed modes do not change the monitor timing.
    Settings->SetFullscreenMode(Full?EWindowMode::Fullscreen:Selected==Desk?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);
    Settings->SetScreenResolution(Selected);
    Settings->ApplyResolutionSettings(false);Settings->ConfirmVideoMode();Settings->SaveSettings();
}
/** The older maps were lit so hard that sunny floors went white and the sky black. Changed here, so the maps stay as they are. */
void AContractController::SoftenOldLight(){
    for(TActorIterator<AActor> It(GetWorld());It;++It){
        if(auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>())Sun->SetIntensity(Sun->Intensity*.3f);
        if(auto* Fill=It->FindComponentByClass<USkyLightComponent>())Fill->SetIntensity(Fill->Intensity*.8f);
        if(auto* Air=It->FindComponentByClass<USkyAtmosphereComponent>())Air->SetSkyLuminanceFactor(FLinearColor(9.f,9.f,9.f));
    }
}
void AContractController::ApplyExposure(UCameraComponent* Camera) const{
    if(!Camera)return;
    auto& Post=Camera->PostProcessSettings;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=FMath::Clamp(ExposureEV,-3.f,1.f);
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.025f;
    Camera->PostProcessBlendWeight=1.f;
}
void AContractController::ApplyRenderProfile(){
    if(!IsLocalController()||GetNetMode()==NM_DedicatedServer)return;
    // Rendering variables live across map travel. Snapshot once on entry, never
    // snapshot the fast values again when a new controller takes possession.
    struct FOverride { const TCHAR* Name; float Fast; float Before=0; bool Active=false; };
    static FOverride Options[]={
        {TEXT("r.AntiAliasingMethod"),1}, // FXAA instead of temporal super resolution
        {TEXT("r.ScreenPercentage"),80},
        {TEXT("r.MotionBlurQuality"),0},
        {TEXT("r.DepthOfFieldQuality"),0},
        {TEXT("r.SSR.Quality"),0},
        {TEXT("r.AmbientOcclusionLevels"),0},
        {TEXT("r.BloomQuality"),1}
    };
    auto& Manager=IConsoleManager::Get();
    for(auto& Option:Options){
        if(!bFastRender&&!Option.Active)continue;
        auto* Var=Manager.FindConsoleVariable(Option.Name);
        if(!Var)continue;
        if(!Option.Active)Option.Before=Var->GetFloat();
        Var->Set(bFastRender?Option.Fast:Option.Before,ECVF_SetByCode);
        Option.Active=bFastRender;
    }
    const bool Operator=GetWorld()->GetMapName().Contains(TEXT("Operator_"));
    // These maps are small. Asking the graphics card what is hidden makes the next frame wait for longer than drawing it takes.
    if(auto* Hidden=Manager.FindConsoleVariable(TEXT("r.AllowOcclusionQueries")))Hidden->Set(Operator?0:1,ECVF_SetByCode);
    if(Operator){
        if(!bFastRender){
            if(auto* AA=Manager.FindConsoleVariable(TEXT("r.AntiAliasingMethod")))AA->Set(4,ECVF_SetByCode);
            // The highest preset keeps its history at twice the screen size each way. At the screen's own size it costs half as much.
            if(auto* History=Manager.FindConsoleVariable(TEXT("r.TSR.History.ScreenPercentage")))History->Set(100.f,ECVF_SetByCode);
        }
        if(auto* Sharp=Manager.FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))Sharp->Set(.4f,ECVF_SetByCode);
    }
}
void AContractController::CycleFPSLimit(){
    if(!IsLocalController()||!GEngine)return;auto* Settings=GEngine->GetGameUserSettings();if(!Settings)return;
    const float Current=Settings->GetFrameRateLimit();const float Next=Current<1?144.f:Current<150?240.f:Current<250?360.f:0.f;
    Settings->SetFrameRateLimit(Next);Settings->ApplyNonResolutionSettings();Settings->SaveSettings();
}
void AContractController::SaveSettings(){
    if(!GConfig)return;const TCHAR* S=TEXT("ContractLab.Player");
    GConfig->SetFloat(S,TEXT("ExposureEV"),ExposureEV,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("Sensitivity"),Sensitivity,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("Fov"),Fov,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("Volume"),Volume,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("CrosshairSize"),CrosshairSize,GGameUserSettingsIni);
    GConfig->SetFloat(S,TEXT("CrosshairGap"),CrosshairGap,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("InvertY"),bInvertY,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("DynamicCrosshair"),bDynamicCrosshair,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("FastRender"),bFastRender,GGameUserSettingsIni);
    GConfig->SetBool(S,TEXT("FrameStats"),bFrameStats,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
void AContractController::AdjustSetting(FName Name){
    if(!bSettingsOpen)return;
    if(Name==TEXT("Close")){ToggleSettings();return;}if(Name==TEXT("Fullscreen")){ToggleFullscreen();return;}if(Name==TEXT("FPSLimit")){CycleFPSLimit();return;}if(Name==TEXT("Leave")){SaveSettings();ReturnToMenu();return;}
    if(Name==TEXT("FastRender")){
        bFastRender=!bFastRender;
        ApplyRenderProfile();
        SaveSettings();
        return;
    }
    if(Name==TEXT("FrameStats")){
        bFrameStats=!bFrameStats;
        FrameSampleStart=0;
        FrameReadout.Reset();
        SaveSettings();
        return;
    }
    if(Name==TEXT("VSync")){
        if(auto* Video=GEngine?GEngine->GetGameUserSettings():nullptr){
            Video->SetVSyncEnabled(!Video->IsVSyncEnabled());
            Video->ApplyNonResolutionSettings();
            Video->SaveSettings();
        }
        return;
    }
    if(Name==TEXT("DisplayMode")){
        auto* Video=GEngine?GEngine->GetGameUserSettings():nullptr;
        if(!Video)return;
        if(Video->GetFullscreenMode()==EWindowMode::WindowedFullscreen){
            Video->SetFullscreenMode(EWindowMode::Fullscreen);
            Video->SetScreenResolution(Video->GetDesktopResolution());
            Video->ApplyResolutionSettings(false);Video->ConfirmVideoMode();Video->SaveSettings();
        }else ToggleFullscreen();
        return;
    }
    if(Name==TEXT("ResLess")||Name==TEXT("ResMore")){StepResolution(Name==TEXT("ResLess")?-1:1);return;}
    if(Name==TEXT("Darker"))ExposureEV=FMath::Max(-3.f,ExposureEV-.25f);
    else if(Name==TEXT("Brighter"))ExposureEV=FMath::Min(1.f,ExposureEV+.25f);
    else if(Name==TEXT("SensLess"))Sensitivity-=.02f;else if(Name==TEXT("SensMore"))Sensitivity+=.02f;
    else if(Name==TEXT("FovLess"))Fov-=2;else if(Name==TEXT("FovMore"))Fov+=2;
    else if(Name==TEXT("VolLess"))Volume-=.10f;else if(Name==TEXT("VolMore"))Volume+=.10f;
    else if(Name==TEXT("SizeLess"))CrosshairSize-=1;else if(Name==TEXT("SizeMore"))CrosshairSize+=1;
    else if(Name==TEXT("GapLess"))CrosshairGap-=1;else if(Name==TEXT("GapMore"))CrosshairGap+=1;
    else if(Name==TEXT("Invert"))bInvertY=!bInvertY;else if(Name==TEXT("Dynamic"))bDynamicCrosshair=!bDynamicCrosshair;
    else if(Name==TEXT("Reset")){ExposureEV=-1.25f;Sensitivity=.18f;Fov=103;Volume=1;CrosshairSize=8;CrosshairGap=5;bInvertY=false;bDynamicCrosshair=true;
        bFastRender=bFrameStats=false;ApplyRenderProfile();FrameSampleStart=0;FrameReadout.Reset();}
    Sensitivity=FMath::Clamp(Sensitivity,.02f,1.5f);Fov=FMath::Clamp(Fov,80.f,120.f);Volume=FMath::Clamp(Volume,0.f,1.f);
    CrosshairSize=FMath::Clamp(CrosshairSize,3.f,16.f);CrosshairGap=FMath::Clamp(CrosshairGap,2.f,18.f);
    SaveSettings();
}
void AContractController::SelectOrgNone(){if(!bSettingsOpen)ServerOrg(0);}
void AContractController::SelectOrgMerc(){if(!bSettingsOpen)ServerOrg(1);}
void AContractController::SelectOrgIntel(){if(!bSettingsOpen)ServerOrg(2);}
void AContractController::SelectOrgBlackout(){if(!bSettingsOpen)ServerOrg(3);}
void AContractController::ActivateOrg(){if(!bSettingsOpen)ServerActivateOrg();}
void AContractController::ServerOrg_Implementation(uint8 Choice){if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->ChooseOrg(this,Choice);}
void AContractController::ServerActivateOrg_Implementation(){if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->ActivateOrg(this);}
void AContractController::ClientFeedback_Implementation(const FString& Text){Feedback=Text;FeedbackEnd=GetWorld()->GetTimeSeconds()+3.f;}
void AContractController::ClientFlash_Implementation(float Strength,float Duration){
    const float Now=GetWorld()->GetTimeSeconds();if(FlashEnd-Now>Duration)return;
    FlashDuration=FMath::Clamp(Duration,.1f,3.5f);FlashStrength=FMath::Clamp(Strength,0.f,1.f);FlashEnd=Now+FlashDuration;
}
void AContractController::InteractPress(){
    if(bSettingsOpen)return;
    auto* PawnNow=Cast<AContractCharacter>(GetPawn());
    if(!PawnNow||!PawnNow->IsAlive()){SpectateNext();return;}
    auto* GS=GetWorld()->GetGameState<AContractState>();
    if(GS&&GS->bBreach&&GS->Phase==EContractPhase::Live)PawnNow->ServerDevice(true);
}
void AContractController::InteractRelease(){
    if(auto* PawnNow=Cast<AContractCharacter>(GetPawn()))PawnNow->ServerDevice(false);
}
void AContractController::SpectateNext(){
    if(!IsLocalController()||bSettingsOpen)return;
    if(auto* P=Cast<AContractCharacter>(GetPawn());P&&P->IsAlive())return;
    auto* PS=GetPlayerState<AContractPlayerState>();if(!PS)return;
    TArray<AContractCharacter*> Candidates;
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team==PS->Team)Candidates.Add(*It);
    if(auto* Old=Spectating.Get())Old->SetSpectatorView(false);
    if(Candidates.IsEmpty()){Spectating.Reset();return;}
    const int I=Candidates.Find(Spectating.Get());Spectating=Candidates[(I+1)%Candidates.Num()];
}
AContractCharacter* AContractController::SpectatingPawn() const{return Spectating.Get();}
FString AContractController::SpectatingName() const{
    if(auto* P=Spectating.Get())if(auto* PS=P->GetPlayerState<APlayerState>())return PS->GetPlayerName();return TEXT("No living teammate");
}
void AContractController::PlayerTick(float Dt){
    Super::PlayerTick(Dt);if(!IsLocalController())return;
    if(bFrameStats){
        // Wall time, not simulation delta, monitor refresh, or network tick rate.
        const double Now=FPlatformTime::Seconds(),Elapsed=Now-FrameSampleStart;
        if(FrameSampleStart==0||Elapsed>=.5){
            if(FrameSampleStart>0&&GFrameCounter>FrameSampleIndex){
                const double FPS=double(GFrameCounter-FrameSampleIndex)/Elapsed;
                FrameReadout=FString::Printf(TEXT("%.0f FPS   %.2f ms"),FPS,1000./FPS);
            }
            FrameSampleStart=Now;
            FrameSampleIndex=GFrameCounter;
        }
    }
    RefreshCursorMode();
    auto* P=Cast<AContractCharacter>(GetPawn());
    if(P&&P->IsAlive()&&P->HitsTaken==0&&P->bFrozen&&Incoming.total>0)Incoming={};
#if !UE_BUILD_SHIPPING
    if(!ValidationDir.IsEmpty())TickValidation();
    // Optional loopback QA only: legitimate inputs, same RPCs and funds checks as players.
    if(FParse::Param(FCommandLine::Get(),TEXT("ContractSmoke"))&&P&&P->IsAlive()){
        auto* State=GetWorld()->GetGameState<AContractState>();auto* PS=GetPlayerState<AContractPlayerState>();
        if(State&&PS&&State->Phase==EContractPhase::Waiting&&GetWorld()->GetTimeSeconds()>=SmokeNext){
            SmokeNext=GetWorld()->GetTimeSeconds()+1.f;
            if(!PS->bLobbyReady)ToggleReady();
            else if(PS->bRoomHost&&(ValidationDir.IsEmpty()||ValidationStep>0)){
                ContractLobby::Room Room;
                for(APlayerState* Entry:State->PlayerArray)if(auto* Member=Cast<AContractPlayerState>(Entry))
                    Room.Add(Member->Team,Member->bLobbyReady);
                int32 Expected=1;
                FParse::Value(FCommandLine::Get(),TEXT("ContractSmokeSize="),Expected);
                if(Room.count[0]==Expected&&Room.Check()==ContractLobby::Gate::Open)StartPrivate();
            }
        }
        if(State&&State->bRifleDuel&&PS&&State->Phase==EContractPhase::Live&&
            State->Seconds<=ContractMatch::Format(true).live-1&&P->CanAct()&&SmokeRound!=State->Round){
            const bool West=PS->Team==(State->Round-1)%2;
            const bool CorrectEnd=West?P->GetActorLocation().X<-1100:P->GetActorLocation().X>1100;
            const bool Fresh=P->WeaponIndex==2&&P->RoundPrimary==2&&P->Ammo==ContractWeapon::Get(ContractWeapon::Type::Rifle).magazine;
            if(CorrectEnd&&Fresh&&PS->Bank==0&&PS->Org==0){
                SmokeRound=State->Round;
                UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET duel round=%d team=%d fresh=1"),SmokeRound,PS->Team);
                if(SmokeRound==1)P->TestTriggerTap();
            }
        }
        if(State&&PS&&State->bRifleDuel&&State->Phase==EContractPhase::Live&&
            State->Round==1&&SmokeRound==1&&P->CanAct()){
            // Ordinary movement and fire inputs on a fixed test lane. First shot at
            // the spawn screen must use a round with no hits or damage reported.
            if(DuelStep==0&&P->Attempts==1&&P->Ammo==24&&P->MarkCount()>0
                &&P->ConfirmedHits==0&&P->DamageDealt==0.f){
                UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET cover team=%d marks=1 hits=0"),PS->Team);
                ++DuelStep;
            }
            if(DuelStep>=1&&State->Seconds<=36){
                const float Y=P->GetActorLocation().Y;
                const float V=P->GetVelocity().Y;
                const bool InLane=ContractDuelCheck::LinedUp(Y,V);
                if(DuelStep==1){
                    SetControlRotation(FRotator(-1.f,PS->Team==0?0.f:180.f,0.f));
                    P->AddMovementInput(FVector::RightVector,ContractDuelCheck::Strafe(Y,V));
                    if(InLane&&State->Seconds<=30){
                        if(PS->Team==1)P->TestTriggerTap();
                        ++DuelStep;
                    }
                }
                if(DuelStep==2&&InLane){
                    if(PS->Team==0&&P->Health>0.f&&P->Health<100.f){
                        UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET duel host damaged"));++DuelStep;
                    }else if(PS->Team==1&&P->Attempts==2&&P->ConfirmedHits==1&&P->DamageDealt>0.f&&P->DisplayAmmo()==23){
                        UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET duel remote hit confirmed"));++DuelStep;
                    }
                }
            }
        }
        if(State&&!State->bRifleDuel&&PS&&PS->bCaptain&&State->Phase==EContractPhase::Prep&&PS->Bank>0&&SmokeRound!=State->Round){
            if((PS->Team==0&&PS->PreferredWeapon==1)||(PS->Team==1&&PS->Org==2))SmokeRound=State->Round;
            else if(GetWorld()->GetTimeSeconds()>=SmokeNext){SmokeNext=GetWorld()->GetTimeSeconds()+.5f;if(PS->Team==0)P->RequestLoadout(1);else ServerOrg(2);}
        }
    }
#endif
    if(P&&P->IsAlive()){
        if(SpectatorCamera&&GetViewTarget()==SpectatorCamera.Get())SetViewTarget(P);
        if(auto* Old=Spectating.Get())Old->SetSpectatorView(false);Spectating.Reset();return;
    }
    auto* GS=GetWorld()->GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live){if(auto* Old=Spectating.Get())Old->SetSpectatorView(false);Spectating.Reset();if(P&&GetViewTarget()==SpectatorCamera.Get())SetViewTarget(P);return;}
    if(!Spectating.IsValid()||!Spectating->IsAlive())SpectateNext();
    auto* Target=Spectating.Get();if(!Target)return;
    if(!SpectatorCamera){SpectatorCamera=GetWorld()->SpawnActor<ACameraActor>();if(!SpectatorCamera)return;SpectatorCamera->GetCameraComponent()->SetFieldOfView(90.f);}
    const FVector Focus=Target->GetPawnViewLocation();
    // First-person ally POV: no third-person corner information.
    Target->SetSpectatorView(true);
    ApplyExposure(SpectatorCamera->GetCameraComponent());
    SpectatorCamera->GetCameraComponent()->SetFieldOfView(Fov);
    SpectatorCamera->SetActorLocationAndRotation(Focus,Target->GetBaseAimRotation());
    if(GetViewTarget()!=SpectatorCamera.Get())SetViewTarget(SpectatorCamera);
}
AContractGameMode::AContractGameMode(){
    DefaultPawnClass=AContractCharacter::StaticClass();PlayerControllerClass=AContractController::StaticClass();
    PlayerStateClass=AContractPlayerState::StaticClass();GameStateClass=AContractState::StaticClass();HUDClass=AContractHUD::StaticClass();bStartPlayersAsSpectators=false;
}
void AContractGameMode::BeginPlay(){
    Super::BeginPlay();const FString Name=GetWorld()->GetMapName();
    bDuel=Name.Contains(TEXT("RifleDuel_Pressroom"));
    bTakeover=Name.Contains(TEXT("Takeover"));bPractice=!bDuel&&!bTakeover&&!Name.Contains(TEXT("Skirmish"));
    Sites.SetNum(2);
    if(bTakeover)for(TActorIterator<AContractSite> It(GetWorld());It;++It)if(It->SiteIndex>=0&&It->SiteIndex<2)Sites[It->SiteIndex]=*It;
    if(bTakeover&&(!Sites[0]||!Sites[1])){UE_LOG(LogTemp,Error,TEXT("Takeover map is missing sites A/B"));bTakeover=false;}
    if(auto* GS=GetGameState<AContractState>()){
        GS->Phase=bPractice?EContractPhase::Practice:EContractPhase::Waiting;GS->Seconds=0;GS->bTakeover=bTakeover;GS->bBreach=bTakeover&&!UGameplayStatics::HasOption(OptionsString,TEXT("Control"));GS->bRifleDuel=bDuel;GS->OnRep_Phase();
        if(bTakeover){GS->SiteA=Sites[0]->GetActorLocation();GS->SiteB=Sites[1]->GetActorLocation();}
    }
    if(!bPractice){SetPlayersFrozen(true);SyncTeams();}
    GetWorldTimerManager().SetTimer(Clock,this,&AContractGameMode::UpdateClock,1.f,true);
    if(bTakeover&&GetNetMode()==NM_Standalone&&UGameplayStatics::HasOption(OptionsString,TEXT("Bots")))
        GetWorldTimerManager().SetTimerForNextTick(this,&AContractGameMode::StartOffline);
    if(bTakeover)GetWorldTimerManager().SetTimer(SiteClock,this,&AContractGameMode::TickSites,UGameplayStatics::HasOption(OptionsString,TEXT("Control"))?.25f:.05f,true);
}
bool AContractGameMode::IsPractice() const{return bPractice;}
void AContractGameMode::CountRoster(int32 (&Counts)[2]) const{
    Counts[0]=Counts[1]=0;
    for(const auto& Bot:Bots)if(auto* PS=Bot->GetPlayerState<AContractPlayerState>())++Counts[PS->Team];
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>())++Counts[FMath::Clamp(PS->Team,0,1)];
}
void AContractGameMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& Error){
    Super::PreLogin(Options,Address,ID,Error);if(!Error.IsEmpty())return;
    int Counts[2];CountRoster(Counts);
    if(Counts[0]+Counts[1]>=(bDuel?2:10))Error=bDuel?TEXT("Duel full"):TEXT("Server full (10 players)");
}
void AContractGameMode::PostLogin(APlayerController* C){
    int32 N[2]={0,0};for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=It->Get();PC&&PC!=C)if(auto* PS=PC->GetPlayerState<AContractPlayerState>())++N[FMath::Clamp(PS->Team,0,1)];
    const int32 Team=N[0]<=N[1]?0:1;if(auto* PS=C->GetPlayerState<AContractPlayerState>())PS->Team=Team;
    Super::PostLogin(C);
    auto* GS=GetGameState<AContractState>();if(!GS)return;
    if(bPractice){if(auto* P=Cast<AContractCharacter>(C->GetPawn()))P->SetTeam(Team);return;}
    if(bMatchStarted){
        if(APawn* P=C->GetPawn()){C->UnPossess();P->Destroy();}
        C->ChangeState(NAME_Spectating);if(auto* PS=C->GetPlayerState<APlayerState>())PS->SetIsSpectator(true);
    }else if(auto* P=Cast<AContractCharacter>(C->GetPawn())){P->SetTeam(Team);P->ApplyRoundWeapon(0);P->SetFrozen(true);}
    CountAlive();SyncTeams();
}
void AContractGameMode::Logout(AController* C){
    if(auto* P=Cast<AContractCharacter>(C->GetPawn()))if(auto* GS=GetGameState<AContractState>();GS&&GS->Phase==EContractPhase::Prep){
        const int T=FMath::Clamp(P->Team,0,1);Budgets[T].Change(P->LoadoutCost(),0);
    }
    Super::Logout(C);CountAlive();SyncTeams();
}
AActor* AContractGameMode::ChoosePlayerStart_Implementation(AController* C){
    int Team=0;if(C)if(auto* PS=C->GetPlayerState<AContractPlayerState>())Team=PS->Team;
    auto* GS=GetGameState<AContractState>();const int Side=(bTakeover||bDuel)&&GS?(Team==GS->AttackTeam?0:1):Team;
    const FName Wanted=Side==0?TEXT("Blue"):TEXT("Orange");APlayerStart* Backup=nullptr;
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It){
        auto* S=*It;if(S->PlayerStartTag!=Wanted&&!bPractice)continue;Backup=S;bool Free=true;
        for(TActorIterator<AContractCharacter> P(GetWorld());P;++P)if(P->IsAlive()&&P->GetController()!=C&&FVector::DistSquared(P->GetActorLocation(),S->GetActorLocation())<10000.f){Free=false;break;}
        if(Free)return S;
    }
    return Backup?Backup:Super::ChoosePlayerStart_Implementation(C);
}
void AContractGameMode::CountAlive(){
    auto* GS=GetGameState<AContractState>();if(!GS)return;GS->BlueAlive=GS->OrangeAlive=0;
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->GetController()){
        if(It->Team==0)++GS->BlueAlive;else ++GS->OrangeAlive;
    }
}
void AContractGameMode::SyncTeams(){
    if(bPractice)return;int Counts[2];CountRoster(Counts);AContractPlayerState* Captains[2]={nullptr,nullptr};
    AContractPlayerState* RoomHost=nullptr;
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){
        if(PC->IsLocalController()||(GetNetMode()==NM_DedicatedServer&&(!RoomHost||PS->GetPlayerId()<RoomHost->GetPlayerId())))RoomHost=PS;
        if(bMatchStarted&&PS->IsSpectator())continue;
        int T=FMath::Clamp(PS->Team,0,1);if(!Captains[T]||PS->GetPlayerId()<Captains[T]->GetPlayerId())Captains[T]=PS;
    }
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){
        PS->bRoomHost=PS==RoomHost;
        int T=FMath::Clamp(PS->Team,0,1);PS->Bank=Budgets[T].bank;PS->Org=Budgets[T].org;PS->bOrgUsed=Budgets[T].used;PS->bCaptain=PS==Captains[T];PS->TeamSize=Budgets[T].roster;PS->ForceNetUpdate();
    }
}
void AContractGameMode::Feedback(AController* C,const FString& Message) const{if(auto* PC=Cast<AContractController>(C))PC->ClientFeedback(Message);}
void AContractGameMode::SetPlayersFrozen(bool Frozen){for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)if(It->IsAlive())It->SetFrozen(Frozen);}
void AContractGameMode::CancelServices(){
    for(int T=0;T<2;++T){GetWorldTimerManager().ClearTimer(MercTimer[T]);GetWorldTimerManager().ClearTimer(ServiceTimer[T]);PendingMerc[T].Reset();}
    for(TActorIterator<AContractGrenade> It(GetWorld());It;++It)It->Destroy();
    if(auto* GS=GetGameState<AContractState>())GS->SetBlackout(0);
}
void AContractGameMode::StartMatch(){
    auto* GS=GetGameState<AContractState>();if(!GS)return;int Counts[2];CountRoster(Counts);
    for(int T=0;T<2;++T)Budgets[T].Reset(Counts[T]);
    GS->BlueScore=GS->OrangeScore=0;Completed=0;bMatchStarted=true;
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){PS->Kills=PS->Deaths=PS->LastAward=0;}
    StartRound();
}
void AContractGameMode::InitPlayer(AController* PC,bool Planning){
    if(auto* Human=Cast<APlayerController>(PC))Human->ChangeState(NAME_Playing);
    if(auto* PS=PC->GetPlayerState<APlayerState>())PS->SetIsSpectator(false);
    if(auto* Start=ChoosePlayerStart(PC))RestartPlayerAtPlayerStart(PC,Start);else RestartPlayer(PC);
    if(auto* P=Cast<AContractCharacter>(PC->GetPawn()))if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){
        const uint8 Primary=Planning?ContractMatch::Format(bDuel).primary:1;
        if(auto* Bot=Cast<AContractBot>(PC)){
            Bot->ResetFight();
            P->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        }
        P->SetTeam(PS->Team);P->ApplyRoundWeapon(Primary);P->SetFrozen(Planning);PS->PreferredWeapon=Primary;
    }
}
void AContractGameMode::StartRound(){
    auto* GS=GetGameState<AContractState>();if(!GS)return;CancelServices();int Counts[2];CountRoster(Counts);
    if(!bDuel&&Completed==ContractMatch::RoundsPerHalf){for(int T=0;T<2;++T)Budgets[T].Reset(Counts[T]);}
    for(int T=0;T<2;++T){Budgets[T].Begin(Counts[T]);if(bDuel){Budgets[T].bank=0;Budgets[T].Lock();}Progress[T]={};}
    ResetDevices();GS->ArmedSite=-1;GS->Deadline=0;
    GS->Round=Completed+1;GS->AttackTeam=bDuel?Completed%2:ContractMatch::Attacker(Completed);GS->Phase=EContractPhase::Prep;GS->Seconds=ContractMatch::Format(bDuel).prep;GS->Result=-1;GS->ResultReason.Reset();GS->bOvertime=false;
    GS->ProgressA=GS->ProgressB=GS->StatusA=GS->StatusB=0;GS->Notice.Reset();GS->NoticeSeconds=0;GS->OnRep_Phase();
    TArray<AController*> Players;for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get()){
        Players.Add(PC);if(APawn* P=PC->GetPawn()){PC->UnPossess();P->Destroy();}
        if(auto* PS=PC->GetPlayerState<AContractPlayerState>())PS->IntelSeconds=0;
    }
    // An unpossessed casualty can remain after a Sixth Man deployment.
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)
        if(!It->IsAlive()&&!It->GetController())It->Destroy();
    for(const auto& Entry:Bots){
        auto* Bot=Entry.Get();
        if(APawn* Old=Bot->GetPawn()){Bot->UnPossess();Old->Destroy();}
        Players.Add(Bot);
    }
    for(AController* PC:Players)InitPlayer(PC,true);
    ShopOffline();CountAlive();SyncTeams();
    if(!bDuel&&Completed==ContractMatch::RoundsPerHalf)Notice(TEXT("HALFTIME — sides swapped, banks reset"),7);
}
void AContractGameMode::EndRound(int32 Winner,const FString& Reason){
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live)return;ResetDevices();CancelServices();++Completed;
    if(Winner==0)++GS->BlueScore;else if(Winner==1)++GS->OrangeScore;
    int Awards[2];for(int T=0;T<2;++T)Awards[T]=bDuel?0:Budgets[T].Settle(Winner<0?-1:Winner==T?1:0,Budgets[T].roster);
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>()){PS->LastAward=Awards[FMath::Clamp(PS->Team,0,1)];PS->IntelSeconds=0;}
    GS->Result=Winner;GS->ResultReason=Reason;GS->bOvertime=false;GS->Notice.Reset();GS->NoticeSeconds=0;
    const bool Over=ContractMatch::MatchOver(GS->BlueScore,GS->OrangeScore,Completed);
    GS->Phase=Over?EContractPhase::MatchOver:EContractPhase::Settlement;GS->Seconds=Over?ContractMatch::MatchEndSeconds:ContractMatch::Format(bDuel).settlement;GS->OnRep_Phase();
    if(Over)GS->Result=ContractMatch::MatchWinner(GS->BlueScore,GS->OrangeScore);SetPlayersFrozen(true);SyncTeams();
}
void AContractGameMode::Notice(const FString& Text,int32 Duration){if(auto* GS=GetGameState<AContractState>()){GS->Notice=Text;GS->NoticeSeconds=Duration;GS->ForceNetUpdate();}}
void AContractGameMode::EvaluateWipe(){
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live)return;CountAlive();
    if(GS->bBreach){
        const int32 Blue=GS->BlueAlive,Orange=GS->OrangeAlive;
        const auto Outcome=ContractBreach::Wipe(GS->AttackTeam==0?Blue:Orange,GS->AttackTeam==0?Orange:Blue,GS->ArmedSite>=0);
        if(Outcome!=ContractBreach::Result::Ongoing)
            EndRound(Outcome==ContractBreach::Result::Attack?GS->AttackTeam:Outcome==ContractBreach::Result::Defence?1-GS->AttackTeam:-1,TEXT("Crew eliminated"));
        return;
    }
    if(GS->BlueAlive==0||GS->OrangeAlive==0)EndRound(GS->BlueAlive==GS->OrangeAlive?-1:GS->BlueAlive>0?0:1,TEXT("Crew eliminated"));
}
void AContractGameMode::UpdateClock(){
    auto* GS=GetGameState<AContractState>();if(!GS||bPractice)return;CountAlive();int Counts[2];CountRoster(Counts);
    if(!bMatchStarted||GS->Phase==EContractPhase::Waiting)return;
    if(Counts[0]==0||Counts[1]==0){ReturnToLobby();return;}
    if(GS->NoticeSeconds>0&&--GS->NoticeSeconds==0)GS->Notice.Reset();
    if(GS->BlackoutSeconds>0)GS->SetBlackout(GS->BlackoutSeconds-1);
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>();PS&&PS->IntelSeconds>0)--PS->IntelSeconds;
    if(GS->Phase==EContractPhase::Prep&&--GS->Seconds<=0){
        for(auto& B:Budgets)B.Lock();GS->Phase=EContractPhase::Live;GS->Seconds=ContractMatch::Format(bDuel).live;if(GS->bBreach)GS->Deadline=GS->GetServerWorldTimeSeconds()+GS->Seconds;GS->OnRep_Phase();SetPlayersFrozen(false);SyncTeams();return;
    }
    if(GS->Phase==EContractPhase::Live){
        EvaluateWipe();if(GS->Phase!=EContractPhase::Live)return;
        if(GS->bBreach){SyncTeams();return;}
        if(--GS->Seconds<=0){
            if(bTakeover){
                bool Active=false;for(auto& S:Progress)Active|=(S.capture>0.f&&(S.state==1||S.state==2));
                if(!GS->bOvertime&&Active){GS->bOvertime=true;GS->Seconds=10;Notice(TEXT("OVERTIME — finish the takeover"),5);return;}
                EndRound(1-GS->AttackTeam,TEXT("Facility held"));
            }else EndRound(GS->BlueAlive==GS->OrangeAlive?-1:GS->BlueAlive>GS->OrangeAlive?0:1,TEXT("Time expired"));
            return;
        }
    }
    if(GS->Phase==EContractPhase::Settlement&&--GS->Seconds<=0)StartRound();
    else if(GS->Phase==EContractPhase::MatchOver&&--GS->Seconds<=0){
        if(Bots.IsEmpty())ReturnToLobby();
        else UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Contract_Menu")));
    }
    SyncTeams();
}
void AContractGameMode::TickSites(){
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live||!bTakeover)return;
    if(GS->bBreach){TickBreach(GS);return;}
    bool Active=false;
    for(int I=0;I<2;++I){auto* S=Sites[I].Get();if(!S)continue;int Attackers=0,Defenders=0;const FVector At=S->GetActorLocation();
        for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){auto* P=*It;if(!P->IsAlive()||!P->GetController())continue;
            if((P->GetActorLocation()-At).SizeSquared2D()>FMath::Square(S->CaptureRadius)||FMath::Abs(P->GetActorLocation().Z-At.Z)>170.f)continue;
            FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(SiteSight),true,P);Params.AddIgnoredActor(S);
            if(GetWorld()->LineTraceSingleByObjectType(Hit,P->GetPawnViewLocation(),At+FVector(0,0,48),FCollisionObjectQueryParams(ECC_WorldStatic),Params))continue;
            if(P->Team==GS->AttackTeam)++Attackers;else ++Defenders;
        }
        const bool Win=Progress[I].Step(Attackers,Defenders,.25f);const int Pct=FMath::RoundToInt(Progress[I].capture*100.f);
        if(I==0){GS->ProgressA=Pct;GS->StatusA=Progress[I].state;}else{GS->ProgressB=Pct;GS->StatusB=Progress[I].state;}
        Active|=Attackers>0&&Progress[I].capture>0;
        if(Win){EndRound(GS->AttackTeam,I==0?TEXT("Freight takeover complete"):TEXT("Control takeover complete"));return;}
    }
    if(GS->bOvertime&&!Active)EndRound(1-GS->AttackTeam,TEXT("Takeover interrupted"));
}
bool AContractGameMode::CanDamage(const AController* A,const AController* B) const{
    auto* GS=GetGameState<AContractState>();if(!A||!B||A==B||!GS||GS->Phase!=EContractPhase::Live)return false;
    auto* AS=A->GetPlayerState<AContractPlayerState>();auto* BS=B->GetPlayerState<AContractPlayerState>();return AS&&BS&&AS->Team!=BS->Team;
}
bool AContractGameMode::BuyWeapon(AContractCharacter* P,uint8 Id){
    if(!ContractMatch::Format(bDuel).shopping)return false;
    auto* GS=GetGameState<AContractState>();if(!P||!P->IsAlive()||!GS||GS->Phase!=EContractPhase::Prep||Id>ContractMatch::PrimaryMax)return false;
    const int T=FMath::Clamp(P->Team,0,1);if(!Budgets[T].Change(ContractMatch::WeaponPrice(P->RoundPrimary),ContractMatch::WeaponPrice(Id))){Feedback(P->GetController(),TEXT("Crew bank cannot cover that weapon"));return false;}
    P->ApplyRoundWeapon(Id);if(auto* PS=P->GetPlayerState<AContractPlayerState>())PS->PreferredWeapon=Id;UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET purchase team=%d weapon=%d bank=%d"),T,int(Id),Budgets[T].bank);SyncTeams();return true;
}
bool AContractGameMode::BuyArmour(AContractCharacter* P){
    if(!ContractMatch::Format(bDuel).shopping)return false;
    auto* GS=GetGameState<AContractState>();if(!P||!P->IsAlive()||!GS||GS->Phase!=EContractPhase::Prep)return false;
    auto& B=Budgets[FMath::Clamp(P->Team,0,1)];const bool Has=P->Armour>0;
    if(!B.Change(Has?ContractMatch::ArmourPrice:0,Has?0:ContractMatch::ArmourPrice)){Feedback(P->GetController(),TEXT("Not enough crew funds for armour"));return false;}
    P->Armour=Has?0:ContractCombat::VestCapacity;P->bHelmet=!Has;P->OnRep_Helmet();P->ForceNetUpdate();SyncTeams();return true;
}
bool AContractGameMode::BuyGrenade(AContractCharacter* P,uint8 Id){
    if(!ContractMatch::Format(bDuel).shopping)return false;
    auto* GS=GetGameState<AContractState>();if(!P||!P->IsAlive()||Id>2||!GS||GS->Phase!=EContractPhase::Prep)return false;
    auto& B=Budgets[FMath::Clamp(P->Team,0,1)];const bool Has=P->GrenadeCount(Id)>0;
    if(!B.Change(Has?ContractMatch::GrenadePrice(Id):0,Has?0:ContractMatch::GrenadePrice(Id))){Feedback(P->GetController(),TEXT("Not enough crew funds for utility"));return false;}
    P->SetGrenadeCount(Id,Has?0:1);SyncTeams();return true;
}
void AContractGameMode::ChooseOrg(AContractController* PC,uint8 Id){
    auto* GS=GetGameState<AContractState>();auto* PS=PC?PC->GetPlayerState<AContractPlayerState>():nullptr;
    if(bDuel||!PS||!GS||GS->Phase!=EContractPhase::Prep||Id>3)return;
    if(!PS->bCaptain){Feedback(PC,TEXT("Crew captain selects the Org contract"));return;}
    if(!ContractMatch::CanHire(Id,PS->TeamSize)){Feedback(PC,TEXT("Sixth Man needs at least two crew members"));return;}
    if(!Budgets[FMath::Clamp(PS->Team,0,1)].ChooseOrg(Id)){Feedback(PC,TEXT("Insufficient crew bank"));return;}UE_LOG(LogTemp,Display,TEXT("CONTRACT_NET org team=%d choice=%d bank=%d"),PS->Team,int(Id),Budgets[FMath::Clamp(PS->Team,0,1)].bank);SyncTeams();
}
void AContractGameMode::ActivateOrg(AContractController* PC){
    auto* GS=GetGameState<AContractState>();auto* PS=PC?PC->GetPlayerState<AContractPlayerState>():nullptr;
    if(!PS||!GS||GS->Phase!=EContractPhase::Live)return;
    if(!PS->bCaptain){Feedback(PC,TEXT("Crew captain triggers prepaid services"));return;}
    int T=FMath::Clamp(PS->Team,0,1);auto& B=Budgets[T];const uint8 Id=B.org;
    if(Id==1){Feedback(PC,TEXT("Sixth Man automatically deploys after an eligible loss"));return;}
    if(!B.Activate(Id)){Feedback(PC,TEXT("No unused prepaid service"));return;}
    Notice(Id==2?TEXT("RECON SCAN IMMINENT"):TEXT("FACILITY POWER CUT IMMINENT"),3);
    GetWorldTimerManager().SetTimer(ServiceTimer[T],FTimerDelegate::CreateUObject(this,&AContractGameMode::ExecuteService,T,Id),2.f,false);SyncTeams();
}
void AContractGameMode::ExecuteService(int32 Team,uint8 Id){
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live)return;
    if(Id==3){GS->SetBlackout(8);Notice(TEXT("SABOTAGE — circuit lighting offline"),8);return;}
    int Count[2]={0,0};if(bTakeover)for(TActorIterator<AContractCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&It->Team!=Team){
        const float A=(It->GetActorLocation()-GS->SiteA).SizeSquared2D(),B=(It->GetActorLocation()-GS->SiteB).SizeSquared2D();
        if(FMath::Min(A,B)<FMath::Square(950.f))++Count[A<=B?0:1];
    }
    for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=It->Get())if(auto* PS=PC->GetPlayerState<AContractPlayerState>();PS&&PS->Team==Team){PS->IntelA=Count[0];PS->IntelB=Count[1];PS->IntelSeconds=5;PS->ForceNetUpdate();}
}
void AContractGameMode::OnEliminated(AContractCharacter* Victim,AController* Killer){
    if(auto* PS=Victim->GetPlayerState<AContractPlayerState>())++PS->Deaths;
    if(Killer&&Killer!=Victim->GetController())if(auto* PS=Killer->GetPlayerState<AContractPlayerState>())++PS->Kills;
    if(bPractice){if(auto* C=Victim->GetController()){C->UnPossess();Victim->Destroy();RestartPlayer(C);}return;}
    auto* GS=GetGameState<AContractState>();if(!GS||GS->Phase!=EContractPhase::Live)return;
    ReleaseDevice(Victim);
    const auto* Down=Victim->GetPlayerState<AContractPlayerState>();
    const auto* Scorer=Killer?Killer->GetPlayerState<AContractPlayerState>():nullptr;
    if(Down)GS->MulticastElimination(Scorer?Scorer->GetPlayerName():TEXT("WORLD"),Down->GetPlayerName(),Scorer?Scorer->Team:-1,Victim->LastSource,Victim->bLastHead);
    const int T=FMath::Clamp(Victim->Team,0,1);CountAlive();EvaluateWipe();if(GS->Phase!=EContractPhase::Live)return;
    if(AController* PC=Victim->GetController();PC&&Budgets[T].Activate(1)){
        PendingMerc[T]=PC;Notice(T==0?TEXT("BLUE — Sixth Man inbound in 6s"):TEXT("ORANGE — Sixth Man inbound in 6s"),6);
        GetWorldTimerManager().SetTimer(MercTimer[T],FTimerDelegate::CreateUObject(this,&AContractGameMode::DeployMerc,T),6.f,false);SyncTeams();
    }
}
void AContractGameMode::DeployMerc(int32 T){
    auto* GS=GetGameState<AContractState>();auto* PC=PendingMerc[T].Get();PendingMerc[T].Reset();
    if(!GS||GS->Phase!=EContractPhase::Live||!PC)return;
    if(auto* P=Cast<AContractCharacter>(PC->GetPawn());P&&P->IsAlive())return;
    if(PC->GetPawn())PC->UnPossess();
    InitPlayer(PC,false);CountAlive();Notice(T==0?TEXT("BLUE — Sixth Man deployed"):TEXT("ORANGE — Sixth Man deployed"),4);
}

// Only launched explicitly by Tools/VerifyLocal.ps1 in a standalone game
// window or loopback host. No console command channel or desktop capture.
void AContractController::TickValidation(){
#if !UE_BUILD_SHIPPING
    const float Now=GetWorld()->GetTimeSeconds();
    if(ValidationStep<0||Now<ValidationNext||FScreenshotRequest::IsScreenshotRequested())return;
    auto Capture=[this,Now](const TCHAR* Label){
        const FString File=FPaths::Combine(ValidationDir,FString(Label)+TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(File,true,false,false);
        UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA capture=%s"),Label);
        ValidationNext=Now+1.5f;
        ++ValidationStep;
    };
    if(GetWorld()->GetMapName().Contains(TEXT("Contract_Menu"))){
        if(ValidationStep==0&&FrontEndWidget.IsValid())Capture(TEXT("menu"));
        else if(ValidationStep==1||ValidationStep==3){MenuPage=ValidationStep==1?1:2;ValidationNext=Now+.4f;++ValidationStep;}
        else if(ValidationStep==2||ValidationStep==4)Capture(MenuPage==1?TEXT("menu-how"):TEXT("menu-credits"));
        else if(ValidationStep==5){ToggleSettings();ValidationNext=Now+.4f;++ValidationStep;}
        else if(ValidationStep==6&&bSettingsOpen){Capture(TEXT("settings"));ValidationStep=-1;}
        return;
    }
    auto* Operator=Cast<AContractCharacter>(GetPawn());
    auto* MatchState=GetWorld()->GetGameState<AContractState>();
    if(!Operator||!MatchState)return;
    if(GetNetMode()==NM_Standalone&&MatchState->bTakeover&&ValidationStep>=3){
        if(ValidationStep==4){Capture(TEXT("bot-fall"));ValidationStep=-1;return;}
        for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
            if(!It->HasSettledBody())continue;
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>();
            if(!Camera)return;
            const FVector At=It->GetActorLocation()-FVector(0,0,65);
            Camera->SetActorLocationAndRotation(At+FVector(0,0,210),FRotator(-90,0,0));
            ApplyExposure(Camera->GetCameraComponent());
            SetViewTarget(Camera);
            UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA casualty settled visible nonblocking"));
            ++ValidationStep;ValidationNext=Now+.2f;return;
        }
        return;
    }
    if(!Operator->IsAlive())return;
    if(GetNetMode()==NM_Standalone&&MatchState->bTakeover){
        if(ValidationStep==0&&MatchState->Phase==EContractPhase::Prep&&MatchState->BlueAlive==5&&
            MatchState->OrangeAlive==5&&MatchState->PlayerArray.Num()==10){
            Operator->RequestLoadout(2);Operator->RequestArmour();
            ValidationNext=Now+.5f;++ValidationStep;
        }else if(ValidationStep==1&&Operator->WeaponIndex==2&&Operator->bHelmet&&Operator->Armour==ContractCombat::VestCapacity){
            Capture(TEXT("bot-buy"));
            StartPrivate();
        }else if(ValidationStep==2&&MatchState->Phase==EContractPhase::Live){
            int32 Moving=0,Attempts=0,Hits=0;
            for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
                if(!Cast<AContractBot>(It->GetController()))continue;
                if(FMath::Abs(It->GetActorLocation().X)<2300.f)++Moving;
                Attempts+=It->Attempts; Hits+=It->ConfirmedHits;
            }
            if(Moving>=4&&Attempts>0&&Hits>0){
                UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA bots advanced and hit"));
                Capture(TEXT("bot-live"));
            }
        }
        return;
    }
    if(GetNetMode()==NM_ListenServer&&MatchState->bRifleDuel){
        if(ValidationStep==0&&MatchState->Phase==EContractPhase::Waiting&&MatchState->PlayerArray.Num()==2)
            Capture(TEXT("duel-room"));
        if(ValidationStep==1&&MatchState->Phase==EContractPhase::Live&&Operator->CanAct()&&SmokeRound==1)
            Capture(TEXT("duel-west"));
        if(ValidationStep==2&&MatchState->Phase==EContractPhase::Live&&SmokeRound==1&&DuelStep==3)
            Capture(TEXT("duel-contact"));
        if(ValidationStep==3&&MatchState->Phase==EContractPhase::Settlement&&MatchState->Round==1)
            Capture(TEXT("duel-report"));
        if(ValidationStep==4&&MatchState->Phase==EContractPhase::Live&&Operator->CanAct()&&SmokeRound==2){
            Capture(TEXT("duel-east"));ValidationStep=-1;
        }
        return;
    }
    if(GetNetMode()==NM_ListenServer&&MatchState->bTakeover){
        if(ValidationStep==0&&MatchState->Phase==EContractPhase::Waiting&&MatchState->PlayerArray.Num()==2)
            Capture(TEXT("lobby"));
        if(ValidationStep==1&&MatchState->Phase==EContractPhase::Prep
            &&Operator->RoundPrimary==1&&Operator->bFrozen)Capture(TEXT("buy"));
        if(ValidationStep==2&&MatchState->Phase==EContractPhase::Live
            &&Operator->CanAct()&&MatchState->Seconds<=ContractMatch::LiveSeconds-2){
            Capture(TEXT("live"));ValidationStep=-1;
        }
        return;
    }
    if(GetNetMode()!=NM_Standalone||!GetWorld()->GetMapName().Contains(TEXT("MovementLab"))
        ||MatchState->Phase!=EContractPhase::Practice||!Operator->CanAct())return;
    constexpr int32 Count=ContractMatch::WeaponCount;
    if(ValidationStep<Count*2){
        const int32 Id=ValidationStep/2;
        if(ValidationStep%2==0){
            Operator->RequestLoadout(Id);
            ++ValidationStep;ValidationNext=Now+1.f;return;
        }
        auto* ViewMesh=Operator->ViewWeapon.Get();
        const UStaticMesh* Mesh=ViewMesh?ViewMesh->GetStaticMesh():nullptr;
        if(Operator->WeaponIndex!=Id||!Mesh||!ViewMesh->IsVisible()||
            !Mesh->GetPathName().StartsWith(TEXT("/Game/ContractArtV2/Weapons/"))){
            UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA invalid viewmodel index=%d"),Id);
            ValidationStep=-1;return;
        }
        const TCHAR* Names[]={TEXT("pistol"),TEXT("smg"),TEXT("rifle"),TEXT("heavy"),TEXT("marksman"),TEXT("knife")};
        Capture(Names[Id]);return;
    }
    switch(ValidationStep-Count*2){
        case 0:
            Operator->RequestLoadout(2);ValidationNext=Now+1.f;++ValidationStep;break;
        case 1:
            if(Operator->WeaponIndex!=2||Operator->Ammo<=0)return;
            SetControlRotation(FRotator::ZeroRotator);
            ValidationTarget=GetWorld()->SpawnActor<AContractTarget>(Operator->GetPawnViewLocation()+FVector(450,0,0),FRotator::ZeroRotator);
            if(!ValidationTarget.IsValid()){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA failed to spawn range target"));ValidationStep=-1;return;
            }
            ValidationReserve=Operator->Reserve;
            ValidationAmmo=Operator->Ammo;Operator->TestTriggerTap();
            ValidationNext=Now+.6f;++ValidationStep;break;
        case 2:
            if(Operator->Ammo!=ValidationAmmo-1||Operator->ConfirmedHits!=1||Operator->DamageDealt<=0.f||!ValidationTarget.IsValid()||ValidationTarget->Health>=100.f){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA rifle shot failed"));
                ValidationStep=-1;return;
            }
            ValidationTarget->Destroy();ValidationTarget.Reset();
            ValidationStart=Operator->GetActorLocation();++ValidationStep;break;
        case 3:
            if(Operator->GetActorLocation().X-ValidationStart.X<100.f){
                Operator->AddMovementInput(FVector::ForwardVector,1.f);return;
            }
            UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA shot=1 moved=100"));
            Capture(TEXT("after-shot"));break;
        case 4:
            Operator->TestReload();
            ValidationNext=Now+.9f;++ValidationStep;break;
        case 5:
            if(!Operator->bReloading){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA reload did not start"));ValidationStep=-1;return;
            }
            Capture(TEXT("reload"));break;
        case 6:
            if(Operator->bReloading)return;
            if(Operator->Ammo!=ValidationAmmo||Operator->Reserve!=ValidationReserve-1){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA reload inventory mismatch"));ValidationStep=-1;return;
            }
            SetControlRotation(FRotator(-5,0,0));
            Operator->RequestUtility(2);
            ValidationNext=Now+2.25f;++ValidationStep;break;
        case 7:
            for(TActorIterator<AContractGrenade> It(GetWorld());It;++It){
                if(It->GetInstigator()==Operator&&It->Type==2&&It->bDetonated){
                    UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA target=hit reload=verified smoke=detonated"));
                    Capture(TEXT("smoke"));return;
                }
            }
            UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA no detonated smoke from practice throw"));
            ValidationStep=-1;break;
        case 8:
            Operator->PracticeRange();
            ValidationNext=Now+1.f;++ValidationStep;break;
        case 9:
            if(Operator->PracticeLane!=2||Operator->Attempts!=0||
                FVector::Dist2D(Operator->GetActorLocation(),FVector(2970,1320,94))>5.f){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA range reset failed"));ValidationStep=-1;return;
            }
            SetControlRotation(FRotator::ZeroRotator);
            Operator->TestTriggerTap();ValidationNext=Now+.35f;++ValidationStep;break;
        case 10:
            if(Operator->RangeTrial.cleared!=1||Operator->HeadHits!=1||Operator->RangeTrial.shots!=1){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA centre target headshot failed"));ValidationStep=-1;return;
            }
            UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA range head=1 cleared=1"));
            Capture(TEXT("range"));break;
        case 11:
            Operator->PracticeDamage();ValidationNext=Now+.075f;++ValidationStep;break;
        case 12:
            if(Operator->Health!=62||Incoming.recent[0].sector!=0||Incoming.total!=38||!HurtSound){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA incoming body feedback failed"));ValidationStep=-1;return;
            }
            Capture(TEXT("incoming"));break;
        case 13:
            Operator->PracticeDamage();ValidationNext=Now+.075f;++ValidationStep;break;
        case 14:
            if(Operator->bHelmet||!Operator->bHelmetBroken||!Incoming.recent[0].shell||
                Incoming.recent[0].sector!=2||Incoming.total!=58||!ShellSound){
                UE_LOG(LogTemp,Error,TEXT("CONTRACT_QA incoming shell feedback failed"));ValidationStep=-1;return;
            }
            UE_LOG(LogTemp,Display,TEXT("CONTRACT_QA incoming body=front helmet=right"));
            Capture(TEXT("helmet"));ValidationStep=-1;break;
    }
#endif
}
