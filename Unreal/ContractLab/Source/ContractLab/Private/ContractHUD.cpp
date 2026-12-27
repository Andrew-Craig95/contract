#include "ContractHUD.h"
#include "ContractLobby.h"
#include "ContractCharacter.h"
#include "ContractGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
namespace {
const FLinearColor Ink(.008f,.019f,.027f,.92f),PanelFill(.037f,.075f,.092f,.96f),Edge(.13f,.25f,.28f,.88f),
    Ice(.22f,.81f,.94f),Orange(1.f,.38f,.174f),Muted(.64f,.77f,.79f),Gold(.99f,.67f,.23f),White(.94f,.97f,.97f),Danger(.95f,.30f,.24f);
FLinearColor TeamColor(int Team){return Team==1?Orange:Ice;}
const TCHAR* OrgName(int Id){switch(Id){case 1:return TEXT("Vanguard");case 2:return TEXT("Spectre");case 3:return TEXT("Grid");default:return TEXT("No service");}}
const TCHAR* SiteStatus(int Id){switch(Id){case 1:return TEXT("CAPTURING");case 2:return TEXT("CONTESTED");case 3:return TEXT("PURGING");default:return TEXT("CLEAR");}}
const TCHAR* OpeningLabel(uint8 Stance){
    switch(static_cast<ContractFeedback::Stance>(Stance)){
        case ContractFeedback::Stance::Settled:return TEXT("SETTLED");
        case ContractFeedback::Stance::Moving:return TEXT("MOVING");
        case ContractFeedback::Stance::Airborne:return TEXT("AIRBORNE");
        default:return TEXT("NO SHOT");
    }
}
const TCHAR* GunName(int Id){switch(Id){case 1:return TEXT("SMG");case 2:return TEXT("ASSAULT RIFLE");case 3:return TEXT("HEAVY RIFLE");case 4:return TEXT("MARKSMAN");case 5:return TEXT("KNIFE");default:return TEXT("SERVICE PISTOL");}}
}
void AContractHUD::BeginPlay(){
    Super::BeginPlay();
    const FString LevelName=GetWorld()->GetMapName();
    if(LevelName.Contains(TEXT("Contract_Menu"))){
        MenuImage=LoadObject<UTexture2D>(nullptr,TEXT("/Game/ContractKit/HUD/T_Cala.T_Cala"));
    }
    if(LevelName.Contains(TEXT("Takeover_Cala_Art"))){
        // Only static gameplay blocks. Do not project the whole roof or backdrop.
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
            const FBox Bounds=It->GetComponentsBoundingBox(false);
            if(Bounds.IsValid&&Bounds.Min.Z<=5&&Bounds.Max.Z>32)
                RadarCover.Add(Bounds);
        }
    }
    for(const TCHAR* Id:{TEXT("pistol"),TEXT("smg"),TEXT("m4"),TEXT("ak"),TEXT("sniper"),TEXT("knife")}){
        const FString Name=FString::Printf(TEXT("/Game/ContractKit/HUD/T_%s.T_%s"),Id,Id);
        WeaponIcons.Add(LoadObject<UTexture2D>(nullptr,*Name));
    }
}
void AContractHUD::Label(const FString& V,float X,float Y,float Scale,FLinearColor C){
    DrawText(V,C,X*LayoutScale,Y*LayoutScale,GEngine->GetSmallFont(),Scale*LayoutScale,false);
}
void AContractHUD::Rect(float X,float Y,float W,float H,FLinearColor C){if(W>0&&H>0)DrawRect(C,X*LayoutScale,Y*LayoutScale,W*LayoutScale,H*LayoutScale);}
void AContractHUD::Line(float X1,float Y1,float X2,float Y2,FLinearColor C,float Thickness){DrawLine(X1*LayoutScale,Y1*LayoutScale,X2*LayoutScale,Y2*LayoutScale,C,Thickness*LayoutScale);}
void AContractHUD::Hit(float X,float Y,float W,float H,FName Name){AddHitBox(FVector2D(X*LayoutScale,Y*LayoutScale),FVector2D(W*LayoutScale,H*LayoutScale),Name,true);}
void AContractHUD::Right(const FString& V,float X,float Y,float Scale,FLinearColor C){
    float TW=0,TH=0;GetTextSize(V,TW,TH,GEngine->GetSmallFont(),Scale*LayoutScale);Label(V,X-TW/LayoutScale,Y,Scale,C);
}
void AContractHUD::Center(const FString& V,float X,float Y,float Scale,FLinearColor C){
    float TW=0,TH=0;GetTextSize(V,TW,TH,GEngine->GetSmallFont(),Scale*LayoutScale);Label(V,X-TW/(2*LayoutScale),Y,Scale,C);
}
void AContractHUD::Panel(float X,float Y,float W,float H,FLinearColor Accent){
    Rect(X,Y,W,H,Ink);Rect(X,Y,W,1,Edge);Rect(X,Y,3,H,Accent);
}
void AContractHUD::Icon(int32 Id,float X,float Y,float W,float H,FLinearColor Tint){
    if(!WeaponIcons.IsValidIndex(Id)||!WeaponIcons[Id])return;UTexture2D* T=WeaponIcons[Id].Get();
    const float S=FMath::Min(W/FMath::Max(1,T->GetSizeX()),H/FMath::Max(1,T->GetSizeY()));const float TW=T->GetSizeX()*S,TH=T->GetSizeY()*S;
    DrawTexture(T,(X+(W-TW)/2)*LayoutScale,(Y+(H-TH)/2)*LayoutScale,TW*LayoutScale,TH*LayoutScale,0,0,1,1,Tint,BLEND_Translucent,1.f,false,0.f,FVector2D::ZeroVector);
}
void AContractHUD::DrawLobby(float W,float H){
    auto* GS=GetWorld()->GetGameState<AContractState>();
    auto* PC=Cast<AContractController>(PlayerOwner);
    auto* Me=PC?PC->GetPlayerState<AContractPlayerState>():nullptr;
    if(!GS||!Me)return;
    const float X=W/2-472,Y=H/2-292;
    Rect(0,0,W,H,FLinearColor(.009f,.015f,.024f,.86f));
    Panel(X,Y,944,584,Gold);
    Label(TEXT("CONTRACT    /    PRIVATE ROOM"),X+34,Y+24,1.05f,Gold);
    Right(TEXT("F10   SETTINGS  /  LEAVE"),X+910,Y+24,.95f,Muted);
    Label(!RadarCover.IsEmpty()?(GS->bBreach?TEXT("CALA   /   BREACH"):TEXT("CALA   /   CONTROL")):GS->bRifleDuel?TEXT("PRESSROOM   /   RIFLE DUEL"):GS->bBreach?TEXT("BREACH"):GS->bTakeover?TEXT("CONTROL"):TEXT("ELIMINATION"),X+34,Y+53,2.35f,White);
    Label(GS->bRifleDuel?TEXT("Identical rifles. One life. Swap ends each round. First to seven or highest score after twelve rounds wins."):GS->bBreach?TEXT("Hold E at A or B to arm (3s). Defuse in 5s before the 35s fuse expires."):GS->bTakeover?TEXT("Hold either site uncontested for 12 seconds. Defenders can purge progress. A wipe wins for either crew."):
        TEXT("Eliminate the other crew. At timeout the larger surviving crew wins."),X+34,Y+107,1.08f,Muted);
    ContractLobby::Room Room;
    for(int T=0;T<2;++T){
        const auto Color=TeamColor(T);
        const float Left=X+34+T*449;
        Rect(Left,Y+146,427,264,PanelFill);
        Rect(Left,Y+146,427,3,Color);
        const TCHAR* Heading=GS->bTakeover?(T?TEXT("ORANGE   /   DEFEND"):TEXT("BLUE   /   ATTACK")):(T?TEXT("ORANGE"):TEXT("BLUE"));
        Label(Heading,Left+16,Y+161,1.14f,Color);
        for(APlayerState* Entry:GS->PlayerArray){
            auto* Member=Cast<AContractPlayerState>(Entry);
            if(!Member||Member->Team!=T)continue;
            int Row=Room.count[T];Room.Add(T,Member->bLobbyReady);
            if(Row>=5)continue;
            const float Top=Y+197+Row*41;
            if(Member==Me)Rect(Left+5,Top-4,417,33,Edge);
            Label(Member==Me?TEXT("YOU"):TEXT(""),Left+16,Top,1.f,Color);
            Label(Member->GetPlayerName().Left(17),Left+63,Top,1.f,White);
            if(Member->bRoomHost)Label(TEXT("HOST"),Left+271,Top,.9f,Gold);
            Right(Member->bWantsSwap?TEXT("SWAP?"):Member->bLobbyReady?TEXT("READY"):TEXT("WAITING"),Left+412,Top,.98f,Member->bLobbyReady?Color:Muted);
        }
        Right(FString::Printf(TEXT("%d / %d"),Room.count[T],GS->bRifleDuel?1:5),Left+412,Y+161,1.14f,White);
        for(int Row=Room.count[T];Row<(GS->bRifleDuel?1:5);++Row)Label(TEXT("Open slot"),Left+63,Y+197+Row*41,1.f,Muted);
    }
    if(GS->bRifleDuel){
        Label(TEXT("EQUAL KIT"),X+52,Y+275,.96f,Gold);
        Label(TEXT("1   Rifle      2   Pistol      3   Knife"),X+52,Y+307,1.22f,White);
        Label(TEXT("No purchases, armour or contracts."),X+52,Y+346,1.f,Muted);
        Label(TEXT("ROUND FORMAT"),X+500,Y+275,.96f,Gold);
        Label(TEXT("3s ready     /     40s live     /     3s reset"),X+500,Y+307,1.15f,White);
        Label(TEXT("A timeout with both alive scores no point."),X+500,Y+346,1.f,Muted);
    }
    const TCHAR* Hint=TEXT("Both crews ready. Waiting for the host to start.");
    switch(Room.Check()){
        case ContractLobby::Gate::Empty:Hint=GS->bRifleDuel?TEXT("Waiting for one opponent to join Pressroom."):TEXT("Waiting for an opponent. Private matches support 1v1 through 5v5.");break;
        case ContractLobby::Gate::Unbalanced:Hint=TEXT("Balance the crews before starting. Switching clears your ready status.");break;
        case ContractLobby::Gate::Pending:Hint=TEXT("Everyone must ready up, including the host.");break;
        case ContractLobby::Gate::Open:if(Me->bRoomHost)Hint=TEXT("Both crews ready. Start when everyone has joined.");break;
    }
    Center(Hint,W/2,Y+434,1.12f,White);
    auto Button=[&](float Left,const TCHAR* Key,const TCHAR* Title,bool Enabled,FLinearColor Accent){
        Rect(Left,Y+483,278,57,Enabled?Accent:PanelFill);
        Center(Title,Left+139,Y+500,1.08f,Enabled?Ink:Muted);
        if(Enabled)Hit(Left,Y+483,278,57,FName(Key));
    };
    Button(X+34,TEXT("LobbyReady"),Me->bLobbyReady?TEXT("Y    UNREADY"):TEXT("Y    READY UP"),true,TeamColor(Me->Team));
    if(!GS->bRifleDuel)Button(X+333,TEXT("LobbySwitch"),Me->bWantsSwap?TEXT("U    CANCEL SWAP"):Room.CanSwitch(Me->Team)?TEXT("U    SWITCH CREW"):TEXT("U    REQUEST SWAP"),true,White);
    Button(X+632,TEXT("LobbyStart"),Me->bRoomHost?TEXT("ENTER    START MATCH"):TEXT("HOST STARTS MATCH"),Room.CanStart(true,Me->bRoomHost),Gold);
    if(PC->FeedbackEnd>GetWorld()->GetTimeSeconds())Center(PC->Feedback,W/2,Y+552,.95f,Gold);
}
void AContractHUD::DrawCalaRadar(const AContractCharacter* Local,const AContractState* State){
    constexpr float CX=133, CY=148, Scale=.023f;
    const auto Team=TeamColor(Local->Team);
    Panel(24,18,218,286,Team);
    Rect(CX-3900*Scale,CY-4900*Scale,7800*Scale,9800*Scale,FLinearColor(.164f,.252f,.26f,.92f));
    for(const FBox& Bounds:RadarCover){
        const FVector Size=Bounds.GetSize();
        Rect(CX+Bounds.Min.Y*Scale,CY-Bounds.Max.X*Scale,Size.Y*Scale,Size.X*Scale,
            Bounds.Max.Z>180?FLinearColor(.02f,.042f,.055f):FLinearColor(.087f,.138f,.145f));
    }
    for(int32 Site=0;Site<2;++Site){
        const FVector At=Site?State->SiteB:State->SiteA;
        const float X=CX+At.Y*Scale,Y=CY-At.X*Scale;
        Rect(X-10,Y-11,20,22,State->ArmedSite==Site?Danger:Gold);
        Center(Site?TEXT("B"):TEXT("A"),X,Y-10,1.1f,Ink);
    }
    for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
        if(*It==Local||It->Team!=Local->Team||!It->IsAlive())continue;
        const FVector At=It->GetActorLocation();
        Rect(CX+At.Y*Scale-3,CY-At.X*Scale-3,6,6,Team);
    }
    const FVector Here=Local->GetActorLocation();
    const float X=CX+Here.Y*Scale, Y=CY-Here.X*Scale;
    const float A=FMath::DegreesToRadians(float(PlayerOwner->GetControlRotation().Yaw));
    const float DX=FMath::Sin(A),DY=-FMath::Cos(A);
    Rect(X-4,Y-4,8,8,White);
    for(float Side:{-1.f,1.f})
        Line(X+DX*14,Y+DY*14,X+DX*6+DY*Side*5,Y+DY*6-DX*Side*5,White,2.f);
    const TCHAR* Place=Here.X < -3550?TEXT("FERRY"):Here.X>2950?TEXT("FORT"):
        Here.Y < -1800?(Here.X>600?TEXT("QUAY"):TEXT("LONG")):
        Here.Y > 1650?(Here.X>600?TEXT("MARKET"):TEXT("BAKERY")):
        Here.Y < -750?TEXT("SHORT"):Here.Y>780?TEXT("CHOIR"):TEXT("CLOCK");
    Label(TEXT("CALA"),42,272,1.f,Team);
    Right(Place,222,272,1.f,White);
}

void AContractHUD::DrawHUD(){
    Super::DrawHUD();if(!Canvas||!PlayerOwner)return;
    LayoutScale=FMath::Max(.1f,FMath::Min(Canvas->ClipX/1600.f,Canvas->ClipY/900.f));
    const float W=Canvas->ClipX/LayoutScale,H=Canvas->ClipY/LayoutScale,MX=W*.5f,MY=H*.5f;
    auto* PC=Cast<AContractController>(PlayerOwner);auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());
    auto* GS=GetWorld()->GetGameState<AContractState>();auto* PS=PlayerOwner->GetPlayerState<AContractPlayerState>();
    const bool Match=GS&&GS->Phase!=EContractPhase::Practice,Attack=PS&&GS&&PS->Team==GS->AttackTeam;
    const auto Crew=TeamColor(PS?PS->Team:0);
    if(PC&&PC->bSettingsOpen){DrawSettings(W,H);DrawFlashOverlay(W,H);return;}
    if(GetWorld()->GetMapName().Contains(TEXT("Contract_Menu"))){
        Rect(0,0,W,H,Ink);
        if(MenuImage){
            const float Ratio=float(MenuImage->GetSizeX())/FMath::Max(1,MenuImage->GetSizeY());
            const float U=FMath::Min(1.f,W/(H*Ratio)), V=FMath::Min(1.f,H*Ratio/W);
            DrawTexture(MenuImage,0,0,Canvas->ClipX,Canvas->ClipY,(1-U)*.5f,(1-V)*.5f,U,V,
                FLinearColor::White,BLEND_Opaque,1.f,false,0.f,FVector2D::ZeroVector);
        }
        return;
    }
    if(GS&&GS->Phase==EContractPhase::Waiting){DrawLobby(W,H);return;}
    const bool Scoped=P&&P->IsAlive()&&P->IsLocalScoped();const float Window=FMath::Min(W,H)*.65f;
    if(Scoped){
        Rect(0,0,(W-Window)/2,H,FLinearColor::Black);Rect((W+Window)/2,0,(W-Window)/2,H,FLinearColor::Black);
        Rect((W-Window)/2,0,Window,(H-Window)/2,FLinearColor::Black);Rect((W-Window)/2,(H+Window)/2,Window,(H-Window)/2,FLinearColor::Black);
    }
    Right(FString::Printf(TEXT("%.0f FPS   |   F10 SETTINGS"),1.f/FMath::Max(GetWorld()->GetDeltaSeconds(),.001f)),W-24,18,.88f,Muted);
    DrawIncoming(W,H);
    if(Match){
        const TCHAR* Phase=GS->Phase==EContractPhase::Waiting?TEXT("WAITING FOR CREWS"):GS->Phase==EContractPhase::Prep?(GS->bRifleDuel?TEXT("GET READY"):TEXT("PROCUREMENT")):GS->Phase==EContractPhase::Settlement?TEXT("ROUND COMPLETE"):GS->Phase==EContractPhase::MatchOver?TEXT("MATCH COMPLETE"):GS->bTakeover?(Attack?TEXT("ATTACK"):TEXT("DEFEND")):TEXT("ELIMINATION");
        const float X=MX-239;
        Rect(X,16,478,81,Ink);Rect(X,16,173,3,Ice);Rect(X+305,16,173,3,Orange);
        Label(TEXT("BLUE"),X+14,24,.92f,Ice);Right(TEXT("ORANGE"),X+464,24,.92f,Orange);
        Center(FString::FromInt(GS->BlueScore),MX-128,39,2.55f,White);
        const bool Armed=GS->bBreach&&GS->ArmedSite>=0&&GS->Phase==EContractPhase::Live;
        const float TimeLeft=GS->bBreach&&GS->Phase==EContractPhase::Live?
            FMath::Max(0.f,GS->Deadline-float(GS->GetServerWorldTimeSeconds())):float(GS->Seconds);
        const int Seconds=FMath::CeilToInt(TimeLeft);
        const FString ClockText=Armed&&TimeLeft<10?FString::Printf(TEXT("%.1fs"),TimeLeft):
            FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60);
        Center(ClockText,MX,33,2.35f,Armed||(Seconds<=10&&GS->Phase==EContractPhase::Live)?Danger:White);
        Center(FString::FromInt(GS->OrangeScore),MX+128,39,2.55f,White);
        Center(FString::Printf(TEXT("%s  /  ROUND %02d"),GS->bOvertime?TEXT("OVERTIME"):Phase,GS->Round),MX,77,.9f,GS->bOvertime?Gold:Muted);
        for(int I=0;I<5;++I){Rect(X+14+I*19,75,14,8,I<GS->BlueAlive?Ice:Edge);Rect(X+369+I*19,75,14,8,I<GS->OrangeAlive?Orange:Edge);}
        if(GS->bBreach&&GS->Phase==EContractPhase::Live){
            const TCHAR* Objective=Armed?(Attack?TEXT("PROTECT"):TEXT("RETAKE")):(Attack?TEXT("ARM A OR B"):TEXT("GUARD A AND B"));
            const FString TargetLabel=Armed?FString::Printf(TEXT("%s   /   %s ARMED"),Objective,GS->ArmedSite==0?TEXT("A"):TEXT("B")):FString(Objective);
            Panel(MX-155,101,310,37,Armed?Danger:Crew);
            Center(TargetLabel,MX,108,1.1f,Armed?Gold:White);
            if(Armed)Rect(MX-155,134,310*FMath::Clamp(TimeLeft/ContractBreach::FuseSeconds,0.f,1.f),4,Danger);
            if(PC&&P&&P->IsAlive()&&!Scoped){
                for(int I=0;I<2;++I){
                    if(Armed&&GS->ArmedSite!=I)continue;
                    const FVector At=I==0?GS->SiteA:GS->SiteB;
                    const FVector Delta=At-P->GetActorLocation();
                    if(Delta.SizeSquared2D()<270*270)continue;
                    FVector2D Projected;
                    const bool Front=PlayerOwner->ProjectWorldLocationToScreen(At+FVector(0,0,110),Projected,true);
                    const float Side=FVector::DotProduct(Delta,FRotator(0,PC->GetControlRotation().Yaw,0).RotateVector(FVector::RightVector));
                    float PX=Front?float(Projected.X)/LayoutScale:(Side<0?55:W-55);
                    float PY=Front?float(Projected.Y)/LayoutScale:MY;
                    if(!Front||PX<55||PX>W-55)PY=MY+(I?39:-39);
                    PX=FMath::Clamp(PX,55.f,W-55.f);PY=FMath::Clamp(PY,200.f,H-176.f);
                    if(FMath::Abs(PX-MX)<145&&FMath::Abs(PY-MY)<145)PY=MY-153;
                    Rect(PX-38,PY-16,76,32,Ink);
                    Center(FString::Printf(TEXT("%s  %dm"),I==0?TEXT("A"):TEXT("B"),int32(Delta.Size2D()/100)),PX,PY-10,1.09f,Armed?Gold:White);
                }
                if(P->UseSite>=0){
                    const bool Working=P->UseStart>=0;
                    float Started=P->UseStart;
                    if(!Working){
                        const FVector Here=P->UseSite==0?GS->SiteA:GS->SiteB;
                        const FVector Other=P->UseSite==0?GS->SiteB:GS->SiteA;
                        for(TActorIterator<AContractCharacter> It(GetWorld());It;++It){
                            if(It->Team!=P->Team||It->UseStart<0||!It->IsAlive())continue;
                            const FVector Pos=It->GetActorLocation();
                            if((Pos-Here).SizeSquared2D()<(Pos-Other).SizeSquared2D()){
                                Started=It->UseStart;break;
                            }
                        }
                    }
                    const float Done=ContractBreach::Fraction(GS->GetServerWorldTimeSeconds(),Started,Armed);
                    const bool Busy=P->bReloading||P->GetVelocity().SizeSquared2D()>=900;
                    const TCHAR* Prompt=Working?(Armed?TEXT("DEFUSING"):TEXT("ARMING")):
                        Started>=0?TEXT("COVER YOUR TEAMMATE"):Busy?TEXT("STOP AND HOLD E"):
                        Armed?TEXT("HOLD E   /   DEFUSE  5s"):TEXT("HOLD E   /   ARM  3s");
                    Panel(MX-162,MY+192,324,54,Gold);
                    Center(Prompt,MX,MY+201,1.25f,White);
                    Rect(MX-145,MY+231,290,5,Edge);Rect(MX-145,MY+231,290*Done,5,Gold);
                }
            }
        }else if(GS->bTakeover&&GS->Phase==EContractPhase::Live){
            const int Values[]={GS->ProgressA,GS->ProgressB},States[]={GS->StatusA,GS->StatusB};const FVector Places[]={GS->SiteA,GS->SiteB};
            for(int I=0;I<2;++I){const float SX=MX-239+I*242;const auto C=States[I]==2?Gold:States[I]==3?Orange:Crew;
                Panel(SX,105,236,42,C);Label(I==0?TEXT("A"):TEXT("B"),SX+12,111,1.5f,White);
                Label(SiteStatus(States[I]),SX+49,110,.9f,Muted);Right(FString::Printf(TEXT("%d%%"),Values[I]),SX+224,109,1.08f,White);
                Rect(SX+49,134,175,4,Edge);Rect(SX+49,134,175*FMath::Clamp(Values[I],0,100)/100.f,4,C);
                if(P&&P->IsAlive()&&!Scoped){FVector2D Screen;
                    if(PlayerOwner->ProjectWorldLocationToScreen(Places[I]+FVector(0,0,100),Screen,true)){
                        Screen/=LayoutScale;
                        if(Screen.X>75&&Screen.X<W-75&&Screen.Y>180&&Screen.Y<H-150){
                            Rect(Screen.X-32,Screen.Y-15,64,30,Ink);Center(I==0?TEXT("A"):TEXT("B"),Screen.X-17,Screen.Y-11,1.3f,C);
                            const int32 Metres=static_cast<int32>(FMath::RoundToInt(FVector::Distance(P->GetActorLocation(),Places[I])/100.0));
                            Right(FString::Printf(TEXT("%dm"),Metres),Screen.X+27,Screen.Y-7,.92f,White);
                        }
                    }
                }
            }
        }
        if(GS->NoticeSeconds>0&&!GS->Notice.IsEmpty()){Panel(MX-232,158,464,30,Gold);Center(GS->Notice,MX,165,1.f,Gold);}
        if(GS->bRifleDuel&&GS->Phase==EContractPhase::Prep){
            Panel(MX-210,MY+74,420,70,Gold);
            Center(TEXT("RIFLE DUEL   /   PRESSROOM"),MX,MY+85,1.3f,Gold);
            Center(TEXT("1   RIFLE      2   PISTOL      3   KNIFE"),MX,MY+115,1.f,White);
        }
        if(!GS->bRifleDuel&&GS->Phase==EContractPhase::Prep){if(!P)Center(TEXT("MATCH IN PROGRESS   /   JOINING NEXT ROUND"),MX,MY,1.4f,White);else DrawPrep(W,H);if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;}
        if(GS->Phase==EContractPhase::Settlement||GS->Phase==EContractPhase::MatchOver){
            const auto C=GS->Result<0?Muted:TeamColor(GS->Result);Panel(MX-245,MY-65,490,130,C);
            FString Result=GS->Result<0?TEXT("DRAW"):GS->Result==0?TEXT("BLUE WINS"):TEXT("ORANGE WINS");
            if(GS->Phase==EContractPhase::MatchOver)Result+=TEXT(" MATCH");
            Center(Result,MX,MY-48,2.1f,C);Center(GS->ResultReason,MX,MY-5,1.14f,White);
            if(GS->bRifleDuel){
                Center(TEXT("SWAPPING ENDS"),MX,MY+29,1.1f,Gold);
                if(P&&GS->Phase==EContractPhase::Settlement){
                    Panel(MX-245,MY+75,490,90,Crew);
                    Center(FString::Printf(TEXT("%d / %d HITS      %d HEAD      %d DAMAGE"),
                        P->ConfirmedHits,P->Attempts,P->HeadHits,FMath::RoundToInt(P->DamageDealt)),MX,MY+90,1.22f,White);
                    Center(P->Attempts?FString::Printf(TEXT("FIRST SHOT    %s    /    %.2f m/s"),OpeningLabel(P->OpeningStance),P->OpeningSpeed*.01f):FString(TEXT("NO SHOTS TAKEN")),MX,MY+129,1.f,Muted);
                }
            }
            else if(PS)Center(FString::Printf(TEXT("+%d CREW CREDIT  /  %d BANK"),PS->LastAward,PS->Bank),MX,MY+29,1.15f,Gold);
            if(GS->Phase==EContractPhase::MatchOver){DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;}
        }
    }
    if(Match){
        int RowIndex=0;
        for(int K=GS->Feed.Num()-1;K>=0;--K){
            const auto& Entry=GS->Feed[K];
            if(GetWorld()->GetTimeSeconds()-Entry.At>4.5f)continue;
            const float Y=50.f+RowIndex++*34;
            Panel(W-475,Y,451,30,Entry.Team<0?Muted:TeamColor(Entry.Team));
            Label(Entry.By,W-464,Y+6,1.f,White);
            const TCHAR* Tool=Entry.Weapon==255?TEXT("HE"):GunName(Entry.Weapon);
            Center(FString::Printf(TEXT("%s%s"),Tool,Entry.Head?TEXT("  /  HS"):TEXT("")),W-250,Y+6,.89f,Entry.Head?Gold:Muted);
            Right(Entry.Target,W-36,Y+6,1.f,White);
        }
    }
    if(PS&&Match&&!GS->bRifleDuel){
        const bool Radar=!RadarCover.IsEmpty()&&P&&P->IsAlive()&&!Scoped&&GS->Phase==EContractPhase::Live;
        if(Radar)DrawCalaRadar(P,GS);
        const float Offset=Radar?248.f:0.f;
        if(!GS->bBreach&&!Radar){Panel(24,20,258,77,Crew);Label(TEXT("CREW BANK"),38,27,.95f,Muted);
            Label(FString::Printf(TEXT("%d CR"),PS->Bank),38,43,2.2f,Gold);}
        if(Radar){
            Panel(24,314,218,30,Crew);
            Label(TEXT("BANK"),42,320,.94f,Muted);
            Right(FString::Printf(TEXT("%d CR"),PS->Bank),222,320,1.f,Gold);
        }
        if(PS->Org>0){
            Panel(24,Offset+106,258,72,Gold);Label(FString::Printf(TEXT("CONTRACT  /  %s"),OrgName(PS->Org)),38,Offset+115,1.08f,White);
            Label(PS->bOrgUsed?TEXT("USED THIS ROUND"):PS->Org==1?TEXT("REPLACEMENT RESERVED"):PS->bCaptain?TEXT("F  ACTIVATE SERVICE"):TEXT("CAPTAIN ACTIVATES"),38,Offset+141,.97f,Gold);
        }
        if(PS->IntelSeconds>0){Panel(24,Offset+186,258,52,Gold);Label(TEXT("INTEL SNAPSHOT"),38,Offset+193,.9f,Gold);Label(FString::Printf(TEXT("A  %d   /   B  %d"),PS->IntelA,PS->IntelB),38,Offset+213,1.05f,White);}
    }
    if(PC&&!PC->Feedback.IsEmpty()&&PC->FeedbackEnd>GetWorld()->GetTimeSeconds()){Rect(MX-210,H-135,420,28,Ink);Center(PC->Feedback,MX,H-129,.98f,Gold);}
    if(!P||!P->IsAlive()){
        if(P&&P->HitsTaken>0){
            const TCHAR* SourceLabel=P->LastSource<ContractMatch::WeaponCount?GunName(P->LastSource):TEXT("HE GRENADE");
            Rect(MX-338,H-159,676,35,Ink);
            Center(FString::Printf(TEXT("%d %s TAKEN    /    %s    /    %s   -%d HP%s"),P->HitsTaken,
                P->HitsTaken==1?TEXT("HIT"):TEXT("HITS"),SourceLabel,P->bLastHead?TEXT("HEAD"):TEXT("BODY"),
                P->LastLoss,P->bHelmetBroken?TEXT("    /    HELMET BROKEN"):TEXT("")),MX,H-151,1.03f,White);
        }
        if(Match&&GS->Phase==EContractPhase::Live){Panel(MX-210,H-102,420,78,Crew);Center(TEXT("SPECTATING"),MX,H-94,.98f,Muted);if(PC)Center(PC->SpectatingName()+TEXT("    |    E NEXT"),MX,H-69,1.45f,White);}
        if(PC&&PC->bScoreboard)DrawScoreboard(W,H);DrawFlashOverlay(W,H);return;
    }
    // Peripheral information group: large numerals, compact labels, one icon.
    const float BY=H-112;Panel(24,BY,342,88,P->Health<=25?Danger:Crew);
    Label(TEXT("HEALTH"),40,BY+8,.91f,Muted);Label(TEXT("VEST"),166,BY+8,.91f,Muted);
    Label(FString::FromInt(FMath::CeilToInt(P->Health)),40,BY+23,3.f,P->Health<=25?Danger:White);
    Label(FString::FromInt(P->Armour),166,BY+29,2.0f,White);
    Label(TEXT("HELMET"),246,BY+8,.91f,Muted);
    Label(P->bHelmet?TEXT("READY"):P->bHelmetBroken?TEXT("BROKEN"):TEXT("NONE"),246,BY+37,1.1f,P->bHelmet?Crew:P->bHelmetBroken?Danger:Muted);
    Rect(40,BY+72,310,4,Edge);Rect(40,BY+72,310*FMath::Clamp(P->Health/100.f,0.f,1.f),4,P->Health<=25?Danger:Crew);
    const float HurtAge=GetWorld()->GetTimeSeconds()-P->HurtAt;
    if(HurtAge<.9f&&P->HitsTaken>0){
        if(PC){
            const float Was=FMath::Max(0.f,float(PC->Incoming.priorHp)-P->Health);
            Rect(40+310*P->Health/100.f,BY+72,310*Was/100.f,4,Danger);
        }
        const bool Shell=P->bLastHead&&P->bHelmetBroken;
        const FLinearColor Signal=Shell?Gold:Danger;
        Rect(24,BY-33,342,29,Ink);
        Label(FString::Printf(TEXT("-%d HP    /    %s"),P->LastLoss,Shell?TEXT("HELMET BROKEN"):P->bLastHead?TEXT("HEAD HIT"):TEXT("BODY HIT")),39,BY-28,1.f,Signal);
    }
    const float AX=W-336;Panel(AX,BY,312,88,Crew);
    Icon(P->WeaponIndex,AX+13,BY+18,138,40,Muted);
    Right(GunName(P->WeaponIndex),W-38,BY+7,.93f,Muted);
    if(P->WeaponIndex==ContractMatch::Knife)Right(TEXT("MELEE"),W-38,BY+30,1.9f,White);
    else{Right(FString::Printf(TEXT("%02d"),P->DisplayAmmo()),W-93,BY+24,2.8f,P->DisplayAmmo()<=3?Danger:White);Right(FString::Printf(TEXT("/ %02d"),P->Reserve),W-38,BY+39,1.35f,Muted);}
    if(P->bReloading)Center(TEXT("RELOADING"),MX,MY+48,1.05f,Gold);
    if(Match&&GS->Phase==EContractPhase::Live&&!Scoped&&P->WeaponIndex!=ContractMatch::Knife){
        const int32 Full=ContractWeapon::Get(static_cast<ContractWeapon::Type>(P->WeaponIndex)).magazine;
        Rect(AX+14,BY+72,284,4,Edge);
        Rect(AX+14,BY+72,284.f*FMath::Clamp(float(P->DisplayAmmo())/FMath::Max(1,Full),0.f,1.f),4,P->DisplayAmmo()<=3?Danger:Crew);
    }
    const int Counts[]={P->FlashCount,P->HECount,P->SmokeCount};
    const TCHAR* Keys[]={TEXT("Z"),TEXT("X"),TEXT("C")};const TCHAR* Names[]={TEXT("FLASH"),TEXT("HE"),TEXT("SMOKE")};
    if(!GS||!GS->bRifleDuel)for(int I=0;I<3;++I){const float X=AX+I*105;const bool Has=!Match||Counts[I]>0;
        Rect(X,BY-35,102,29,Has?PanelFill:Ink);Label(Keys[I],X+7,BY-29,1.03f,Has?Gold:Muted);
        Label(Names[I],X+27,BY-28,.88f,Has?White:Muted);Right(Match?FString::FromInt(Counts[I]):TEXT("+"),X+94,BY-28,.85f,Has?White:Muted);
    }
    if(Scoped){
        Line(MX-Window*.5f,MY,MX-5,MY,FLinearColor::Black,1.2f);Line(MX+5,MY,MX+Window*.5f,MY,FLinearColor::Black,1.2f);
        Line(MX,MY-Window*.5f,MX,MY-5,FLinearColor::Black,1.2f);Line(MX,MY+5,MX,MY+Window*.5f,FLinearColor::Black,1.2f);
        Rect(MX-1,MY-1,2,2,White);
    }else{
        const float Gap=(PC?PC->CrosshairGap:5.f)+((!PC||PC->bDynamicCrosshair)?FMath::Clamp(P->CurrentSpread()*4.5f,0.f,30.f):0.f);
        const float Size=PC?PC->CrosshairSize:8.f;
        // Thin shadow keeps a white reticle legible against sunlit plaster.
        Rect(MX-Gap-Size-1,MY-2,Size+2,4,Ink);Rect(MX+Gap-1,MY-2,Size+2,4,Ink);
        Rect(MX-2,MY-Gap-Size-1,4,Size+2,Ink);Rect(MX-2,MY+Gap-1,4,Size+2,Ink);
        Rect(MX-2,MY-2,4,4,Ink);
        Rect(MX-Gap-Size,MY-1,Size,2,White);Rect(MX+Gap,MY-1,Size,2,White);Rect(MX-1,MY-Gap-Size,2,Size,White);Rect(MX-1,MY+Gap,2,Size,White);Rect(MX-1,MY-1,2,2,White);
    }
    const float Age=GetWorld()->GetTimeSeconds()-P->LastDamageFeedback;
    if(Age>=0.f&&Age<.21f&&(!Match||GS->Phase==EContractPhase::Live)){
        auto Color=P->bHitWasKill?Danger:P->bHitWasHead?Gold:Ice;
        Color.A=FMath::Clamp((.21f-Age)/.09f,0.f,1.f);
        const float D=5.f+FMath::Min(Age*26.f,3.f);
        const float Reach=D+(P->bHitWasKill?10.f:6.f);
        for(int X:{-1,1})for(int Y:{-1,1})
            Line(MX+X*D,MY+Y*D,MX+X*Reach,MY+Y*Reach,Color,P->bHitWasHead?3:2);
    }
    if(!Match){
        Panel(24,20,270,84,Ice);Label(TEXT("PRACTICE / MOVEMENT"),39,28,.95f,Muted);
        Label(FString::Printf(TEXT("%.1f m/s"),P->GetVelocity().Size2D()/100.f),39,45,2.f,White);
        Label(FString::Printf(TEXT("PEAK %.1f   JUMPS %d   HITS %d"),P->PeakSpeed/100.f,P->HopCount,P->ConfirmedHits),39,80,.88f,Muted);
        if(P->bTrialMap&&P->PracticeLane==2){
            const auto& Drill=P->RangeTrial;
            const bool Done=Drill.state==ContractTrial::State::Finished;
            const bool Miss=Drill.state==ContractTrial::State::Missed;
            Panel(24,112,270,96,Done?Gold:Miss?Danger:Ice);
            Label(TEXT("FIVE TARGETS   /   F7"),39,121,.94f,Muted);
            if(Miss)Label(TEXT("OVER LINE   /   T RETRY"),39,145,1.09f,Danger);
            else if(Drill.state==ContractTrial::State::Waiting)Label(TEXT("SHOOT TO START"),39,145,1.24f,White);
            else Label(FString::Printf(TEXT("%d/5    %.3f s"),Drill.cleared,Drill.elapsed),39,141,1.48f,Done?Gold:White);
            Label(Drill.best[Drill.weapon]>0?FString::Printf(TEXT("GUN BEST    %.3f s"),Drill.best[Drill.weapon]):FString(TEXT("STAY BEHIND THE LINE")),39,181,.94f,Muted);
            if(Done){
                Panel(MX-211,MY+72,422,78,Gold);
                Center(FString::Printf(TEXT("%d SHOTS     %d HEADSHOTS"),Drill.shots,Drill.heads),MX,MY+85,1.22f,White);
                Center(TEXT("T   RUN AGAIN     /     1/2/4/5/6   CHANGE GUN"),MX,MY+119,.93f,Gold);
            }
        }else if(P->bTrialMap){
            auto& Timer=P->Trial;
            const bool Failed=Timer.state==ContractTrial::State::Missed;
            const bool Completed=Timer.state==ContractTrial::State::Finished;
            const auto Color=Failed?Danger:Completed?Gold:Ice;
            Panel(24,112,270,96,Color);
            Label(Timer.lane?TEXT("PLATFORMS   /   LAND ON 6"):TEXT("RUNWAY   /   70 METRES"),39,121,.96f,Muted);
            if(Failed)Label(TEXT("MISSED   /   T TO RESET"),39,146,1.1f,Color);
            else if(Timer.state==ContractTrial::State::Waiting)
                Label(Timer.armed?TEXT("CROSS -35m TO START"):TEXT("START BEHIND -35m"),39,146,1.05f,Color);
            else Label(FString::Printf(TEXT("%s   %.3f s"),Completed?TEXT("FINISH"):TEXT("TIME"),Timer.elapsed),39,143,1.45f,Color);
            Label(Timer.best[Timer.lane]>0?FString::Printf(TEXT("SESSION BEST   %.3f s"),Timer.best[Timer.lane]):FString(TEXT("SESSION BEST   --")),39,181,.92f,White);
        }
        if(P->bTrialMap){
            const bool Air=P->GetCharacterMovement()->IsFalling();
            const bool Ready=P->SteadyAim();
            Panel(24,216,270,108,Ready?Ice:Gold);
            Label(TEXT("SHOT CONTROL"),39,225,.94f,Muted);
            Label(Air?TEXT("AIRBORNE"):Ready?TEXT("SETTLED"):TEXT("MOVING"),39,247,1.38f,Ready?Ice:Gold);
            Label(FString::Printf(TEXT("SPREAD  %.2f deg    /    %d SHOTS"),P->CurrentSpread(),P->Attempts),39,277,.9f,White);
            const float Motion=FMath::Clamp(float(P->GetVelocity().Size2D())/P->WeaponRunSpeed(),0.f,1.f);
            Rect(39,304,238,5,Edge);Rect(39,304,238*Motion,5,Ready?Ice:Gold);
            Rect(39+238*ContractFeedback::SteadyFraction,300,2,13,White);
        }
        if(P->bTrialMap&&P->HopCount>0){
            const auto& Hops=P->Hops;
            const float Gain=Hops.jumping?float(P->GetVelocity().Size2D())-Hops.takeoff:Hops.gain;
            const int Chain=Hops.jumping||GetWorld()->GetTimeSeconds()-Hops.landedAt<.35f?Hops.chain:0;
            Panel(24,332,270,94,Gain>=0?Ice:Muted);
            Label(Hops.jumping?TEXT("AIR STRAFE"):TEXT("LAST JUMP"),39,342,.94f,Muted);
            Label(FString::Printf(TEXT("%+.2f m/s"),Gain*.01f),39,363,1.5f,Gain>1?Ice:White);
            Label(FString::Printf(TEXT("CHAIN   %d       BEST   %d"),Chain,Hops.best),39,399,.97f,Muted);
        }
        Center(TEXT("F5   RUNWAY     /     F6   JUMPS     /     F7   FIVE TARGETS     /     F8   TEST DAMAGE"),MX,24,1.06f,White);
        Center(P->PracticeLane==2?TEXT("1/2/4/5/6   CHANGE GUN       T   RESTART       STAY BEHIND LINE"):
            TEXT("1 RIFLE   2 PISTOL   3 KNIFE   4 SMG   5 HEAVY   6 SCOPE    /    T RESET"),MX,49,.95f,Muted);
    }else{
        const int Ids[]={P->RoundPrimary,0,ContractMatch::Knife};
        for(int I=0;I<3;++I){const float X=MX-139+I*94;const bool Active=P->WeaponIndex==Ids[I]&&(I!=0||Ids[0]!=0);
            Rect(X,H-59,91,35,Active?PanelFill:Ink);Rect(X,H-26,91,2,Active?Crew:Edge);Label(FString::FromInt(I+1),X+6,H-52,.93f,Muted);if(I==0&&Ids[0]==0)Label(TEXT("EMPTY"),X+25,H-51,.85f,Muted);else Icon(Ids[I],X+21,H-55,65,27,Active?White:Muted);
        }
    }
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
    auto* PS=PlayerOwner->GetPlayerState<AContractPlayerState>();auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());auto* GS=GetWorld()->GetGameState<AContractState>();auto* PC=Cast<AContractController>(PlayerOwner);if(!PS||!P||!GS)return;
    const float S=FMath::Min(1.f,FMath::Min(W/1190.f,(H-200)/647.f));const float X=(W-1120*S)/2,Y=(H-646*S)/2+32;
    const auto Crew=TeamColor(PS->Team);
    auto R=[&](float A,float B,float C,float D,FLinearColor Color){Rect(X+A*S,Y+B*S,C*S,D*S,Color);};
    auto T=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Label(V,X+A*S,Y+B*S,Scale*S,Color);};
    auto RT=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Right(V,X+A*S,Y+B*S,Scale*S,Color);};
    auto Click=[&](float A,float B,float Width,float Height,const FString& N){if(PC&&!PC->bScoreboard)Hit(X+A*S,Y+B*S,Width*S,Height*S,FName(*N));};
    Rect(0,0,W,H,FLinearColor(0,0,0,.36f));R(0,0,1120,646,Ink);R(0,0,1120,3,Crew);
    T(RadarCover.IsEmpty()?TEXT("PROCUREMENT"):TEXT("CALA    /    PROCUREMENT"),24,14,2.1f,White);
    if(GS->bBreach)T(PS->Team==GS->AttackTeam?TEXT("ATTACK   /   At A or B, stop and hold E for 3s. Protect the charge for 35s."):
        TEXT("DEFEND   /   Guard both sites. If armed, hold E for 5s even after a wipe."),24,53,1.05f,Muted);
    else T(PS->Team==GS->AttackTeam?TEXT("ATTACK  /  Capture either site or eliminate the opposition."):TEXT("DEFEND  /  Hold both sites until time expires."),24,53,1.05f,Muted);
    RT(FString::Printf(TEXT("%d CR"),PS->Bank),1096,14,2.4f,Gold);RT(TEXT("SHARED CREW BANK"),1096,56,.95f,Muted);
    R(24,84,1072,1,Edge);T(TEXT("PRIMARY WEAPON"),24,95,1.15f,Crew);T(TEXT("ORG SERVICE"),710,95,1.15f,Gold);
    const TCHAR* Descs[]={TEXT("Free / versatile backup"),TEXT("Fast movement / close quarters"),TEXT("Balanced / accurate bursts"),TEXT("High damage / slow handling"),TEXT("Scoped / precision")};
    for(int I=0;I<5;++I){
        const int Price=P->ReservationCost(I);const bool Selected=P->RoundPrimary==I,Affordable=PS->Bank+P->ReservationCost(P->RoundPrimary)>=Price;const float YY=124+I*58;
        R(24,YY,660,52,Selected?FLinearColor(.075f,.15f,.18f,1):PanelFill);R(24,YY,3,52,Selected?Crew:Edge);
        constexpr int32 Hotkeys[]={2,4,1,5,6};
        T(FString::FromInt(Hotkeys[I]),37,YY+15,1.28f,Muted);
        Icon(I,X+70*S,Y+(YY+5)*S,147*S,42*S,Affordable?White:Muted);
        T(GunName(I),240,YY+6,1.18f,Selected?Crew:White);T(Descs[I],240,YY+28,.93f,Muted);
        RT(I&&I==P->CarriedPrimary?(Selected?TEXT("RETAINED"):TEXT("SAVED")):Selected?TEXT("RESERVED"):Price?FString::FromInt(Price):TEXT("FREE"),660,YY+14,1.13f,Selected?Crew:Affordable?Gold:Muted);
        Click(24,YY,660,52,FString::Printf(TEXT("BuyWeapon%d"),I));
    }
    const TCHAR* Services[]={TEXT("Save funds"),TEXT("Sixth Man"),TEXT("Intel Sweep"),TEXT("Blackout")};
    const TCHAR* Details[]={TEXT("No fee / carry funds forward"),TEXT("One SMG replacement after 6s"),TEXT("F / snapshot of enemy site counts"),TEXT("F / eight-second circuit power cut")};
    for(int I=0;I<4;++I){
        const float YY=124+I*76;const int Price=ContractMatch::OrgPrice(I,PS->TeamSize);
        const bool Selected=PS->Org==I,Affordable=PS->Bank+ContractMatch::OrgPrice(PS->Org,PS->TeamSize)>=Price;
        R(710,YY,386,70,Selected?FLinearColor(.18f,.13f,.07f,1):PanelFill);R(710,YY,3,70,Selected?Gold:Edge);
        T(FString::Printf(TEXT("F%d   %s"),I+1,Services[I]),724,YY+8,1.25f,Selected?Gold:White);
        const bool Available=ContractMatch::CanHire(I,PS->TeamSize);
        RT(!Available?TEXT("2+ CREW"):Selected?TEXT("SELECTED"):FString::FromInt(Price),1084,YY+9,1.03f,Affordable?Gold:Muted);
        T(Details[I],724,YY+39,.94f,Muted);
        if(Available&&PS->bCaptain)Click(710,YY,386,70,FString::Printf(TEXT("BuyOrg%d"),I));
    }
    T(TEXT("UTILITY"),24,425,1.15f,Crew);
    const TCHAR* Names[]={TEXT("Vest + helm"),TEXT("Flash"),TEXT("HE grenade"),TEXT("Smoke")};const TCHAR* Keys[]={TEXT("V"),TEXT("Z"),TEXT("X"),TEXT("C")};
    const int Prices[]={ContractMatch::ArmourPrice,ContractMatch::GrenadePrice(0),ContractMatch::GrenadePrice(1),ContractMatch::GrenadePrice(2)};
    const bool Owned[]={P->Armour>0,P->FlashCount>0,P->HECount>0,P->SmokeCount>0};
    for(int I=0;I<4;++I){const float A=24+I*166;R(A,456,159,76,Owned[I]?FLinearColor(.075f,.15f,.18f,1):PanelFill);
        T(Keys[I],A+9,465,1.03f,Muted);T(Names[I],A+9,485,1.1f,White);
        RT(Owned[I]?TEXT("OWNED"):FString::FromInt(Prices[I]),A+148,509,.98f,Owned[I]?Crew:PS->Bank>=Prices[I]?Gold:Muted);
        Click(A,456,159,76,FString::Printf(TEXT("BuyUtility%d"),I));
    }
    T(PS->bCaptain?TEXT("YOU ARE CAPTAIN"):TEXT("CAPTAIN SELECTS CONTRACT"),710,438,1.15f,Gold);
    T(TEXT("Contracts expire when the round ends."),710,465,1.f,Muted);
    T(P->CarriedPrimary?TEXT("Your saved gun has no refund value."):TEXT("Survive to keep your primary."),710,492,1.f,Muted);
    R(24,550,1072,1,Edge);T(TEXT("V   /   50 vest points + one protected head hit. Marksman rifles can pierce helmets."),24,565,1.07f,White);
    if(GetNetMode()==NM_Standalone)
        T(TEXT("SOLO    /    ENTER  ready now       1  primary    2  sidearm    3  knife    Q  last"),24,593,1.f,Gold);
    else T(TEXT("Click items again to refund utility. Select another weapon to exchange it."),24,593,.94f,Muted);
    RT(FString::Printf(TEXT("%02ds"),GS->Seconds),1096,565,2.1f,GS->Seconds<=5?Danger:Gold);
    if(PC&&PC->FeedbackEnd>GetWorld()->GetTimeSeconds())T(PC->Feedback,24,618,.98f,Gold);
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
    Label(GS->Phase==EContractPhase::MatchOver?FString::Printf(TEXT("%s   |   Return in %ds"),GS->Result<0?TEXT("DRAW"):GS->Result==0?TEXT("BLUE WINS"):TEXT("ORANGE WINS"),GS->Seconds):GS->bRifleDuel?TEXT("First to 7  /  12 rounds maximum  /  swap every round"):TEXT("First to 7 rounds / switch sides after 6 / 6–6 draw"),X+20*S,Y+350*S,1.05f*S,Gold);
}

void AContractHUD::NotifyHitBoxClick(FName Name){
    Super::NotifyHitBoxClick(Name);auto* PC=Cast<AContractController>(PlayerOwner);if(!PC)return;
    if(PC->bSettingsOpen){PC->AdjustSetting(Name);return;}
    auto* GS=GetWorld()->GetGameState<AContractState>();auto* P=Cast<AContractCharacter>(PlayerOwner->GetPawn());
    if(GS&&GS->Phase==EContractPhase::Waiting){
        if(Name==TEXT("LobbyReady"))PC->ToggleReady();
        if(Name==TEXT("LobbySwitch"))PC->SwitchCrew();
        if(Name==TEXT("LobbyStart"))PC->StartPrivate();
        return;
    }
    if(!GS||GS->Phase!=EContractPhase::Prep||!P||!P->IsAlive()||PC->bScoreboard)return;
    const FString Key=Name.ToString();
    if(Key.StartsWith(TEXT("BuyWeapon"))&&Key.Len()==10){const int I=FCString::Atoi(*Key.Right(1));if(I>=0&&I<5)P->RequestLoadout(I);}
    else if(Key.StartsWith(TEXT("BuyOrg"))&&Key.Len()==7){const int I=FCString::Atoi(*Key.Right(1));if(I>=0&&I<4)PC->ServerOrg(I);}
    else if(Key.StartsWith(TEXT("BuyUtility"))&&Key.Len()==11){const int I=FCString::Atoi(*Key.Right(1));if(I==0)P->RequestArmour();else if(I>=1&&I<=3)P->RequestUtility(I-1);}
}
void AContractHUD::DrawSettings(float W,float H){
    auto* PC=Cast<AContractController>(PlayerOwner);if(!PC)return;
    const FLinearColor Bg(.026f,.041f,.05f,.98f),SettingsEdge(.12f,.21f,.24f,1),SettingsIce(.43f,.83f,.94f,1),SettingsMuted(.70f,.77f,.79f,1);
    Rect(0,0,W,H,FLinearColor(0,0,0,.58f));
    const float S=FMath::Min(1.f,FMath::Min(W/610.f,H/620.f));
    const float X=(W-580*S)/2,Y=(H-600*S)/2;
    auto R=[&](float A,float B,float C,float D,FLinearColor Color){Rect(X+A*S,Y+B*S,C*S,D*S,Color);};
    auto T=[&](const FString& V,float A,float B,float Scale,FLinearColor Color){Label(V,X+A*S,Y+B*S,Scale*S,Color);};
    auto Button=[&](const TCHAR* Name,const FString& Value,float A,float B,float Width){
        R(A,B,Width,32,SettingsEdge);T(Value,A+10,B+7,1.05f,SettingsIce);
        Hit(X+A*S,Y+B*S,Width*S,32*S,FName(Name));
    };
    R(0,0,580,600,Bg);R(0,0,580,3,SettingsIce);T(TEXT("CONTRACT / SETTINGS"),24,19,1.55f,SettingsIce);
    T(TEXT("Changes apply immediately and save locally. F10 to return."),24,49,.92f,SettingsMuted);
    struct Row{const TCHAR* Label;FString Value;const TCHAR* Less;const TCHAR* More;};
    const Row Rows[]={
        {TEXT("Mouse sensitivity"),FString::Printf(TEXT("%.2f"),PC->Sensitivity),TEXT("SensLess"),TEXT("SensMore")},
        {TEXT("Horizontal FOV"),FString::Printf(TEXT("%.0f"),PC->Fov),TEXT("FovLess"),TEXT("FovMore")},
        {TEXT("Game volume"),FString::Printf(TEXT("%.0f%%"),PC->Volume*100),TEXT("VolLess"),TEXT("VolMore")},
        {TEXT("Crosshair length"),FString::Printf(TEXT("%.0f"),PC->CrosshairSize),TEXT("SizeLess"),TEXT("SizeMore")},
        {TEXT("Crosshair gap"),FString::Printf(TEXT("%.0f"),PC->CrosshairGap),TEXT("GapLess"),TEXT("GapMore")}
    };
    for(int I=0;I<5;++I){const float B=83+I*40;T(Rows[I].Label,24,B+8,1.1f,SettingsMuted);Button(Rows[I].Less,TEXT("-"),340,B,38);T(Rows[I].Value,397,B+7,1.1f,SettingsIce);Button(Rows[I].More,TEXT("+"),514,B,38);}
    T(TEXT("Invert vertical mouse"),24,293,1.1f,SettingsMuted);Button(TEXT("Invert"),PC->bInvertY?TEXT("ON"):TEXT("OFF"),423,283,129);
    T(TEXT("Dynamic crosshair"),24,333,1.1f,SettingsMuted);Button(TEXT("Dynamic"),PC->bDynamicCrosshair?TEXT("ON"):TEXT("OFF"),423,323,129);
    R(24,367,528,1,SettingsEdge);
    auto* Video=GEngine?GEngine->GetGameUserSettings():nullptr;
    const auto Mode=Video?Video->GetFullscreenMode():EWindowMode::Windowed;
    T(TEXT("Display mode"),24,380,1.0f,SettingsMuted);
    Button(TEXT("DisplayMode"),Mode==EWindowMode::Windowed?TEXT("WINDOWED"):Mode==EWindowMode::Fullscreen?TEXT("FULLSCREEN"):TEXT("BORDERLESS"),175,371,167);
    const float Limit=GEngine&&GEngine->GetGameUserSettings()?GEngine->GetGameUserSettings()->GetFrameRateLimit():0.f;
    Button(TEXT("FPSLimit"),Limit<1?TEXT("FPS UNCAPPED"):FString::Printf(TEXT("FPS %.0f"),Limit),378,371,174);
    const FIntPoint Size=Video?Video->GetScreenResolution():FIntPoint::ZeroValue;
    T(TEXT("Resolution"),24,422,1.05f,SettingsMuted);
    Button(TEXT("ResLess"),TEXT("<"),302,414,38);
    T(FString::Printf(TEXT("%d x %d"),Size.X,Size.Y),356,422,1.05f,SettingsIce);
    Button(TEXT("ResMore"),TEXT(">"),514,414,38);
    T(TEXT("Brightness   /   EV"),24,465,1.05f,SettingsMuted);
    Button(TEXT("Darker"),TEXT("-"),302,457,38);
    T(FString::Printf(TEXT("%+.2f"),PC->ExposureEV),380,465,1.05f,SettingsIce);
    Button(TEXT("Brighter"),TEXT("+"),514,457,38);
    T(TEXT("Select FULLSCREEN for lower resolutions without a window."),24,498,.9f,SettingsMuted);
    R(24,525,528,1,SettingsEdge);Button(TEXT("Reset"),TEXT("DEFAULTS"),24,540,138);
    if(!GetWorld()->GetMapName().Contains(TEXT("Contract_Menu")))Button(TEXT("Leave"),TEXT("MAIN MENU"),192,540,148);
    Button(TEXT("Close"),TEXT("DONE"),360,540,192);
}

// Lives on the local controller so the killing impact cannot vanish with a
// pawn, an immediate spectator switch or a coalesced health replication.
void AContractHUD::DrawIncoming(float W,float H){
    const auto* PC=Cast<AContractController>(PlayerOwner);
    if(!PC)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto& Stack=PC->Incoming;
    const auto& Latest=Stack.recent[0];
    if(Latest.Fade(Now)<=0)return;
    const float MX=W*.5f,MY=H*.5f;
    const float Pulse=Latest.Pulse(Now)*Latest.Weight();
    if(Pulse>.001f){
        for(int I=0;I<12;++I){
            const float EdgeWeight=1-I/12.f;
            const FLinearColor Wash(.81f,.028f,.013f,(.44f*EdgeWeight*EdgeWeight+.018f)*Pulse);
            const float DX=W*.0125f,DY=H*.013f;
            Rect(I*DX,0,DX+1,H,Wash);Rect(W-(I+1)*DX,0,DX+1,H,Wash);
            Rect(0,I*DY,W,DY+1,Wash);Rect(0,H-(I+1)*DY,W,DY+1,Wash);
        }
    }
    const float Yaw=PC->GetControlRotation().Yaw;
    int Seen=0;
    for(int I=0;I<3;++I){
        const auto& Hit=Stack.recent[I];
        const float Fade=Hit.Fade(Now)*(I==0?1.f:.62f);
        if(Fade<=0||Hit.sector>=ContractFeedback::UnknownBearing||(Seen&(1<<Hit.sector)))continue;
        Seen|=1<<Hit.sector;
        const float Middle=FMath::DegreesToRadians(Hit.sector*45.f-Yaw);
        const float Radius=103.f+17.f*Hit.Pulse(Now);
        const FLinearColor Tint=Hit.shell?FLinearColor(1,.60f,.08f,Fade):FLinearColor(1,.065f,.026f,Fade);
        for(int J=-12;J<12;++J){
            const float A=Middle+J*.047f,B=A+.049f;
            const float Thick=(3.f+8.f*Hit.Weight())*(1.f-FMath::Abs(J+.5f)/14.f);
            const float X1=MX+Radius*FMath::Sin(A),Y1=MY-Radius*FMath::Cos(A);
            const float X2=MX+Radius*FMath::Sin(B),Y2=MY-Radius*FMath::Cos(B);
            Line(X1,Y1,X2,Y2,FLinearColor(.024f,.004f,.004f,.83f*Fade),Thick+3);
            Line(X1,Y1,X2,Y2,Tint,Thick);
        }
        const float DX=FMath::Sin(Middle),DY=-FMath::Cos(Middle);
        Line(MX+DX*(Radius-13),MY+DY*(Radius-13),MX+DX*(Radius+9),MY+DY*(Radius+9),FLinearColor(1,.95f,.82f,Fade),3.f);
    }
    const float A=Latest.Fade(Now);
    if(Latest.lethal){
        Rect(MX-156,MY-179,312,36,FLinearColor(.14f,.019f,.015f,.92f*A));
        Center(FString::Printf(TEXT("ELIMINATED   /   %s   -%d HP"),Latest.head?TEXT("HEAD"):TEXT("HIT"),Stack.total),
            MX,MY-172,1.1f,FLinearColor(1,.91f,.78f,A));
    }else{
        const TCHAR* Note=Latest.shell?TEXT("HELMET BROKEN"):Latest.head?TEXT("HEAD HIT"):Latest.plate?TEXT("VEST HIT"):TEXT("HIT");
        Rect(MX-102,MY+141,204,31,FLinearColor(.021f,.025f,.034f,.88f*A));
        Center(FString::Printf(TEXT("-%d HP    /    %s"),Stack.total,Note),MX,MY+146,1.08f,FLinearColor(1,.91f,.78f,A));
    }
}
