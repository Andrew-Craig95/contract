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
#include "Widgets/Layout/SScaleBox.h"
#include "Brushes/SlateColorBrush.h"

namespace {
const FButtonStyle* MenuStyle(bool Primary)
{
    static const FButtonStyle Main = FButtonStyle()
        .SetNormal(FSlateColorBrush(FLinearColor(.97f,.52f,.135f)))
        .SetHovered(FSlateColorBrush(FLinearColor(1.f,.71f,.29f)))
        .SetPressed(FSlateColorBrush(FLinearColor(.82f,.39f,.095f)));
    static const FButtonStyle Other = FButtonStyle()
        .SetNormal(FSlateColorBrush(FLinearColor(.037f,.075f,.092f)))
        .SetHovered(FSlateColorBrush(FLinearColor(.067f,.16f,.185f)))
        .SetPressed(FSlateColorBrush(FLinearColor(.03f,.12f,.13f)));
    return Primary ? &Main : &Other;
}
}

void AContractController::ShowFrontEnd(){
    if(!GEngine||!GEngine->GameViewport||FrontEndWidget.IsValid())return;
    const FLinearColor Ground(.008f,.019f,.027f,.962f),Mint(.27f,.86f,.79f),Muted(.61f,.73f,.75f),Gold(.99f,.62f,.21f);
    const auto Bold=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),14);
    const auto Small=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),12);
    const FSlateBrush* Brush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    TWeakObjectPtr<AContractController> Weak(this);
    auto MatchMap=[Weak](){
        return Weak.IsValid()&&Weak->bDepotSelected?TEXT("/Game/Maps/Takeover_Depot_Art"):TEXT("/Game/Maps/Takeover_Cala_Art");
    };
    auto Launch=[Weak,MatchMap](bool Bots){
        if(auto* C=Weak.Get()){
            FString Options=Bots?FString::Printf(TEXT("Bots=%d"),C->BotLevel):FString(TEXT("listen"));
            if(C->bClassicControl)Options+=TEXT("?Control=1");
            UGameplayStatics::OpenLevel(C,FName(MatchMap()),true,Options);
        }
        return FReply::Handled();
    };
    auto Action=[Bold](const TCHAR* Text,FOnClicked OnClick,bool Primary=false){
        return SNew(SButton).ButtonStyle(MenuStyle(Primary)).OnClicked(OnClick)
            .HAlign(HAlign_Center).ContentPadding(FMargin(13,12))
            [SNew(STextBlock).Font(Bold).Text(FText::FromString(Text))
                .ColorAndOpacity(Primary?FLinearColor(.008f,.019f,.027f):FLinearColor::White)];
    };
    auto Join=[Weak](){
        auto* C=Weak.Get();
        if(!C||!C->JoinAddress.IsValid())return FReply::Handled();
        const FString Address=C->JoinAddress->GetText().ToString().TrimStartAndEnd();
        bool Valid=!Address.IsEmpty()&&Address.Len()<=128;
        for(TCHAR Ch:Address){
            if(!(FChar::IsAlnum(Ch)||Ch==TEXT('.')||Ch==TEXT(':')||Ch==TEXT('-')||Ch==TEXT('[')||Ch==TEXT(']'))){
                Valid=false;
                break;
            }
        }
        if(!Valid){C->MenuError=TEXT("Enter a hostname or IP address and port.");return FReply::Handled();}
        C->MenuError=TEXT("Connecting...");
        C->ClientTravel(Address,TRAVEL_Absolute);
        return FReply::Handled();
    };
    auto Choices=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[
            SNew(STextBlock).Font(Bold).ColorAndOpacity(Mint)
                .Text(FText::FromString(TEXT("PRIVATE PLAYTEST     /     0.9.0")))
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,17)[
            SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),47))
                .ColorAndOpacity(FLinearColor::White).Text(FText::FromString(TEXT("CONTRACT")))
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[
                SNew(SButton).ButtonStyle(MenuStyle(false)).ContentPadding(FMargin(13))
                    .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())C->bDepotSelected=!C->bDepotSelected;return FReply::Handled();})
                [SNew(STextBlock).Font(Bold).ColorAndOpacity(Mint)
                    .Text_Lambda([Weak](){return FText::FromString(Weak.IsValid()&&Weak->bDepotSelected?TEXT("MAP    DEPOT    >"):TEXT("MAP    CALA    >"));})]
            ]
            +SHorizontalBox::Slot().FillWidth(1.12f).Padding(7,0,0,0)[
                SNew(SButton).ButtonStyle(MenuStyle(false)).ContentPadding(FMargin(13))
                    .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())C->bClassicControl=!C->bClassicControl;return FReply::Handled();})
                [SNew(STextBlock).Font(Bold).ColorAndOpacity(Mint)
                    .Text_Lambda([Weak](){return FText::FromString(Weak.IsValid()&&Weak->bClassicControl?TEXT("MODE   CONTROL   >"):TEXT("MODE   BREACH   >"));})]
            ]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,22)[
            SNew(STextBlock).Font(Small).ColorAndOpacity(Muted).Text_Lambda([Weak](){
                return FText::FromString(Weak.IsValid()&&Weak->bClassicControl?
                    TEXT("Hold A or B uncontested for 12 seconds."):TEXT("Hold E to arm or defuse. The charge lasts 35 seconds."));})
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[
                Action(TEXT("PLAY VS BOTS    /    5v5"),FOnClicked::CreateLambda([Launch](){return Launch(true);}),true)
            ]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0)[
                SNew(SBox).WidthOverride(128)[
                    SNew(SButton).ButtonStyle(MenuStyle(false)).ContentPadding(FMargin(12,12))
                        .OnClicked_Lambda([Weak](){if(auto* C=Weak.Get())C->BotLevel=C->BotLevel%3+1;return FReply::Handled();})
                    [SNew(STextBlock).Font(Bold).ColorAndOpacity(FLinearColor::White).Text_Lambda([Weak](){
                        const int32 Level=Weak.IsValid()?Weak->BotLevel:2;
                        return FText::FromString(Level==1?TEXT("EASY  >"):Level==3?TEXT("HARD  >"):TEXT("NORMAL  >"));})]
                ]
            ]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[
            Action(TEXT("HOST SELECTED MODE    /    5v5"),FOnClicked::CreateLambda([Launch](){return Launch(false);}))
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,25)[
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Action(TEXT("PRACTICE"),FOnClicked::CreateLambda([Weak](){
                if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Maps/MovementLab_Art")));
                return FReply::Handled();
            }))]
            +SHorizontalBox::Slot().FillWidth(1.55f).Padding(7,0,0,0)[Action(TEXT("HOST RIFLE DUEL   /   1v1"),FOnClicked::CreateLambda([Weak](){
                if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(TEXT("/Game/Maps/RifleDuel_Pressroom_Art")),true,TEXT("listen"));
                return FReply::Handled();
            }))]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[
            SNew(STextBlock).Text(FText::FromString(TEXT("PRIVATE SERVER    /    ADDRESS AND PORT"))).Font(Small).ColorAndOpacity(Muted)
        ]
        +SVerticalBox::Slot().AutoHeight()[
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(JoinAddress,SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1:7777"))).Font(Bold)]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0)[Action(TEXT("JOIN MATCH"),FOnClicked::CreateLambda(Join))]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,9)[
            SNew(STextBlock).Text_Lambda([Weak](){auto* C=Weak.Get();return C?FText::FromString(C->MenuError):FText::GetEmpty();}).ColorAndOpacity(Gold).Font(Small)
        ]
        +SVerticalBox::Slot().AutoHeight()[
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Action(TEXT("SETTINGS"),FOnClicked::CreateLambda([Weak](){
                if(auto* C=Weak.Get())C->ToggleSettings();
                return FReply::Handled();
            }))]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0)[Action(TEXT("EXIT"),FOnClicked::CreateLambda([Weak](){
                if(auto* C=Weak.Get())UKismetSystemLibrary::QuitGame(C,C,EQuitPreference::Quit,false);
                return FReply::Handled();
            }))]
        ];
    FrontEndWidget=SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[
        SNew(SBox).WidthOverride(1440).HeightOverride(810)[
            SNew(SOverlay)
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(52,0))[
                SNew(SBox).WidthOverride(521)[
                    SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ground).Padding(34)[Choices]
                ]
            ]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(52,50))[
                SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ground).Padding(FMargin(21,14))[
                    SNew(STextBlock).Font(Bold).ColorAndOpacity(Gold)
                        .Text(FText::FromString(TEXT("CALA     /     CLOCK SQUARE")))
                ]
            ]
        ]
    ];
    GEngine->GameViewport->AddViewportWidgetContent(FrontEndWidget.ToSharedRef(),100);
    bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(JoinAddress);
    SetInputMode(Mode);
}
void AContractController::RemoveFrontEnd(){
    if(FrontEndWidget.IsValid()&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(FrontEndWidget.ToSharedRef());
    FrontEndWidget.Reset();JoinAddress.Reset();
}
void AContractController::EndPlay(const EEndPlayReason::Type Reason){RemoveFrontEnd();Super::EndPlay(Reason);}
void AContractController::ReturnToMenu(){if(IsLocalController())UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Contract_Menu")));}
