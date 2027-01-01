#include "ContractGame.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "../Operator/OperatorArmory.h"
#include "../Operator/OperatorCharacter.h"
#include "../Operator/OperatorGun.h"
#include "Brushes/SlateColorBrush.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
namespace {
const FLinearColor Night(.006f,.009f,.014f,1),Raised(.030f,.042f,.054f,1),Lit(.075f,.105f,.135f,1),Ice(.28f,.62f,1.f,1),Muted(.60f,.67f,.72f,1),Gold(1.f,.74f,.26f,1),White(.95f,.97f,1,1);
/** The same letters as the rest of the game. */
FSlateFontInfo Letters(float Size,bool bBold=true){
    static TSharedPtr<FStandaloneCompositeFont> Faces[2];
    if(!Faces[bBold])Faces[bBold]=MakeShared<FStandaloneCompositeFont>(NAME_None,FPaths::ProjectContentDir()/(bBold?TEXT("Operator/Fonts/BarlowCondensed-SemiBold.ttf"):TEXT("Operator/Fonts/BarlowCondensed-Medium.ttf")),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    return FSlateFontInfo(Faces[bBold],Size);
}
const FButtonStyle& Face(bool bMain){
    static const auto Make=[](const FLinearColor& Rest,const FLinearColor& Over){return FButtonStyle().SetNormal(FSlateColorBrush(Rest)).SetHovered(FSlateColorBrush(Over)).SetPressed(FSlateColorBrush(Over*.8f)).SetNormalPadding(0).SetPressedPadding(FMargin(3,0,0,0));};
    static const FButtonStyle Plain=Make(Raised,Lit),Main=Make(Gold,FLinearColor(1,.84f,.45f,1));return bMain?Main:Plain;
}
const TCHAR* HowTo[][2]={
    {TEXT("5 against 5, first to 7 rounds"),TEXT("Sides swap after six. One life a round.")},
    {TEXT("Vote"),TEXT("Before each round your team picks a contract from one of four people. It sets a job at site A and a job at site B: steal a trophy, plant a bomb, hold a ring or keep a VIP alive. The easy one pays less than the hard one.")},
    {TEXT("Buy"),TEXT("Extras use the team bank. Press Y to approve a teammate's request or cancel your own. Split the rest evenly for guns, armour, grenades and kits.")},
    {TEXT("Attack"),TEXT("Finish either job, or take out all five defenders. The job pays far more. You never have to announce which site.")},
    {TEXT("Defend"),TEXT("Stop both jobs until time runs out. One site is strong and the other weak, and you know which. The attackers don't.")},
    {TEXT("Find things out"),TEXT("Neither side knows the other's contract. Terminals and the supply drop tell attackers more, and give away where they are.")},
    {TEXT("Shoot straight"),TEXT("Stop before you fire. Every gun has a recoil pattern you can learn. Shift walks silently. The firing range has them all.")}};
const TCHAR* Credits[][2]={
    {TEXT("Soldiers"),TEXT("\"SWAT operator\" and \"FSB Operator\" by Mateusz Woli\u0144ski (sketchfab.com/jeandiz), CC BY 4.0. Parts by ErhanMatur, Bzovius, SrGeneroso, shedmon, Albin and Mayess. Refitted to a new skeleton, guns removed.")},
    {TEXT("Guns, all CC BY 4.0, resized and with parts removed"),TEXT("G17 pistol by MarkkuK\nHeckler & Koch USP Pistol and USMC M40A5 Sniper by Urpo\nSig Sauer P250 by Ulrik Langvandsbr\u00e5ten (best3deu)\nRevolver .357 Magnum by Artem Goyko\nDesert Eagle by ELIZION\nMAC-10 by UnFy KilianZ\nUmp.45 by Rahul Kumar Dey (Elementbreeder)\nHK MP5 by quick_loop (so_O)\nModular P90 Tactical by doomsentinel\nH&K G36C SMG by Skylar (itsmeskylar)\nAK-47 and AR-15 style rifle by Mateusz Woli\u0144ski (jeandiz)\nFAL by Shorty_Digitan\nM249 light machine gun by AK (skaf13)\nM9 Bayonet by NeverSleep\nEvery model is on sketchfab.com under its author's name.")},
    {TEXT("Footsteps, CC BY 3.0, cut and levelled"),TEXT("footstep-concrete by swuing (freesound.org/people/swuing/sounds/38873)\nfboots on aluminum ladder 01 by Eelke (freesound.org/people/Eelke/sounds/462598)\nCut by congusbongus (opengameart.org/content/footsteps-on-different-surfaces)\nGravel Footsteps by Ali_6868, CC0")},
    {TEXT("Free for anyone to use, with thanks"),TEXT("Surfaces and props by Poly Haven. Models by Quaternius. Gun recordings from the Free Firearm Sound Library. Other sounds from OpenGameArt, among them 100 CC0 SFX and Fantozzi's footsteps.")},
    {TEXT("Letters"),TEXT("Barlow Condensed, SIL Open Font License 1.1.")},
    {TEXT("Licences"),TEXT("creativecommons.org/licenses/by/4.0\ncreativecommons.org/licenses/by/3.0\nopenfontlicense.org")},
    {TEXT("Unreal Engine"),TEXT("Contract uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal(R) Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.")}};
TSharedRef<SWidget> Pages(const TCHAR* (*Rows)[2],int32 Num){
    auto Box=SNew(SScrollBox);
    for(int32 I=0;I<Num;++I){
        Box->AddSlot().Padding(0,I?16:0,20,0)[SNew(STextBlock).Text(FText::FromString(Rows[I][0])).Font(Letters(21)).ColorAndOpacity(Gold)];
        Box->AddSlot().Padding(0,2,20,0)[SNew(STextBlock).Text(FText::FromString(Rows[I][1])).Font(Letters(18,false)).ColorAndOpacity(White).AutoWrapText(true)];
    }
    return Box;
}
}
/** One soldier of each team in front of a wall, behind the menu. */
void AContractController::SetMenuScene(){
    auto* W=GetWorld();if(!W||W->GetNetMode()==NM_DedicatedServer)return;
    for(TActorIterator<AOperatorCharacter> It(W);It;++It)return;
    bAutoManageActiveCameraTarget=false;
    const FVector At(0,0,4000);FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto Slab=[&](const TCHAR* Skin,const FVector& Where,const FVector& Size){
        auto* A=W->SpawnActor<AStaticMeshActor>(Where,FRotator::ZeroRotator,P);if(!A)return;auto* M=A->GetStaticMeshComponent();M->SetMobility(EComponentMobility::Movable);
        M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));A->SetActorScale3D(Size/100);
        if(auto* Look=LoadObject<UMaterialInterface>(nullptr,Skin))M->SetMaterial(0,Look);
    };
    Slab(TEXT("/Game/Operator/Scenery/Materials/M_Slab.M_Slab"),At+FVector(0,0,-10),FVector(3000,3000,20));
    Slab(TEXT("/Game/Operator/Scenery/Materials/M_Concrete.M_Concrete"),At+FVector(-420,0,300),FVector(20,3000,640));
    for(int32 T=0;T<2;++T){
        auto* C=W->SpawnActor<AOperatorCharacter>(AOperatorCharacter::StaticClass(),At+FVector(T?-45:0,T?-168:-52,95),FRotator(0,T?-9:26,0),P);if(!C)continue;
        C->GetCharacterMovement()->DisableMovement();C->SetTeam(T,0);C->Gun->Give(T?OperatorArmory::Ak:OperatorArmory::M4,OperatorArmory::Glock);C->GetMesh()->SetOverlayMaterial(nullptr);
    }
    auto Lamp=[&](const FVector& From,const FVector& To,float Bright,const FLinearColor& Tint,float Cone){
        auto* A=W->SpawnActor<ASpotLight>(From,(To-From).Rotation(),P);if(!A)return;auto* L=A->SpotLightComponent.Get();L->SetMobility(EComponentMobility::Movable);
        A->SetActorRotation((To-From).Rotation());   // The actor starts out turned to the floor.
        L->SetIntensityUnits(ELightUnits::Candelas);L->SetIntensity(Bright);L->SetLightColor(Tint);L->SetOuterConeAngle(Cone);L->SetInnerConeAngle(Cone*.5f);L->SetAttenuationRadius(1600);L->SetSourceRadius(12);
    };
    const FVector Chest=At+FVector(-20,-115,115);
    Lamp(At+FVector(330,140,300),Chest,240,FLinearColor(1,.90f,.78f),30);       // From the front.
    Lamp(At+FVector(-300,190,300),Chest,560,FLinearColor(.30f,.55f,1),34);     // Blue and orange along the edges, one a team.
    Lamp(At+FVector(-300,-420,300),Chest,560,FLinearColor(1,.45f,.14f),34);
    Lamp(At+FVector(-60,-115,560),At+FVector(-420,-115,130),30,FLinearColor(.55f,.70f,1),56);
    FTransform Eye(FRotator(-1,180,0),At+FVector(330,0,112));
    if(auto* Cam=W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),Eye,P)){
        auto* Lens=Cam->GetCameraComponent();Lens->SetFieldOfView(62);Lens->SetConstraintAspectRatio(false);auto& Look=Lens->PostProcessSettings;
        Look.bOverride_AutoExposureMethod=true;Look.AutoExposureMethod=AEM_Manual;Look.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Look.AutoExposureApplyPhysicalCameraExposure=false;Look.bOverride_AutoExposureBias=true;Look.AutoExposureBias=0;
        Look.bOverride_VignetteIntensity=true;Look.VignetteIntensity=.5f;SetViewTarget(Cam);
    }
}
void AContractController::ShowFrontEnd(){
    if(!GEngine||!GEngine->GameViewport||FrontEndWidget.IsValid())return;
    SetMenuScene();MenuPage=0;
    TWeakObjectPtr<AContractController> Weak(this);const FSlateBrush* Fill=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    auto Go=[Weak](const TCHAR* Map,const TCHAR* Options){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(Map),true,Options);return FReply::Handled();};
    auto Words=[](TAttribute<FText> Text,float Size,FLinearColor Tint,bool bBold=true){return SNew(STextBlock).Text(Text).Font(Letters(Size,bBold)).ColorAndOpacity(Tint);};
    auto Say=[](const TCHAR* V){return FText::FromString(V);};
    auto Press=[&](TAttribute<FText> Text,auto&& Do,bool bMain=false,float High=54,float Size=22){
        return SNew(SBox).HeightOverride(High)[SNew(SButton).ButtonStyle(&Face(bMain)).ContentPadding(FMargin(20,0)).HAlign(HAlign_Left).VAlign(VAlign_Center).OnClicked_Lambda(Do)
            [SNew(STextBlock).Text(Text).Font(Letters(Size)).ColorAndOpacity(bMain?Night:White)]];
    };
    auto Turn=[Weak](int32 To){return [Weak,To](){if(auto* C=Weak.Get())C->MenuPage=C->MenuPage==To?0:To;return FReply::Handled();};};
    auto Level=[Weak](){const int32 L=Weak.IsValid()?Weak->BotLevel:2;return FText::FromString(L==1?TEXT("Easy bots"):L==3?TEXT("Hard bots"):TEXT("Normal bots"));};
    auto Harder=[Weak](){if(auto* C=Weak.Get())C->BotLevel=C->BotLevel%3+1;return FReply::Handled();};
    auto Arena=[Weak](bool bHost){return [Weak,bHost](){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(C->MapPick==1?TEXT("/Game/Operator/Maps/Operator_Cala"):C->MapPick==2?TEXT("/Game/Operator/Maps/Operator_Arena"):TEXT("/Game/Operator/Maps/Operator_Customs")),true,FString::Printf(TEXT("%sBots=%d"),bHost?TEXT("listen?Lobby=1?"):TEXT(""),C->BotLevel));return FReply::Handled();};};
    auto Join=[Weak](){
        auto* C=Weak.Get();if(!C||!C->JoinAddress.IsValid())return FReply::Handled();
        const FString Address=C->JoinAddress->GetText().ToString().TrimStartAndEnd();bool Valid=!Address.IsEmpty()&&Address.Len()<=128;
        for(TCHAR Ch:Address)if(!(FChar::IsAlnum(Ch)||Ch==TEXT('.')||Ch==TEXT(':')||Ch==TEXT('-')||Ch==TEXT('[')||Ch==TEXT(']'))){Valid=false;break;}
        if(!Valid){C->MenuError=TEXT("Enter the host's name or IP address and port.");return FReply::Handled();}
        C->MenuError=TEXT("Connecting...");C->ClientTravel(Address,TRAVEL_Absolute);return FReply::Handled();
    };
    auto Older=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,16)[Words(Say(TEXT("From before the current game. Kept for comparison.")),18,Muted,false)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(TAttribute<FText>::CreateLambda([Weak](){return FText::FromString(Weak.IsValid()&&Weak->bClassicControl?TEXT("Mode: Control, hold a site for 12 seconds"):TEXT("Mode: Breach, arm or defuse with E"));}),[Weak](){if(auto* C=Weak.Get())C->bClassicControl=!C->bClassicControl;return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(Say(TEXT("Play this mode with bots")),[Weak](){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Maps/Takeover_Depot_Art")),true,FString::Printf(TEXT("Bots=%d%s"),C->BotLevel,C->bClassicControl?TEXT("?Control=1"):TEXT("")));return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(Say(TEXT("Host this mode")),[Go,Weak](){return Go(TEXT("/Game/Maps/Takeover_Depot_Art"),Weak.IsValid()&&Weak->bClassicControl?TEXT("listen?Control=1"):TEXT("listen"));})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(Say(TEXT("Host a rifle duel, 1 against 1")),[Go](){return Go(TEXT("/Game/Maps/RifleDuel_Pressroom_Art"),TEXT("listen"));})]
        +SVerticalBox::Slot().AutoHeight()[Press(Say(TEXT("Old movement and weapon practice")),[Go](){return Go(TEXT("/Game/Maps/MovementLab_Art"),TEXT(""));})];
    auto Sheet=[&](int32 Page,const TCHAR* Title,TSharedRef<SWidget> Body)->TSharedRef<SWidget>{
        return SNew(SBox).WidthOverride(760).Visibility_Lambda([Weak,Page](){return Weak.IsValid()&&Weak->MenuPage==Page?EVisibility::Visible:EVisibility::Collapsed;})[
            SNew(SBorder).BorderImage(Fill).BorderBackgroundColor(FLinearColor(Night.R,Night.G,Night.B,.94f)).Padding(FMargin(44,36))[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,22)[Words(Say(Title),40,White)]
                +SVerticalBox::Slot().FillHeight(1)[Body]]];
    };
    auto MapTab=[Weak,Say,Fill](int32 Index,const TCHAR* Title){
        auto Active=[Weak,Index](){return Weak.IsValid()&&Weak->MapPick==Index;};
        return SNew(SButton).ButtonStyle(&Face(false)).ContentPadding(0).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
            .OnClicked_Lambda([Weak,Index](){if(auto* C=Weak.Get())C->MapPick=Index;return FReply::Handled();})[
            SNew(SVerticalBox)
            +SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[
                SNew(STextBlock).Text(Say(Title)).Font(Letters(23)).ColorAndOpacity_Lambda([Active](){return FSlateColor(Active()?Gold:White);})]
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(4)[
                SNew(SBorder).BorderImage(Fill).Padding(0).BorderBackgroundColor_Lambda([Active](){return FSlateColor(Active()?Gold:FLinearColor::Transparent);})]]];
    };
    auto Brief=[Weak](){
        const int32 Pick=Weak.IsValid()?Weak->MapPick:0;
        return FText::FromString(Pick==1?TEXT("Port town   /   Check the upper windows before crossing."):
            Pick==2?TEXT("Compact arena   /   Expect contact early. Trade in pairs."):
            TEXT("Freight port   /   Control mid to cut off rotations."));
    };
    // Give the left rail and the optional sheet a common design size at every resolution.
    FrontEndWidget=SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Left).VAlign(VAlign_Center)[
        SNew(SBox).WidthOverride(1380).HeightOverride(1000)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(620)[
            SNew(SBorder).BorderImage(Fill).BorderBackgroundColor(FLinearColor(Night.R,Night.G,Night.B,.93f)).Padding(FMargin(52,38,52,32))[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[Words(Say(TEXT("5 V 5      /      FIRST TO SEVEN")),18,Gold)]
                +SVerticalBox::Slot().AutoHeight()[Words(Say(TEXT("CONTRACT")),86,White)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,34)[Words(Say(TEXT("Vote on the job. Split the bank. Win the round.")),21,Muted,false)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Words(Say(TEXT("LOCATION")),17,Muted)]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(56)[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[MapTab(0,TEXT("Customs"))]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(5,0)[MapTab(1,TEXT("Cala"))]
                    +SHorizontalBox::Slot().FillWidth(1)[MapTab(2,TEXT("Arena"))]]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,22)[Words(TAttribute<FText>::CreateLambda(Brief),17,Muted,false)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(Say(TEXT("PLAY WITH BOTS")),Arena(false),true,72,29)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,30)[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[Press(TAttribute<FText>::CreateLambda(Level),Harder)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Press(Say(TEXT("Firing range")),[Go](){return Go(TEXT("/Game/Operator/Maps/Operator_Range"),TEXT(""));})]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Words(Say(TEXT("PRIVATE MATCH")),17,Muted)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Press(Say(TEXT("Host a match for friends")),Arena(true))]
                +SVerticalBox::Slot().AutoHeight()[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[SNew(SBox).HeightOverride(54)[SNew(SBorder).BorderImage(Fill).BorderBackgroundColor(FLinearColor(.012f,.017f,.023f,1)).Padding(FMargin(18,0)).VAlign(VAlign_Center)[
                        SAssignNew(JoinAddress,SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1:7777"))).Font(Letters(21,false)).ForegroundColor(White).BackgroundColor(FLinearColor::Transparent)]]]
                    +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[Press(Say(TEXT("Join")),Join)]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,14)[SNew(STextBlock).Text_Lambda([Weak](){return Weak.IsValid()?FText::FromString(Weak->MenuError):FText::GetEmpty();}).ColorAndOpacity(Gold).Font(Letters(17,false))]
                +SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Bottom).Padding(0,0,0,6)[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[Press(Say(TEXT("How to play")),Turn(1))]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Press(Say(TEXT("Settings")),[Weak](){if(auto* C=Weak.Get())C->ToggleSettings();return FReply::Handled();})]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[Press(Say(TEXT("Older modes")),Turn(3))]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Press(Say(TEXT("Credits")),Turn(2))]]
                +SVerticalBox::Slot().AutoHeight()[Press(Say(TEXT("Exit")),[Weak](){if(auto* C=Weak.Get())UKismetSystemLibrary::QuitGame(C,C,EQuitPreference::Quit,false);return FReply::Handled();})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[Words(Say(TEXT("Private playtest 0.9.0")),17,Muted,false)]
            ]]]
        +SHorizontalBox::Slot().AutoWidth()[Sheet(1,TEXT("HOW TO PLAY"),Pages(HowTo,UE_ARRAY_COUNT(HowTo)))]
        +SHorizontalBox::Slot().AutoWidth()[Sheet(2,TEXT("CREDITS"),Pages(Credits,UE_ARRAY_COUNT(Credits)))]
        +SHorizontalBox::Slot().AutoWidth()[Sheet(3,TEXT("OLDER MODES"),Older)]]];
    GEngine->GameViewport->AddViewportWidgetContent(FrontEndWidget.ToSharedRef(),100);
    bShowMouseCursor=true;FInputModeUIOnly Mode;SetInputMode(Mode);
}
void AContractController::RemoveFrontEnd(){
    if(FrontEndWidget.IsValid()&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(FrontEndWidget.ToSharedRef());
    FrontEndWidget.Reset();JoinAddress.Reset();
}
void AContractController::EndPlay(const EEndPlayReason::Type Reason){RemoveFrontEnd();Super::EndPlay(Reason);}
void AContractController::ReturnToMenu(){if(IsLocalController())UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Contract_Menu")));}
