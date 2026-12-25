#include "ContractGame.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
void AContractController::ShowFrontEnd(){
    if(!GEngine||!GEngine->GameViewport||FrontEndWidget.IsValid())return;
    const FLinearColor Ground(.019f,.028f,.036f,1),Panel(.033f,.049f,.060f,1),Ice(.28f,.79f,.95f,1),Muted(.68f,.75f,.78f,1),Gold(.98f,.79f,.40f,1);
    const auto TitleFont=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),54);
    const auto BodyFont=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),17);
    const auto SmallFont=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),14);
    const FSlateBrush* Brush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    TWeakObjectPtr<AContractController> Weak(this);
    auto Go=[Weak](const TCHAR* Map,const TCHAR* Options){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(Map),true,Options);return FReply::Handled();};
    FrontEndWidget=SNew(SOverlay)
    +SOverlay::Slot()[SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ground)]
    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(55,44))[
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("CONTRACT"))).Font(TitleFont).ColorAndOpacity(FLinearColor::White)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)[SNew(STextBlock).Text(FText::FromString(TEXT("PRIVATE PLAYTEST    /    0.9.0"))).Font(BodyFont).ColorAndOpacity(Ice)]
    ]
    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[
        SNew(SBox).WidthOverride(520)[
            SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Panel).Padding(28)[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(STextBlock).Text(FText::FromString(TEXT("DEPLOY"))).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),24)).ColorAndOpacity(Gold)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("PLAY CONTRACT VS BOTS    /    5 v 5")))
                    .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Operator/Maps/Operator_Arena")),true,FString::Printf(TEXT("Bots=%d"),C->BotLevel));return FReply::Handled();})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[SNew(SButton).ContentPadding(FMargin(14,11)).Text(FText::FromString(TEXT("HOST CONTRACT"))).OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Operator/Maps/Operator_Arena")),true,FString::Printf(TEXT("listen?Bots=%d"),C->BotLevel));return FReply::Handled();})]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[SNew(SButton).ContentPadding(FMargin(14,11)).Text(FText::FromString(TEXT("FIRING RANGE"))).OnClicked_Lambda([Go](){return Go(TEXT("/Game/Operator/Maps/Operator_Range"),TEXT(""));})]
                ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[SNew(STextBlock).Text(FText::FromString(TEXT("OLDER MODES"))).Font(SmallFont).ColorAndOpacity(Muted)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)[SNew(SButton).ContentPadding(FMargin(12,9))
                    .Text_Lambda([Weak](){return FText::FromString(Weak.IsValid()&&Weak->bClassicControl?
                        TEXT("MODE    /    CONTROL     •     Hold a site for 12s    >"):
                        TEXT("MODE    /    BREACH     •     Arm or defuse with E    >"));})
                    .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())C->bClassicControl=!C->bClassicControl;return FReply::Handled();})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[SNew(SButton).ContentPadding(FMargin(14,12))
                        .Text(FText::FromString(TEXT("PLAY VS BOTS    /    5 v 5")))
                        .OnClicked_Lambda([Weak](){
                            if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Maps/Takeover_Depot_Art")),true,FString::Printf(TEXT("Bots=%d%s"),C->BotLevel,C->bClassicControl?TEXT("?Control=1"):TEXT("")));
                            return FReply::Handled();
                        })]
                    +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[SNew(SButton).ContentPadding(FMargin(12,12))
                        .Text_Lambda([Weak](){const int32 Level=Weak.IsValid()?Weak->BotLevel:2;
                            return FText::FromString(Level==1?TEXT("EASY  >"):Level==3?TEXT("HARD  >"):TEXT("NORMAL  >"));})
                        .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())C->BotLevel=C->BotLevel%3+1;return FReply::Handled();})]
                ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("PRACTICE   /   MOVEMENT & WEAPONS"))).OnClicked_Lambda([Go](){return Go(TEXT("/Game/Maps/MovementLab_Art"),TEXT(""));})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("HOST RIFLE DUEL   /   1 v 1"))).OnClicked_Lambda([Go](){return Go(TEXT("/Game/Maps/RifleDuel_Pressroom_Art"),TEXT("listen"));})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("HOST SELECTED MODE   /   5 v 5"))).OnClicked_Lambda([Go,Weak](){return Go(TEXT("/Game/Maps/Takeover_Depot_Art"),Weak.IsValid()&&Weak->bClassicControl?TEXT("listen?Control=1"):TEXT("listen"));})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[SNew(STextBlock).Text(FText::FromString(TEXT("HOST ADDRESS / PORT"))).Font(SmallFont).ColorAndOpacity(Muted)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(JoinAddress,SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1:7777"))).Font(BodyFont)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("JOIN MATCH"))).OnClicked_Lambda([Weak](){
                    auto* C=Weak.Get();if(!C||!C->JoinAddress.IsValid())return FReply::Handled();
                    const FString Address=C->JoinAddress->GetText().ToString().TrimStartAndEnd();bool Valid=!Address.IsEmpty()&&Address.Len()<=128;
                    for(TCHAR Ch:Address)if(!(FChar::IsAlnum(Ch)||Ch==TEXT('.')||Ch==TEXT(':')||Ch==TEXT('-')||Ch==TEXT('[')||Ch==TEXT(']'))){Valid=false;break;}
                    if(!Valid){C->MenuError=TEXT("Enter a hostname or IP address and port.");return FReply::Handled();}
                    C->MenuError=TEXT("Connecting...");C->ClientTravel(Address,TRAVEL_Absolute);return FReply::Handled();
                })]
                +SVerticalBox::Slot().AutoHeight().Padding(0,2,0,9)[SNew(STextBlock).Text_Lambda([Weak](){auto* C=Weak.Get();return C?FText::FromString(C->MenuError):FText::GetEmpty();}).ColorAndOpacity(Gold).Font(SmallFont)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SButton).ContentPadding(FMargin(14,9)).Text(FText::FromString(TEXT("SETTINGS   /   DISPLAY & CONTROLS"))).OnClicked_Lambda([Weak](){
                    if(auto* C=Weak.Get())C->ToggleSettings();
                    return FReply::Handled();
                })]
                +SVerticalBox::Slot().AutoHeight()[SNew(SButton).ContentPadding(FMargin(14,9)).Text(FText::FromString(TEXT("EXIT"))).OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())UKismetSystemLibrary::QuitGame(C,C,EQuitPreference::Quit,false);return FReply::Handled();})]
            ]
        ]
    ];
    GEngine->GameViewport->AddViewportWidgetContent(FrontEndWidget.ToSharedRef(),100);
    bShowMouseCursor=true;FInputModeUIOnly Mode;Mode.SetWidgetToFocus(JoinAddress);SetInputMode(Mode);
}
void AContractController::RemoveFrontEnd(){
    if(FrontEndWidget.IsValid()&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(FrontEndWidget.ToSharedRef());
    FrontEndWidget.Reset();JoinAddress.Reset();
}
void AContractController::EndPlay(const EEndPlayReason::Type Reason){RemoveFrontEnd();Super::EndPlay(Reason);}
void AContractController::ReturnToMenu(){if(IsLocalController())UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Contract_Menu")));}
