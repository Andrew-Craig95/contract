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
    const FLinearColor Ground(.017f,.031f,.038f,1),Panel(.047f,.075f,.085f,1),Ice(.40f,.78f,.88f,1),Muted(.65f,.72f,.75f,1),Gold(.88f,.66f,.31f,1);
    const auto TitleFont=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),54);
    const auto BodyFont=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),17);
    const auto SmallFont=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),14);
    const FSlateBrush* Brush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    TWeakObjectPtr<AContractController> Weak(this);
    auto Go=[Weak](const TCHAR* Map,const TCHAR* Options){if(auto* C=Weak.Get())UGameplayStatics::OpenLevel(C,FName(Map),true,Options);return FReply::Handled();};
    FrontEndWidget=SNew(SOverlay)
    +SOverlay::Slot()[SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ground)]
    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(55,44))[
        SNew(STextBlock).Text(FText::FromString(TEXT("CONTRACT"))).Font(TitleFont).ColorAndOpacity(Ice)
    ]
    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[
        SNew(SBox).WidthOverride(520)[
            SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Panel).Padding(28)[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(STextBlock).Text(FText::FromString(TEXT("PRIVATE DEPLOYMENT"))).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),24)).ColorAndOpacity(Gold)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)[SNew(STextBlock).Text(FText::FromString(TEXT("5v5 / TAKEOVER / SHARED ECONOMY"))).Font(SmallFont).ColorAndOpacity(Muted)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("PRACTICE — movement, weapons and utility"))).OnClicked_Lambda([Go](){return Go(TEXT("/Game/Maps/MovementLab_Industry"),TEXT(""));})]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)[SNew(SButton).ContentPadding(FMargin(14,13)).Text(FText::FromString(TEXT("HOST PRIVATE TAKEOVER — up to 10 players"))).OnClicked_Lambda([Go](){return Go(TEXT("/Game/Maps/Takeover_Depot"),TEXT("listen"));})]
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
