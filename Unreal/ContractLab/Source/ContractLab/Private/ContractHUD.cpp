#include "ContractHUD.h"
#include "ContractCharacter.h"
#include "ContractGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameUserSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
void AContractHUD::Label(const FString& V,float X,float Y,float Scale,FLinearColor C){
    DrawText(V,C,X,Y,GEngine->GetSmallFont(),Scale,false);
}
void AContractHUD::Rect(float X,float Y,float W,float H,FLinearColor C){DrawRect(C,X,Y,W,H);}
namespace {
const FLinearColor Ink(.025f,.04f,.052f,.92f),Ice(.35f,.78f,.93f),Orange(1.f,.54f,.25f),Muted(.66f,.72f,.76f),Gold(.98f,.76f,.34f),White(.91f,.94f,.94f);
const TCHAR* OrgName(int Id){switch(Id){case 1:return TEXT("VANGUARD / SIXTH MAN");case 2:return TEXT("SPECTRE / INTEL SWEEP");case 3:return TEXT("GRID / BLACKOUT");default:return TEXT("NONE / SAVE FUNDS");}}
const TCHAR* SiteStatus(int Id){switch(Id){case 1:return TEXT("TAKING");case 2:return TEXT("CONTESTED");case 3:return TEXT("PURGING");default:return TEXT("CLEAR");}}
}
void AContractHUD::DrawHUD(){
    Super::DrawHUD();if(!Canvas||!PlayerOwner||GetWorld()->GetMapName().Contains(TEXT("Contract_Menu")))return;
    const float W=Canvas->ClipX,H=Canvas->ClipY,MX=W*.5f,MY=H*.5f;
    auto* PC=Cast<AContractController>(PlayerOwner);auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());
    auto* GS=GetWorld()->GetGameState<AContractState>();auto* PS=PlayerOwner->GetPlayerState<AContractPlayerState>();
    const bool Match=GS&&GS->Phase!=EContractPhase::Practice;
    const bool Attack=PS&&GS&&PS->Team==GS->AttackTeam;
    if(PC&&PC->bSettingsOpen){DrawSettings(W,H);DrawFlashOverlay(W,H);return;}
    const float Window=FMath::Min(W,H)*.65f;
    if(P&&P->IsAlive()&&P->IsLocalScoped()){
        Rect(0,0,(W-Window)/2,H,FLinearColor::Black);Rect((W+Window)/2,0,(W-Window)/2,H,FLinearColor::Black);
        Rect((W-Window)/2,0,Window,(H-Window)/2,FLinearColor::Black);Rect((W-Window)/2,(H+Window)/2,Window,(H-Window)/2,FLinearColor::Black);
    }
    Label(FString::Printf(TEXT("%.0f FPS   F10 SETTINGS"),1.f/FMath::Max(GetWorld()->GetDeltaSeconds(),.001f)),W-234,15,.91f,Muted);
    if(GS){
        FString Phase=TEXT("MOVEMENT LAB");
        switch(GS->Phase){
        case EContractPhase::Waiting:Phase=TEXT("WAITING FOR OPPONENTS");break;
        case EContractPhase::Prep:Phase=TEXT("PROCUREMENT / PLAN");break;
        case EContractPhase::Live:Phase=GS->bTakeover?(Attack?TEXT("ATTACK / TAKE A SITE"):TEXT("DEFEND / HOLD BOTH SITES")):TEXT("ELIMINATION");break;
        case EContractPhase::Settlement:Phase=GS->Result<0?TEXT("DRAW"):GS->Result==0?TEXT("BLUE WINS"):TEXT("ORANGE WINS");break;
        case EContractPhase::MatchOver:Phase=GS->Result<0?TEXT("MATCH DRAW"):GS->Result==0?TEXT("BLUE WINS MATCH"):TEXT("ORANGE WINS MATCH");break;
        default:break;}
        Rect(MX-191,10,382,76,Ink);Rect(MX-191,10,382,3,PS&&PS->Team==1?Orange:Ice);Label(Phase,MX-176,20,1.08f,White);
        if(Match){
            Label(FString::Printf(TEXT("%d   [%d]"),GS->BlueScore,GS->BlueAlive),MX-172,45,1.48f,Ice);
            Label(FString::Printf(TEXT("%02d:%02d"),GS->Seconds/60,GS->Seconds%60),MX-31,43,1.55f,GS->bOvertime?Gold:White);
            Label(FString::Printf(TEXT("[%d]   %d"),GS->OrangeAlive,GS->OrangeScore),MX+91,45,1.48f,Orange);
            Label(FString::Printf(TEXT("ROUND %d / 12"),GS->Round),MX-49,67,.8f,Muted);
        }else Label(TEXT("1–5 WEAPONS   6 KNIFE   G/H/J UTILITY"),MX-177,49,.93f,Muted);
        if(GS->bTakeover&&GS->Phase==EContractPhase::Live){
            const int Values[]={GS->ProgressA,GS->ProgressB},States[]={GS->StatusA,GS->StatusB};const FVector Places[]={GS->SiteA,GS->SiteB};
            for(int I=0;I<2;++I){
                const float X=MX-191+I*195;Rect(X,94,187,46,Ink);
                Label(FString::Printf(TEXT("%s   %s   %d%%"),I==0?TEXT("A"):TEXT("B"),SiteStatus(States[I]),Values[I]),X+8,100,.89f,White);
                Rect(X+8,126,171,5,FLinearColor(.17f,.24f,.27f));Rect(X+8,126,171*Values[I]/100.f,5,States[I]==2?Gold:Ice);
                if(P&&P->IsAlive()){
                    FVector2D Screen;if(PlayerOwner->ProjectWorldLocationToScreen(Places[I]+FVector(0,0,100),Screen,true)&&Screen.X>45&&Screen.X<W-100&&Screen.Y>150&&Screen.Y<H-120){
                        Rect(Screen.X-29,Screen.Y-17,58,32,FLinearColor(.02f,.03f,.04f,.72f));Label(FString::Printf(TEXT("%s %dm"),I==0?TEXT("A"):TEXT("B"),FMath::RoundToInt(FVector::Distance(P->GetActorLocation(),Places[I])/100.f)),Screen.X-23,Screen.Y-10,.95f,Gold);
                    }
                }
            }
        }
        if(GS->NoticeSeconds>0&&!GS->Notice.IsEmpty()){Rect(MX-220,148,440,27,Ink);Label(GS->Notice,MX-210,153,.95f,Gold);}
        if(GS->Phase==EContractPhase::Waiting){Rect(MX-210,MY-55,420,110,Ink);Label(TEXT("PRIVATE MATCH / WAITING"),MX-190,MY-42,1.4f,White);Label(TEXT("Join from a second client to start. Up to 5v5."),MX-190,MY+3,1.0f,Muted);}
        if(GS->Phase==EContractPhase::Prep){DrawPrep(W,H);if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;}
        if(GS->Phase==EContractPhase::Settlement||GS->Phase==EContractPhase::MatchOver){
            Rect(MX-216,MY-58,432,116,Ink);Label(Phase,MX-193,MY-44,1.55f,GS->Result==1?Orange:Ice);
            Label(GS->ResultReason,MX-193,MY-10,1.03f,White);
            if(PS)Label(FString::Printf(TEXT("CREW PAYOUT +%d   BANK %d"),PS->LastAward,PS->Bank),MX-193,MY+18,1.05f,Gold);
            if(GS->Phase==EContractPhase::MatchOver){DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;}
        }
    }
    if(PS&&Match){
        Rect(23,15,262,88,Ink);Label(FString::Printf(TEXT("%s CREW BANK"),PS->Team==0?TEXT("BLUE"):TEXT("ORANGE")),34,23,.98f,PS->Team==0?Ice:Orange);
        Label(FString::Printf(TEXT("%d CREDITS"),PS->Bank),34,43,1.5f,Gold);Label(OrgName(PS->Org),34,71,.84f,Muted);
        if(PS->Org>0)Label(PS->bOrgUsed?TEXT("USED"):PS->Org==1?TEXT("RESERVED"):PS->bCaptain?TEXT("F: ACTIVATE"):TEXT("CAPTAIN ACTIVATES"),190,71,.8f,PS->bOrgUsed?Muted:Gold);
        if(PS->IntelSeconds>0){Rect(23,110,262,58,Ink);Label(TEXT("RECON SNAPSHOT"),34,117,.95f,Gold);Label(FString::Printf(TEXT("A vicinity %d   B vicinity %d"),PS->IntelA,PS->IntelB),34,142,1.f,White);}
    }
    if(PC&&!PC->Feedback.IsEmpty()&&PC->FeedbackEnd>GetWorld()->GetTimeSeconds()){Rect(MX-200,H-155,400,29,Ink);Label(PC->Feedback,MX-190,H-148,.95f,Gold);}
    if(!P||!P->IsAlive()){
        if(Match&&GS->Phase==EContractPhase::Live){Rect(MX-200,H-96,400,72,Ink);Label(TEXT("ELIMINATED / CREW POV"),MX-185,H-86,1.1f,Orange);if(PC)Label(PC->SpectatingName()+TEXT("   |   E cycle teammate"),MX-185,H-56,1.f,White);}
        if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;
    }
    Rect(24,H-94,270,70,Ink);Label(FString::Printf(TEXT("%03d HP    %02d ARMOUR"),FMath::CeilToInt(P->Health),P->Armour),36,H-85,1.35f,White);
    Rect(36,H-49,244,5,Muted*.4f);Rect(36,H-49,244*P->Health/100.f,5,P->Team==0?Ice:Orange);
    Rect(W-278,H-106,254,82,Ink);Label(P->WeaponLabel().ToUpper(),W-264,H-97,1.04f,Muted);
    if(P->WeaponIndex==ContractMatch::Knife)Label(TEXT("MELEE"),W-264,H-75,1.4f,White);
    else Label(FString::Printf(TEXT("%02d / %02d"),P->Ammo,P->Reserve),W-264,H-77,1.75f,White);
    Label(Match?FString::Printf(TEXT("G %d FLASH   H %d HE   J %d SMOKE"),P->FlashCount,P->HECount,P->SmokeCount):FString(TEXT("G FLASH  H HE  J SMOKE / UNLIMITED")),W-264,H-45,.84f,Gold);
    if(P->bReloading)Label(TEXT("RELOADING"),MX-40,MY+44,1.f,Muted);
    if(P->IsLocalScoped()){
        // Simple optic mask: no free wider view while zoomed, central precision reticle.
        DrawLine(MX-Window*.5f,MY,MX-5,MY,FLinearColor(.02f,.02f,.02f),1.2f);DrawLine(MX+5,MY,MX+Window*.5f,MY,FLinearColor(.02f,.02f,.02f),1.2f);
        DrawLine(MX,MY-Window*.5f,MX,MY-5,FLinearColor(.02f,.02f,.02f),1.2f);DrawLine(MX,MY+5,MX,MY+Window*.5f,FLinearColor(.02f,.02f,.02f),1.2f);
        Rect(MX-1,MY-1,2,2,Gold);if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;
    }
    const float Gap=(PC?PC->CrosshairGap:5.f)+((!PC||PC->bDynamicCrosshair)?FMath::Clamp(P->CurrentSpread()*4.5f,0.f,30.f):0.f);
    const float Size=PC?PC->CrosshairSize:8.f;const FLinearColor Cross(.87f,.94f,.94f);
    Rect(MX-Gap-Size,MY-1,Size,2,Cross);Rect(MX+Gap,MY-1,Size,2,Cross);Rect(MX-1,MY-Gap-Size,2,Size,Cross);Rect(MX-1,MY+Gap,2,Size,Cross);Rect(MX-1,MY-1,2,2,Cross);
    if(GetWorld()->GetTimeSeconds()-P->LastDamageFeedback<.15f){DrawLine(MX-10,MY-10,MX-4,MY-4,Ice,2);DrawLine(MX+10,MY-10,MX+4,MY-4,Ice,2);DrawLine(MX-10,MY+10,MX-4,MY+4,Ice,2);DrawLine(MX+10,MY+10,MX+4,MY+4,Ice,2);}
    if(!Match){
        Rect(24,18,244,72,Ink);Label(FString::Printf(TEXT("SPEED %.1f / %.1f m/s"),P->GetVelocity().Size2D()/100.f,P->WeaponRunSpeed()/100.f),36,26,1.2f,Ice);
        Label(FString::Printf(TEXT("PEAK %.1f   JUMPS %d"),P->PeakSpeed/100.f,P->HopCount),36,49,1.f,Muted);Label(FString::Printf(TEXT("HITS %d   T RESET"),P->ConfirmedHits),36,67,.95f,Muted);
    }else Label(TEXT("1 PRIMARY   2 SIDEARM   3 KNIFE   TAB SCORE"),MX-200,H-35,.92f,Muted);
    if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);
}
void AContractHUD::DrawFlashOverlay(float W,float H){
    auto* PC=Cast<AContractController>(PlayerOwner);if(!PC)return;float Alpha=0.f;
    if(PC->FlashDuration>0){const float Remaining=PC->FlashEnd-GetWorld()->GetTimeSeconds();Alpha=FMath::Clamp(Remaining/PC->FlashDuration*2.4f,0.f,1.f)*PC->FlashStrength;}
    if(auto* P=PC->SpectatingPawn();P&&P->BlindDuration>0){const auto* GS=GetWorld()->GetGameState<AContractState>();const float Now=GS?GS->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
        Alpha=FMath::Max(Alpha,FMath::Clamp((P->BlindEndServerTime-Now)/P->BlindDuration*2.4f,0.f,1.f)*P->BlindStrength);}
    if(Alpha>0)Rect(0,0,W,H,FLinearColor(1,1,1,Alpha));
}
void AContractHUD::DrawPrep(float W,float H){
    auto* PS=PlayerOwner->GetPlayerState<AContractPlayerState>();auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());auto* GS=GetWorld()->GetGameState<AContractState>();if(!PS||!P||!GS)return;
    const float S=FMath::Min(1.f,FMath::Min(W/900.f,(H-120)/540.f));const float X=(W-860*S)/2,Y=(H-510*S)/2+40;
    auto R=[&](float A,float B,float C,float D,FLinearColor Color){Rect(X+A*S,Y+B*S,C*S,D*S,Color);};
    auto T=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Label(V,X+A*S,Y+B*S,Scale*S,Color);};
    R(0,0,860,510,Ink);R(0,0,860,3,PS->Team==0?Ice:Orange);
    T(TEXT("CREW PROCUREMENT"),20,14,1.6f,White);T(FString::Printf(TEXT("SHARED BANK  %d"),PS->Bank),611,15,1.35f,Gold);
    T(GS->bTakeover?(PS->Team==GS->AttackTeam?TEXT("ATTACK — take either site for 12 uncontested seconds"):TEXT("DEFEND — contest either site, hold until time expires")):TEXT("Eliminate the opposition before the timer ends"),20,49,1.02f,Muted);
    T(TEXT("PRIMARY / ONE WEAPON"),20,82,1.10f,Ice);T(TEXT("ORG CONTRACT / ONE SERVICE"),462,82,1.10f,Gold);
    const TCHAR* Names[]={TEXT("1  Service pistol"),TEXT("2  SMG"),TEXT("3  Assault rifle"),TEXT("4  Heavy rifle"),TEXT("5  Marksman rifle")};
    for(int I=0;I<5;++I){int Price=ContractMatch::WeaponPrice(I);float YY=106+I*37;bool Selected=P->RoundPrimary==I;R(20,YY,402,32,Selected?FLinearColor(.10f,.26f,.30f,1):FLinearColor(.055f,.08f,.095f,1));
        T(Names[I],30,YY+7,1.12f,Selected?Ice:White);T(Price==0?TEXT("FREE"):FString::FromInt(Price),352,YY+7,1.04f,PS->Bank+ContractMatch::WeaponPrice(P->RoundPrimary)>=Price?Gold:Muted);
    }
    const TCHAR* OrgLabels[]={TEXT("F1  No service / save"),TEXT("F2  Vanguard / Sixth Man"),TEXT("F3  Spectre / Intel Sweep"),TEXT("F4  Grid / Blackout")};
    const TCHAR* Details[]={TEXT("Keep credits for later rounds"),TEXT("First eligible death: 6s SMG replacement"),TEXT("F: warned snapshot of site vicinity counts"),TEXT("F: warned 8s power cut to circuit lights")};
    for(int I=0;I<4;++I){float YY=106+I*55;R(462,YY,378,50,PS->Org==I?FLinearColor(.29f,.22f,.11f,1):FLinearColor(.055f,.08f,.095f,1));T(OrgLabels[I],474,YY+5,1.05f,PS->Org==I?Gold:White);T(FString::FromInt(ContractMatch::OrgPrice(I,PS->TeamSize)),781,YY+5,.92f,Gold);T(Details[I],474,YY+27,.86f,Muted);}
    T(TEXT("UTILITY / TOGGLE TO BUY OR REFUND"),20,301,1.03f,Ice);
    const TCHAR* Utility[]={TEXT("V  Armour"),TEXT("G  Flash"),TEXT("H  HE"),TEXT("J  Smoke")};const int Prices[]={ContractMatch::ArmourPrice,250,350,350};const bool Owned[]={P->Armour>0,P->FlashCount>0,P->HECount>0,P->SmokeCount>0};
    for(int I=0;I<4;++I){int Col=I%2,Row=I/2;float A=20+Col*202,B=326+Row*39;R(A,B,195,34,Owned[I]?FLinearColor(.10f,.26f,.30f,1):FLinearColor(.055f,.08f,.095f,1));T(Utility[I],A+8,B+7,.97f,Owned[I]?Ice:White);T(Owned[I]?TEXT("OWNED"):FString::FromInt(Prices[I]),A+126,B+7,.9f,Gold);}
    T(PS->bCaptain?TEXT("YOU ARE CAPTAIN — choose F1–F4"):TEXT("Captain selects your crew service"),462,337,1.04f,Gold);
    T(TEXT("Org fees expire even if unused."),462,360,.97f,White);T(TEXT("Choices lock when the round starts."),462,383,.97f,Muted);
    R(20,422,820,1,FLinearColor(.18f,.25f,.28f));T(TEXT("LIVE: 1 Primary   2 Sidearm   3 Knife   G/H/J Throw    F Service   TAB Score"),20,434,1.0f,White);
    T(TEXT("All players get a free pistol and knife. No mid-round buying or refilling."),20,461,.94f,Muted);
    if(auto* PC=Cast<AContractController>(PlayerOwner);PC&&PC->FeedbackEnd>GetWorld()->GetTimeSeconds())T(PC->Feedback,20,482,.9f,Gold);
}
void AContractHUD::DrawScoreboard(float W,float H){
    auto* GS=GetWorld()->GetGameState<AContractState>();if(!GS)return;
    const float S=FMath::Min(1.f,FMath::Min(W/780.f,H/470.f));const float X=(W-740*S)/2,Y=(H-410*S)/2;
    Rect(X,Y,740*S,410*S,Ink);Label(TEXT("CONTRACT / MATCH SCORE"),X+20*S,Y+13*S,1.5f*S,White);
    Label(FString::Printf(TEXT("BLUE %d     ORANGE %d"),GS->BlueScore,GS->OrangeScore),X+490*S,Y+18*S,1.12f*S,Gold);
    for(int Team=0;Team<2;++Team){float TX=X+(20+Team*360)*S;const auto C=Team==0?Ice:Orange;
        Rect(TX,Y+55*S,340*S,3*S,C);Label(Team==0?TEXT("BLUE CREW"):TEXT("ORANGE CREW"),TX,Y+67*S,1.2f*S,C);
        Label(TEXT("K     D"),TX+265*S,Y+67*S,1.02f*S,Muted);int Row=0;
        for(APlayerState* State:GS->PlayerArray){auto* PS=Cast<AContractPlayerState>(State);if(!PS||PS->Team!=Team||Row>=5)continue;
            const float RY=Y+(104+Row*43)*S;Rect(TX,RY,340*S,38*S,FLinearColor(.065f,.09f,.105f));
            Label(PS->GetPlayerName().Left(27),TX+9*S,RY+10*S,1.08f*S,White);Label(FString::Printf(TEXT("%d     %d"),PS->Kills,PS->Deaths),TX+265*S,RY+10*S,1.02f*S,Muted);++Row;}
    }
    Label(GS->Phase==EContractPhase::MatchOver?FString::Printf(TEXT("%s   |   Rematch in %ds"),GS->Result<0?TEXT("DRAW"):GS->Result==0?TEXT("BLUE WINS"):TEXT("ORANGE WINS"),GS->Seconds):TEXT("First to 7 rounds / switch sides after 6 / 6–6 draw"),X+20*S,Y+350*S,1.05f*S,Gold);
}
void AContractHUD::NotifyHitBoxClick(FName Name){
    Super::NotifyHitBoxClick(Name);if(auto* PC=Cast<AContractController>(PlayerOwner))PC->AdjustSetting(Name);
}
void AContractHUD::DrawSettings(float W,float H){
    auto* PC=Cast<AContractController>(PlayerOwner);if(!PC)return;
    const FLinearColor Bg(.026f,.041f,.05f,.98f),Edge(.12f,.21f,.24f,1),Ice(.43f,.83f,.94f,1),Muted(.70f,.77f,.79f,1);
    Rect(0,0,W,H,FLinearColor(0,0,0,.58f));
    const float S=FMath::Min(1.f,FMath::Min(W/610.f,H/550.f));
    const float X=(W-580*S)/2,Y=(H-520*S)/2;
    auto R=[&](float A,float B,float C,float D,FLinearColor Color){Rect(X+A*S,Y+B*S,C*S,D*S,Color);};
    auto T=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Label(V,X+A*S,Y+B*S,Scale*S,Color);};
    auto Button=[&](const TCHAR* Name,const FString& Value,float A,float B,float Width){
        R(A,B,Width,32,Edge);T(Value,A+10,B+7,1.05f,Ice);
        AddHitBox(FVector2D(X+A*S,Y+B*S),FVector2D(Width*S,32*S),FName(Name),true);
    };
    R(0,0,580,520,Bg);R(0,0,580,3,Ice);T(TEXT("CONTRACT / SETTINGS"),24,19,1.55f,Ice);
    T(TEXT("Changes apply immediately and save locally. F10 to return."),24,49,.92f,Muted);
    struct Row{const TCHAR* Label;FString Value;const TCHAR* Less;const TCHAR* More;};
    const Row Rows[]={
        {TEXT("Mouse sensitivity"),FString::Printf(TEXT("%.2f"),PC->Sensitivity),TEXT("SensLess"),TEXT("SensMore")},
        {TEXT("Horizontal FOV"),FString::Printf(TEXT("%.0f"),PC->Fov),TEXT("FovLess"),TEXT("FovMore")},
        {TEXT("Game volume"),FString::Printf(TEXT("%.0f%%"),PC->Volume*100),TEXT("VolLess"),TEXT("VolMore")},
        {TEXT("Crosshair length"),FString::Printf(TEXT("%.0f"),PC->CrosshairSize),TEXT("SizeLess"),TEXT("SizeMore")},
        {TEXT("Crosshair gap"),FString::Printf(TEXT("%.0f"),PC->CrosshairGap),TEXT("GapLess"),TEXT("GapMore")}
    };
    for(int I=0;I<5;++I){const float B=83+I*40;T(Rows[I].Label,24,B+8,1.1f,Muted);Button(Rows[I].Less,TEXT("-"),340,B,38);T(Rows[I].Value,397,B+7,1.1f,Ice);Button(Rows[I].More,TEXT("+"),514,B,38);}
    T(TEXT("Invert vertical mouse"),24,293,1.1f,Muted);Button(TEXT("Invert"),PC->bInvertY?TEXT("ON"):TEXT("OFF"),423,283,129);
    T(TEXT("Dynamic crosshair"),24,333,1.1f,Muted);Button(TEXT("Dynamic"),PC->bDynamicCrosshair?TEXT("ON"):TEXT("OFF"),423,323,129);
    R(24,367,528,1,Edge);
    T(TEXT("Display mode"),24,380,1.0f,Muted);Button(TEXT("Fullscreen"),TEXT("F11 TOGGLE"),175,371,167);
    const float Limit=GEngine&&GEngine->GetGameUserSettings()?GEngine->GetGameUserSettings()->GetFrameRateLimit():0.f;
    Button(TEXT("FPSLimit"),Limit<1?TEXT("FPS UNCAPPED"):FString::Printf(TEXT("FPS %.0f"),Limit),378,371,174);
    R(24,420,528,1,Edge);Button(TEXT("Reset"),TEXT("DEFAULTS"),24,438,138);Button(TEXT("Leave"),TEXT("MAIN MENU"),192,438,148);Button(TEXT("Close"),TEXT("RETURN TO GAME"),360,438,192);
}
