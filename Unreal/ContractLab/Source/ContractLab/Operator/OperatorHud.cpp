// Everything drawn over the game. Layout is in units of a 1080-high screen.
#include "OperatorArmory.h"
#include "OperatorDoubleCross.h"
#include "OperatorCharacter.h"
#include "OperatorGrenade.h"
#include "OperatorGun.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorPen.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
using FPen=FOperatorPen;
bool ShowSpendRequest(const AOperatorPlayer* PS,const AOperatorController* PC,const AOperatorState* GS){
    return PS&&PS->Plan.RequestId&&GS->Phase==EOperatorPhase::Ready&&!PC->bScoreboard;
}
// In 1080-high HUD units the player bars end at 70 and the shop perk starts at 110.
constexpr float ScoreTop=10,CompactHeight=60,RequestTop=ScoreTop+CompactHeight+4,RequestHeight=32;
static_assert(RequestTop+RequestHeight<110);
void DrawSpendRequest(const FPen& Pen,const FString& Line,float RadarRight){
    // At narrow aspect ratios allow a long quote to extend over the map
    // before shrinking the text below 14. Keep the action key on screen.
    const float Available=Pen.W-56.f;
    const float BesideRadar=Pen.W-28.f-FMath::Max(28.f,RadarRight+12.f);
    const float Wide=FMath::Min(Available,FMath::Max(Pen.Measure(Line,14)+24.f,FMath::Min(1440.f,BesideRadar)));
    if(Wide<=0)return;
    const float Start=FMath::Clamp(RadarRight+12.f,(Pen.W-Wide)/2,Pen.W-28.f-Wide);
    // Measure at the rendered font size. Rounding to a pixel matters at 720p.
    float Font=24;
    while(Font>10&&Pen.Measure(Line,Font)>Wide-24)Font-=1;
    Pen.Box(Start,RequestTop,Wide,RequestHeight,FPen::Plate(.98f));
    Pen.Box(Start,RequestTop,4,RequestHeight,FPen::Alert());
    Pen.Text(Line,Start+Wide/2,RequestTop+(RequestHeight-Font)/2,Font,FPen::Alert(),.5f);
}
FLinearColor Fade(FLinearColor C,float A){C.A*=A;return C;}
const FOperatorPlan* PlanOf(const AOperatorController* PC){const auto* PS=PC->GetPlayerState<AOperatorPlayer>();return PS&&PS->Team>=0?&PS->Plan:nullptr;}
bool Attacks(const AOperatorController* PC,const AOperatorState* GS){const auto* PS=PC->GetPlayerState<AOperatorPlayer>();return PS&&PS->Team==GS->Attack;}
/** Something is under way at this site, and this player has a way of knowing. */
bool Hot(const AOperatorController* PC,const AOperatorState* GS,int32 I){
    if(GS->RelaySite==I&&GS->RelayEnds>0)return true;
    if(GS->FuseSite==I||GS->SignalUntil[I]>0)return true;
    const auto* P=PlanOf(PC);if(P&&!Attacks(PC,GS)&&P->Seen==OperatorContracts::None)return false;
    return (GS->Taking[I]==1||GS->Taking[I]==2)&&GS->Capture[I]>0;
}
FLinearColor SiteInk(const AOperatorController* PC,const AOperatorState* GS,int32 I){return GS->RelaySite==I?FPen::Team(1-GS->Attack):!Hot(PC,GS,I)?FPen::Ink():GS->FuseSite!=I&&GS->Taking[I]==2?FPen::Alert():FPen::Team(GS->Attack);}
/** What this player's own contract calls the site: easy or hard, strong or weak. */
const TCHAR* Tag(const AOperatorController* PC,const AOperatorState* GS,int32 I){
    if(GS->RelaySite==I){
        if(GS->RelayEnds>0||GS->FuseEnds-GS->GetServerWorldTimeSeconds()>OperatorDoubleCross::Shutdown)return TEXT("RELAY");
        return TEXT("OFFLINE");
    }
    const auto* P=PlanOf(PC);if(!P||P->Job==OperatorContracts::None)return TEXT("");
    const bool Second=OperatorContracts::GoalIndex(P->Job,I)==1;return Attacks(PC,GS)?(Second?TEXT("HARD"):TEXT("EASY")):Second?TEXT("WEAK"):TEXT("STRONG");
}
UTexture2D* Weapon(uint8 Item){const auto* W=Item<OperatorArmory::Guns?OperatorArmory::Gun(Item):nullptr;return W?W->Icon.Get():nullptr;}
void Picture(const FPen& Pen,UCanvas* Canvas,UTexture2D* Art,float X,float Y,float W,float H,FLinearColor Ink){
    FCanvasTileItem Tile(FVector2D(X,Y)*Pen.S,Art->GetResource(),FVector2D(W,H)*Pen.S,Ink);Tile.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Tile);
}
}

void AOperatorHUD::DrawHUD(){
    auto* PC=Cast<AOperatorController>(PlayerOwner);
    if(PC&&PC->bSettingsOpen){Super::DrawHUD();return;}
    AHUD::DrawHUD();
    if(!Canvas||!PC||Canvas->ClipY<100)return;
    const FPen Pen(Canvas);const auto* GS=GetWorld()->GetGameState<AOperatorState>();
    if(PC->bFrameStats&&!PC->FrameReadout.IsEmpty()){
        Pen.Box(Pen.W-221,8,213,28,FPen::Plate(.82f));
        Pen.Text(PC->FrameReadout,Pen.W-18,10,19,FPen::Ink(),1.f);
    }
    // While spectating, the readouts belong to whoever is being watched.
    const auto* C=Cast<AOperatorCharacter>(PC->GetViewTarget());
    if(!C&&!GS)C=Cast<AOperatorCharacter>(PC->GetPawn());
    const bool Buying=PC->bShopOpen;
    if(const float White=C?C->DazzleNow():0;White>0)Pen.Box(0,0,Pen.W,Pen.H,FLinearColor(.96f,.97f,1,White));
    const bool Reading=GS&&(GS->bBriefing||PC->bGuide)&&!PC->bScoreboard;
    if(Reading){DrawGuide(Pen,PC,GS);return;}
    const auto* Me=PC->GetPlayerState<AOperatorPlayer>();const bool Choosing=GS&&GS->Phase==EOperatorPhase::Ready&&!GS->bLocked&&!PC->bScoreboard&&Me&&Me->Team>=0;
    if(Choosing||Buying)Pen.Box(0,0,Pen.W,Pen.H,FLinearColor(.004f,.008f,.013f,.72f));   // The world steps back while there is something to read.
    if(GS){if(!Choosing){if(!Buying&&!PC->bScoreboard){DrawWorldMarks(Pen,PC,GS);DrawGoalMarks(Pen,PC,GS);}}PaintRings(PC,GS);}
    if(C){if(!Choosing&&!Buying)DrawAim(Pen,PC,C);if(!Choosing&&!(Buying&&GS&&Me&&Me->Plan.bBuyGuide))DrawVitals(Pen,PC,C,!Buying);DrawPrompt(Pen,C);}
#if !UE_BUILD_SHIPPING
    if(const auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>();PC->bCombat&&C&&C==PC->GetPawn()&&C->IsAlive()&&!Choosing&&!Buying&&!PC->bScoreboard&&!(Range&&(Range->M4Trial.Active()||(Range->StartTrial.enabled&&!Range->StartTrial.Done()))))DrawCombat(Pen,PC,C);   // Its numbers would give a blind trial away.
#endif
    if(GS){if(!Choosing)DrawRadar(Pen,PC,GS);DrawScore(Pen,PC,GS);DrawFeed(Pen,PC,GS);if(Choosing)DrawPlanning(Pen,PC,GS);else{DrawContract(Pen,PC,GS);if(Buying)DrawShop(Pen,PC,GS);else{DrawMessages(Pen,PC,GS);DrawRadio(Pen,PC,GS);}}if(PC->bScoreboard||GS->Phase==EOperatorPhase::Finished)DrawBoard(Pen,PC,GS);
        if(ShowSpendRequest(Me,PC,GS)){
            const float RadarRight=!Choosing&&Plan.bIsValid&&Plan.Max.X>Plan.Min.X
                ?44.f+300.f*float((Plan.Max.Y-Plan.Min.Y)/(Plan.Max.X-Plan.Min.X)):0.f;
            DrawSpendRequest(Pen,Me->Plan.RequestText,RadarRight);
        }
        return;}
    if(Buying){DrawShop(Pen,PC,nullptr);return;}
    if(C)Pen.Text(FString::Printf(TEXT("%.1f m/s"),C->GetVelocity().Size2D()/100),Pen.W/2,Pen.H-64,24,FPen::Soft(),.5f);
#if !UE_BUILD_SHIPPING
    if(const auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>();Range && Range->StartTrial.enabled){
        Range->DrawTrial(Pen);
        return;
    }
    if(const auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>();Range&&Range->M4Trial.enabled){
        Range->DrawM4Trial(Pen,C);
        if(const auto* Mark=Range->Dummy(0);Mark&&Range->M4Trial.Active()&&Mark->IsAlive()){
            const FVector P=Project(Mark->Eye()+FVector(0,0,42));
            if(P.Z>0)Pen.Diamond(P.X/Pen.S,P.Y/Pen.S,7,FLinearColor(.30f,.94f,.74f));
        }
        return;
    }
#endif
    if(!PC->bHelp)return;
    const TCHAR* Lines[]={TEXT("WASD move   Space or wheel jump   Shift walk   Ctrl crouch"),TEXT("1 rifle   2 pistol   3 knife   Q last   R reload   Z X C V grenades"),TEXT("B any gun   F8 incoming fire   T reset   F10 settings   F5 hide help")};
    for(int32 I=0;I<3;++I)Pen.Text(Lines[I],48,40+I*30,24,FPen::Ink(),0,false);
}

void AOperatorHUD::DrawAim(const FPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C){
    const float X=Pen.W/2,Y=Pen.H/2,Now=GetWorld()->GetTimeSeconds();const auto* W=C->Gun->Weapon();
    if(C->NadeAim>=0&&C->IsAlive()){   // Where the grenade would go, bounces and all.
        FVector P,V;AOperatorGrenade::Launch(C,C->GetControlRotation().Vector(),P,V,C->NadePin==2);bool Ground=false,Hit=false;const FLinearColor Ink=FPen::Alert();
        const float Fuse=C->NadeAim==AOperatorGrenade::Flash?1.5f:C->NadeAim==AOperatorGrenade::Frag?1.7f:2.4f;
        for(int32 I=0;I<Fuse/AOperatorGrenade::StepTime&&!Ground;++I){
            AOperatorGrenade::Step(GetWorld(),P,V,Ground,Hit);const FVector Q=Project(P);if(Q.Z<=0)continue;
            if(Hit)Pen.Diamond(Q.X/Pen.S,Q.Y/Pen.S,6,FPen::Ink());else if(I%4==0){Pen.Diamond(Q.X/Pen.S,Q.Y/Pen.S,6,FLinearColor(0,0,0,.6f));Pen.Diamond(Q.X/Pen.S,Q.Y/Pen.S,4,Ink);}
            if(Hit&&C->NadeAim==AOperatorGrenade::Fire&&V.Z>=0)break;
        }
        const FVector Q=Project(P);if(Q.Z>0){Pen.Diamond(Q.X/Pen.S,Q.Y/Pen.S,11,FLinearColor(0,0,0,.7f));Pen.Diamond(Q.X/Pen.S,Q.Y/Pen.S,8,Ink);}
    }
    if(C->NadeAim>=0&&C->IsAlive()){
        const FString Say=FString(OperatorArmory::Nade(C->NadeAim).Name)+(C->NadePin?TEXT("   Let go to throw"):TEXT("   Left mouse throw   Right mouse short lob   1 put away"));const float Wide=Pen.Measure(Say,24)+28,YY=Pen.H*.64f;
        Pen.Box(X-Wide/2,YY,Wide,38,FPen::Plate(.72f));Pen.Box(X-Wide/2,YY,3,38,FPen::Alert());Pen.Text(Say,X,YY+4,24,FPen::Ink(),.5f);
        Pen.Box(X-1.5f,Y-1.5f,3,3,FPen::Ink());return;
    }
    if(C->IsAlive()&&!C->bUnarmed){
        if(C->Gun->IsScoped()){   // Dark all round, with fine lines through the middle.
            const float R=Pen.H*.46f;for(int32 I=0;I<72;++I){
                const float A=I*PI/36,B=A+PI/36+.004f;const FVector2D P(X+FMath::Cos(A)*R,Y+FMath::Sin(A)*R),Q(X+FMath::Cos(B)*R,Y+FMath::Sin(B)*R),P2(X+FMath::Cos(A)*Pen.W,Y+FMath::Sin(A)*Pen.W),Q2(X+FMath::Cos(B)*Pen.W,Y+FMath::Sin(B)*Pen.W);
                Pen.Triangle(P,P2,Q2,FLinearColor(0,0,0,1));Pen.Triangle(P,Q2,Q,FLinearColor(0,0,0,1));
            }
            const float Off=FMath::Tan(FMath::DegreesToRadians(C->Gun->SpreadNow()))/FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle()*.5f))*Pen.W*.5f;
            const float Soft=FMath::Clamp(1-Off/80,.25f,1.f);
            Pen.Box(X-R,Y-.7f,2*R,1.4f,FLinearColor(0,0,0,Soft));Pen.Box(X-.7f,Y-R,1.4f,2*R,FLinearColor(0,0,0,Soft));Pen.Box(X-1.5f,Y-1.5f,3,3,FPen::Warn());
        }else if(W&&W->Zoom>0){Pen.Box(X-2,Y-2,4,4,FPen::Ink());}   // No help aiming from the hip.
        else{
        // The gap is the real spread cone, projected at the current field of view.
        const float Cone=FMath::Tan(FMath::DegreesToRadians(C->Gun->SpreadNow()))/FMath::Tan(FMath::DegreesToRadians(PC->Fov*.5f))*Pen.W*.5f;
        const float Gap=PC->bDynamicCrosshair?PC->CrosshairGap*.6f+Cone:PC->CrosshairGap,Len=PC->CrosshairSize,T=2,One=1/Pen.S;
        auto Arm=[&](float BX,float BY,float BW,float BH){Pen.Box(BX-One,BY-One,BW+2*One,BH+2*One,FLinearColor(0,0,0,.7f));Pen.Box(BX,BY,BW,BH,FPen::Ink());};
        Arm(X-Gap-Len,Y-T/2,Len,T);Arm(X+Gap,Y-T/2,Len,T);Arm(X-T/2,Y-Gap-Len,T,Len);Arm(X-T/2,Y+Gap,T,Len);
        }
        if(W&&C->Gun->IsReloading()){
            Pen.Box(X-62,Y+56,124,8,FPen::Plate());Pen.Bar(X-60,Y+58,120,4,C->Gun->ReloadAge()/FMath::Max(.1f,W->ReloadTime),FPen::Ink());
        }else if(W&&C->Gun->Loaded()<=W->Magazine/5&&C->Gun->Spare()>0)Pen.Text(C->Gun->Loaded()?TEXT("LOW AMMO"):TEXT("RELOAD"),X,Y+52,22,FPen::Alert(),.5f);
    }
    // Only a server confirmation starts either cue. Leave the sight picture open.
    if(const float Age=Now-C->HitAt;Age>=0&&Age<.21f){
        const float Alpha=1-FMath::Clamp((Age-.045f)/.165f,0.f,1.f);
        const FLinearColor Ink=Fade(C->bHitHead?FPen::Alert():C->bHitKill?FPen::Warn():FPen::Ink(),Alpha);
        const float In=10+5*FMath::Square(FMath::Max(0.f,1-Age/.085f));
        const float Out=In+(C->bHitKill?12:C->bHitHead?10:7);
        for(int32 I=0;I<4;++I){
            const float A=I&1?1:-1,B=I&2?1:-1;
            const FVector2D Start(X+A*In,Y+B*In),End(X+A*Out,Y+B*Out);
            Pen.Line(Start,End,FPen::Plate(.75f*Alpha),5);
            Pen.Line(Start,End,Ink,C->bHitKill?3.5f:2.5f);
        }
    }
    if(const float Age=Now-C->FinishAt;Age>=0&&Age<.54f){
        const float Alpha=FMath::Min(1.f,(.54f-Age)/.29f);
        const float Pop=FMath::Square(FMath::Max(0.f,1-Age/.13f));
        const float Y0=Y+34+Pop*7;
        const auto Ink=Fade(C->bFinishHead?FPen::Alert():FPen::Warn(),Alpha);
        for(float Side:{-1.f,1.f}){
            const FVector2D Tip(X,Y0+6),Wing(X+Side*(13+Pop*6),Y0);
            Pen.Line(Tip,Wing,FPen::Plate(.8f*Alpha),6);
            Pen.Line(Tip,Wing,Ink,3);
        }
        if(C->bFinishHead)Pen.Diamond(X,Y0-3,4,Ink);
    }
    const bool Down=!C->IsAlive();if(Down&&C!=PC->GetPawn())return;
    // Where it came from: the edge of the screen on that side, and a wedge round the crosshair for each shooter. Both turn with you.
    float Side[4]={0,0,0,0};const float View=PC->PlayerCameraManager->GetCameraRotation().Yaw;   // Top, right, bottom, left.
    const float Last=Down?2.5f:2.f;
    for(const auto& H:C->Hurts){
        const float Age=Now-H.At;if(Age>Last)continue;
        const float Yaw=FMath::DegreesToRadians(FRotator::NormalizeAxis((-H.Way).Rotation().Yaw-View)),Sin=FMath::Sin(Yaw),Cos=FMath::Cos(Yaw);
        const float Flash=FMath::Clamp(1-Age/.8f,0.f,1.f);const float Part[4]={Cos,Sin,-Cos,-Sin};
        for(int32 I=0;I<4;++I)Side[I]=FMath::Max(Side[I],Flash*FMath::Square(FMath::Max(0.f,Part[I])));
        const float A=FMath::Min(1.f,(Last-Age)*1.6f),Pop=1+.25f*FMath::Clamp(1-Age/.12f,0.f,1.f),In=168*Pop,Out=In+26;
        auto At=[&](float Turn,float R){return FVector2D(X+FMath::Sin(Yaw+Turn)*R,Y-FMath::Cos(Yaw+Turn)*R);};
        auto Wedge=[&](float Half,float R0,float R1,float Tip,const FLinearColor& Tone){   // Thick in the middle, thin at the ends, with a point.
            constexpr int32 N=12;auto Thin=[&](int32 K){return FMath::Lerp(R0,R1,.35f+.65f*(1-FMath::Abs(2.f*K/N-1)));};
            for(int32 K=0;K<N;++K){const float T0=Half*(2.f*K/N-1),T1=Half*(2.f*(K+1)/N-1);Pen.Triangle(At(T0,R0),At(T0,Thin(K)),At(T1,Thin(K+1)),Tone);Pen.Triangle(At(T0,R0),At(T1,Thin(K+1)),At(T1,R0),Tone);}
            Pen.Triangle(At(-.075f,R1-2),At(0,Tip),At(.075f,R1-2),Tone);};
        Wedge(.40f,In-4,Out+4,Out+30,FLinearColor(0,0,0,.6f*A));
        Wedge(.37f,In,Out,Out+22,FLinearColor(1.f,.035f,.02f,A));
    }
    const float Low=!Down&&C->Health<30?.12f:0.f;
    for(int32 S=0;S<4;++S)if(const float Pulse=FMath::Max(.62f*Side[S],Low);Pulse>.01f)for(int32 I=0;I<20;++I){
        const float B=9,D=I*B;const FLinearColor R(.85f,.02f,.01f,Pulse*FMath::Square(1-I/20.f));
        if(S==0)Pen.Box(0,D,Pen.W,B,R);else if(S==2)Pen.Box(0,Pen.H-D-B,Pen.W,B,R);else if(S==3)Pen.Box(D,0,B,Pen.H,R);else Pen.Box(Pen.W-D-B,0,B,Pen.H,R);
    }
}

void AOperatorHUD::DrawVitals(const FPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C,bool bGear){
    // One line along the bottom, without boxes: money, armour, health, the team's sign, rounds.
    const float Mid=Pen.W/2,Y=Pen.H-86;const FLinearColor Tone=FPen::Tone(C->Team),Dim=Fade(FPen::Ink(),.68f);
    for(int32 I=0;I<15;++I)Pen.Box(0,Pen.H-150+I*10,Pen.W,10,FLinearColor(0,0,0,.03f*I));   // A soft floor, so the figures read over anything.
    if(const auto* P=PlanOf(PC)){Pen.Text(P->Bank<0?TEXT("TEAM OWES"):TEXT("TEAM BANK"),36,Y-2,17,FPen::Soft());Pen.Text(TEXT("$")+FText::AsNumber(FMath::Abs(P->Bank)).ToString(),36,Y+14,46,P->Bank<0?FPen::Warn():Tone);}
    if(!C->IsAlive()&&C!=PC->GetPawn())return;   // Watching someone who is down: there is nothing to read.
    const int32 Health=FMath::CeilToInt(C->Health);const FLinearColor Vital=Health<=30?FPen::Warn():Tone;
    Pen.Text(FString::FromInt(Health),Mid-262,Y,62,Vital,.5f);Pen.Bar(Mid-302,Y+64,80,5,Health/100.f,Vital);
    if(C->Armor){
        const float SX=Mid-346,SY=Y+36;const FVector2D Edge[]={{SX-19,SY-22},{SX+19,SY-22},{SX+19,SY+6},{SX,SY+25},{SX-19,SY+6}};
        for(int32 I=0;I<5;++I)Pen.Line(Edge[I],Edge[(I+1)%5],Tone,2.5f);
        Pen.Text(FString::FromInt(C->Armor),SX,SY-16,24,Tone,.5f);if(C->bHelmet){Pen.Box(SX-12,SY-32,24,5,Tone);Pen.Box(SX-16,SY-28,5,4,Tone);Pen.Box(SX+11,SY-28,5,4,Tone);}
    }
    const auto* GS=GetWorld()->GetGameState<AOperatorState>();
    if(GS&&C->Team>=0&&C==PC->GetPawn()){   // Attackers wear an arrow, defenders a shield.
        const float CY=Y+38;Pen.Box(Mid-200,CY,166,1.5f,Fade(Tone,.45f));Pen.Box(Mid+34,CY,166,1.5f,Fade(Tone,.45f));
        for(int32 I=0;I<32;++I){const float A=I*2*PI/32,B=A+2*PI/32+.02f;Pen.Line({Mid+FMath::Cos(A)*27,CY+FMath::Sin(A)*27},{Mid+FMath::Cos(B)*27,CY+FMath::Sin(B)*27},Tone,2.5f);}
        if(C->Team==GS->Attack){Pen.Triangle({Mid,CY-15},{Mid+14,CY+3},{Mid-14,CY+3},Tone);Pen.Box(Mid-5,CY+3,10,11,Tone);}
        else{Pen.Box(Mid-12,CY-13,24,15,Tone);Pen.Triangle({Mid-12,CY+2},{Mid+12,CY+2},{Mid,CY+16},Tone);}
    }
    const auto* G=C->Gun->Weapon();if(!G)return;
    if(C->bUnarmed)Pen.Text(TEXT("NO GUN"),Mid+262,Y+14,38,FPen::Alert(),.5f);
    else if(G->Melee<=0){
        const int32 Rounds=C->Gun->Loaded();const FLinearColor Ammo=Rounds<=G->Magazine/5?FPen::Warn():Tone;
        Pen.Text(FString::FromInt(Rounds),Mid+262,Y,62,Ammo,.5f);Pen.Bar(Mid+222,Y+64,80,5,float(Rounds)/G->Magazine,Ammo);Pen.Text(FString::FromInt(C->Gun->Spare()),Mid+320,Y+19,36,Fade(Tone,.8f));
    }
    if(!bGear||!C->IsAlive())return;
    // Down the right: what is carried, with the one in hand lit and named.
    const float R=Pen.W-36;float Row=Pen.H-158;
    for(int32 I=0;I<20;++I)Pen.Box(Pen.W-200+I*10,Pen.H-330,10,180,FLinearColor(0,0,0,.018f*I));
    for(int32 I=2;I>=0;--I){
        const uint8 Item=I==2?OperatorArmory::Knife:C->Gun->Held(I);const auto* W=Item==OperatorArmory::None?nullptr:OperatorArmory::Gun(Item);if(!W)continue;
        const bool On=I==C->Gun->InHand()&&!C->bUnarmed;const FLinearColor Ink=On?Tone:Dim;
        if(On){Row-=26;Pen.Text(W->DisplayName.ToString(),R-24,Row+26,22,FPen::Ink(),1);}
        if(W->Icon&&I<2){FCanvasTileItem Art(FVector2D(R-24-128,Row-22)*Pen.S,W->Icon->GetResource(),FVector2D(128,48)*Pen.S,Ink);Art.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Art);}
        else{const float KX=R-24;Pen.Box(KX-30,Row-2,30,8,Ink);Pen.Box(KX-35,Row-6,4,16,Ink);Pen.Box(KX-74,Row-2,39,7,Ink);Pen.Triangle({KX-74,Row-2},{KX-74,Row+5},{KX-90,Row-2},Ink);}
        Pen.Text(FString::FromInt(I+1),R,Row-24,20,On?FPen::Ink():Dim,1);Row-=I==2?46:56;
    }
    float X=R-20;
    for(int32 K=3;K>=0;--K)if(C->Nades[K]){
        const bool Held=C->NadeAim==K;Pen.Grenade(X,Y+44,K,Held?FPen::Alert():Tone,1,.72f);const auto& N=OperatorArmory::Nade(K);
        Pen.Text(N.Key,X+20,Y,19,FPen::Ink(),.5f);if(C->Nades[K]>1)Pen.Text(FString::Printf(TEXT("x%d"),C->Nades[K]),X+20,Y+46,18,FPen::Ink(),.5f);X-=62;
    }
    if(C->bKit)Pen.Bag(X-4,Y+42,FLinearColor(.42f,.92f,.52f),.72f);
}

void AOperatorHUD::DrawScore(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const float X=Pen.W/2,Y=ScoreTop;const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Mine=PS?PS->Team:-1;
    const int32 Left=FMath::CeilToInt(GS->Left());const bool Live=GS->Phase==EOperatorPhase::Live;
    const AOperatorCharacter* Seats[2][5]={};int32 Up[2]={0,0};
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->Team>=0&&It->Team<2&&It->Seat<5&&It->GetPlayerState()){Seats[It->Team][It->Seat]=*It;Up[It->Team]+=It->IsAlive();}
    // Keep the timer fixed. During a request the points and living counts flank it.
    const bool Compact=ShowSpendRequest(PS,PC,GS);
    const float HalfWidth=Compact?104.f:60.f;
    const FLinearColor Divider(1,1,1,.2f);
    Pen.Box(X-HalfWidth,Y,2*HalfWidth,Compact?CompactHeight:98.f,FPen::Plate(.6f));
    if(Compact){
        Pen.Box(X-55,Y,1,CompactHeight,Divider);Pen.Box(X+54,Y,1,CompactHeight,Divider);
    }else{
        Pen.Box(X-60,Y+42,120,1,Divider);Pen.Box(X-.5f,Y+42,1,56,Divider);
    }
    Pen.Text(GS->Phase==EOperatorPhase::Waiting?FString(TEXT("--")):FString::Printf(TEXT("%d:%02d"),Left/60,Left%60),X,Y,40,GS->bLastPush||(Live&&Left<=15)?FPen::Warn():FPen::Ink(),.5f);
    for(int32 T=0;T<2;++T){
        const float Way=T?1:-1;const FLinearColor Tone=FPen::Tone(T);
        const float ScoreX=X+Way*(Compact?80:30),AliveY=Y+(Compact?33:73);
        Pen.Text(FString::FromInt(T?GS->Orange:GS->Blue),ScoreX,Y+(Compact?0:40),Compact?32:36,Tone,.5f);
        Pen.Diamond(ScoreX-9,AliveY+11,4,Fade(Tone,.8f));Pen.Text(FString::FromInt(Up[T]),ScoreX+5,AliveY,19,Fade(Tone,.8f),.5f);
        for(int32 I=0;I<5;++I){
            const auto* C=Seats[T][I];if(!C)continue;
            const float TX=X+Way*(HalfWidth+10+I*58)-(T?0:52);const bool Lives=C->IsAlive(),You=C->GetPlayerState()==PS;
            Pen.Box(TX,Y,52,52,FPen::Plate(Lives?.72f:.33f));
            if(Lives){
                Pen.Box(TX,Y,52,4,You?FPen::Ink():Tone);
                if(You)Pen.Box(TX,Y+4,52,48,Fade(Tone,.24f));
            }else Pen.Line(FVector2D(TX+10,Y+42),FVector2D(TX+42,Y+10),Fade(Tone,.65f),3);
            Pen.Text(You?FString(TEXT("YOU")):C->GetPlayerState()->GetPlayerName().Left(1).ToUpper(),TX+26,Y+(You?11:6),You?25:34,Lives?FPen::Ink():FLinearColor(1,1,1,.2f),.5f);
            // Only your own side's health and kits are yours to know.
            if(T==Mine&&Lives){Pen.Bar(TX,Y+56,52,4,C->Health/100.f,FPen::Ink());if(C->bKit)Pen.Bag(TX+42,Y+43,FLinearColor(.42f,.92f,.52f),.28f);}
        }
    }
    if(GS->Round>0&&(GS->Phase!=EOperatorPhase::Ready||GS->bLocked))Pen.Text(FString::Printf(TEXT("Round %d%s"),GS->Round,Mine<0?TEXT(""):Mine==GS->Attack?TEXT("  Attacking"):TEXT("  Defending")),28,350,25,FPen::Tone(Mine));
    float Row=Y+110;
    if(GS->Phase!=EOperatorPhase::Live)return;
    const bool Mate=Mine==GS->Attack;
    auto Status=[&](const FString& Word,const FString& Right,float Part,const FLinearColor& Tint){
        const float Tall=Part<0?40:52;Pen.Box(X-190,Row,380,Tall,FPen::Plate(.78f));Pen.Box(X-190,Row,5,Tall,Tint);
        Pen.Text(Word,X-174,Row+3,28,Tint);Pen.Text(Right,X+178,Row+3,28,FPen::Ink(),1);if(Part>=0)Pen.Bar(X-174,Row+38,352,8,Part,Tint);Row+=Tall+6;
    };
    const float Time=float(GS->GetServerWorldTimeSeconds());
    if(const float Dusk=GS->BlackAt>0?GS->BlackAt+OperatorContracts::DarkFor-Time:0;Dusk>0)Status(Time<GS->BlackAt?TEXT("LIGHTS OUT"):TEXT("BLACKOUT"),FString::Printf(TEXT("%.0f s"),FMath::CeilToFloat(Time<GS->BlackAt?GS->BlackAt-Time:Dusk)),FMath::Min(1.f,Dusk/OperatorContracts::DarkFor),FLinearColor(.62f,.70f,1.f));
    if(const auto* P=PlanOf(PC)){
        if(Time-P->SweptAt<5)Status(FString::Printf(TEXT("THEY HAVE  A %d   B %d"),P->Swept[0],P->Swept[1]),TEXT("SWEEP"),1-(Time-P->SweptAt)/5,FPen::Alert());
        if(P->Org==OperatorContracts::Vanguard&&P->OrgState==1)Status(TEXT("SIXTH MAN"),FString::Printf(TEXT("%.0f s"),FMath::CeilToFloat(FMath::Max(0.f,P->OrgAt-Time))),1-(P->OrgAt-Time)/6,FPen::Team(Mine));
    }
    for(int32 I=0;I<2;++I)if(GS->SignalUntil[I]>0){
        const float LeftOnDevice=FMath::Max(0.f,float(GS->SignalUntil[I]-GS->GetServerWorldTimeSeconds()));
        const auto* Fake=Mate&&PS?PS->Plan.DecoyDevice.Get():nullptr;
        const bool KnownFake=Fake&&Fake->bPlanted&&Fake->Site==I;
        const TCHAR* Order=!Mate?TEXT("HOLD E TO DEFUSE"):KnownFake?TEXT("DECOY"):TEXT("GUARD IT");
        Status(FString::Printf(TEXT("%s   %s"),I?TEXT("B"):TEXT("A"),Order),
            FString::Printf(TEXT("%.0f s"),FMath::CeilToFloat(LeftOnDevice)),LeftOnDevice/OperatorContracts::Fuse,
            KnownFake?FPen::Alert():FPen::Warn());
    }
    if(GS->FuseSite>=0&&GS->FuseEnds>0){
        const float Fuse=FMath::Max(0.f,float(GS->FuseEnds-GS->GetServerWorldTimeSeconds()));
        Status(FString::Printf(TEXT("BOMB AT %s  %s"),GS->FuseSite?TEXT("B"):TEXT("A"),Mate?TEXT("GUARD IT"):TEXT("DEFUSE IT")),FString::Printf(TEXT("%.0f s"),FMath::CeilToFloat(Fuse)),Fuse/(GS->RelaySite>=0?OperatorDoubleCross::Fuse:OperatorContracts::Fuse),FPen::Warn());
        if(GS->RelaySite>=0){
            const TCHAR* SiteName=GS->RelaySite?TEXT("B"):TEXT("A");
            if(GS->RelayEnds>0){
                const float RelayLeft=FMath::Max(0.f,float(GS->RelayEnds-GS->GetServerWorldTimeSeconds()));
                Status(FString::Printf(TEXT("%s  RELAY %s"),Mate?TEXT("STOP"):TEXT("COVER"),SiteName),
                    FString::Printf(TEXT("%.0f s"),FMath::CeilToFloat(RelayLeft)),1.f-RelayLeft/OperatorDoubleCross::Shutdown,FPen::Team(1-GS->Attack));
            }else if(Fuse>OperatorDoubleCross::Shutdown){
                Status(FString::Printf(TEXT("%s  RELAY %s"),Mate?TEXT("WATCH"):TEXT("HOLD E AT"),SiteName),TEXT("15 s"),-1,FPen::Alert());
            }
        }
    }else if(const auto* P=PlanOf(PC);GS->Loose>=0){
        const bool Near=P&&P->Job!=OperatorContracts::None&&Mate&&OperatorContracts::GoalAt(0,P->Job,GS->Loose).bNearExit;
        Status(!Mate?TEXT("THE TROPHY IS STOLEN"):Near?TEXT("TAKE THE TROPHY TO MID"):TEXT("TAKE THE TROPHY TO BASE"),TEXT(""),-1,Mate?FPen::Team(GS->Attack):FPen::Warn());
    }
    // Jobs that are counted rather than timed.
    bool Counted[2]={false,false};
    if(const auto* P=PlanOf(PC)){
        const uint8 Theirs=Mate?P->Job:P->Seen;
        for(int32 I=0;I<2;++I)if(Theirs!=OperatorContracts::None){
            const auto& G=OperatorContracts::GoalAt(0,Theirs,I);if(G.Work!=EOperatorWork::Cut&&G.Work!=EOperatorWork::Hunt)continue;
            Counted[I]=true;const int32 Have=FMath::RoundToInt(GS->Capture[I]*G.Need/100.f);if(!Have)continue;
            const TCHAR* Where=I?TEXT("B"):TEXT("A");
            Status(G.Work==EOperatorWork::Cut?FString::Printf(TEXT("%s  %s"),Mate?TEXT("BOXES OFF AT"):TEXT("POWER CUT AT"),Where):FString::Printf(TEXT("%s  %s"),Mate?TEXT("DOWN AT"):TEXT("THEY HUNT AT"),Where),FString::Printf(TEXT("%d / %d"),Have,G.Need),float(Have)/G.Need,Mate?FPen::Team(GS->Attack):FPen::Warn());
        }
    }
    for(int32 I=0;I<2;++I)if(GS->FuseSite<0&&GS->SignalUntil[I]<=0&&!Counted[I]&&Hot(PC,GS,I))
        Status(FString::Printf(TEXT("SITE %s  %s"),I?TEXT("B"):TEXT("A"),GS->Taking[I]==2?TEXT("CONTESTED"):Mate?TEXT("HOLDING"):TEXT("BEING HELD")),FString::Printf(TEXT("%d%%"),int32(GS->Capture[I])),GS->Capture[I]/100.f,SiteInk(PC,GS,I));
}

void AOperatorHUD::DrawWorldMarks(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    if(GS->Phase!=EOperatorPhase::Live&&GS->Phase!=EOperatorPhase::Ready)return;
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Mine=PS?PS->Team:-1;
    const FVector From=PC->PlayerCameraManager->GetCameraLocation();const FVector2D Mid(Pen.W/2,Pen.H/2);
    const bool Cut=GS->BlackBy>=0&&GS->BlackBy!=Mine&&GS->Dark()>0;   // A blackout takes the site markers from the other side.
    for(int32 I=0;I<2&&!Cut;++I){
        const FVector At=FVector(GS->SiteAt[I])+FVector(0,0,190);FVector P=Project(At);
        const bool Loud=Hot(PC,GS,I);
        if(const auto* Known=PlanOf(PC);Known&&Attacks(PC,GS)&&Known->Job!=OperatorContracts::None&&OperatorContracts::GoalAt(0,Known->Job,I).Work==EOperatorWork::Carry&&GS->Loose<0&&GS->Phase==EOperatorPhase::Live)continue;   // The trophy has its own marker.
        const FLinearColor Tint=SiteInk(PC,GS,I);
        FVector2D Q(P.X/Pen.S,P.Y/Pen.S);const bool Off=P.Z<=0||Q.X<60||Q.X>Pen.W-60||Q.Y<190||Q.Y>Pen.H-170;
        if(Off){
            if(!Loud)continue;   // Only a takeover is worth a marker at the edge of the screen.
            const float Yaw=FMath::DegreesToRadians(FRotator::NormalizeAxis((At-From).Rotation().Yaw-PC->PlayerCameraManager->GetCameraRotation().Yaw));
            Q=Mid+FVector2D(FMath::Clamp(FMath::Sin(Yaw)*Pen.W*.5f,-Pen.W/2+80,Pen.W/2-80),FMath::Clamp(-FMath::Cos(Yaw)*330.f,-320.f,320.f));
        }
        if(const int32 N=GS->RelaySite>=0?2:GS->Alarms();N&&FMath::Abs(Q.X-Mid.X)<270)Q.Y=FMath::Max(Q.Y,160.+N*58);   // Below the alarms, not behind them.
        // Step aside when the player is aiming through it.
        const float A=(Loud?1.f:.85f)*(FVector2D::Distance(Q,Mid)<110?.3f:1.f);
        Pen.Diamond(Q.X,Q.Y,25,Fade(FPen::Plate(.8f),A));Pen.Diamond(Q.X,Q.Y,21,Fade(Loud?Tint:FLinearColor(.16f,.19f,.22f),A*.9f));
        Pen.Text(I?TEXT("B"):TEXT("A"),Q.X,Q.Y-17,32,Fade(FPen::Ink(),A),.5f);
        Pen.Text(FString::Printf(TEXT("%s  %.0f m"),Tag(PC,GS,I),FVector::Dist2D(From,At)/100),Q.X,Q.Y+24,20,Fade(FPen::Ink(),A*.85f),.5f);
    }
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        if(It->Team!=Mine||Mine<0||!It->IsAlive()||*It==PC->GetViewTarget()||*It==PC->GetPawn())continue;
        const FVector P=Project(It->Eye()+FVector(0,0,26));if(P.Z<=0)continue;
        const float D=FVector::Dist(It->Eye(),From);const FVector2D Q(P.X/Pen.S,P.Y/Pen.S);const float A=FVector2D::Distance(Q,Mid)<70?.45f:1.f;
        Pen.Triangle({Q.X-9,Q.Y-10},{Q.X+9,Q.Y-10},{Q.X,Q.Y+2},Fade(FLinearColor(0,0,0,.7f),A));Pen.Triangle({Q.X-6,Q.Y-8},{Q.X+6,Q.Y-8},{Q.X,Q.Y-1},Fade(FPen::Team(Mine),A));
        if(D<900||FVector2D::Distance(Q,Mid)<150)if(const auto* Who=It->GetPlayerState())Pen.Text(Who->GetPlayerName(),Q.X,Q.Y-38,22,Fade(FPen::Ink(),A),.5f);
    }
}

void AOperatorHUD::PaintRings(const AOperatorController* PC,const AOperatorState* GS){
    // The ring on the floor shows who holds a site, in the same colours as the HUD.
    for(int32 I=0;I<2;++I)if(GS->Built[I])GS->Built[I]->Paint(Hot(PC,GS,I)?SiteInk(PC,GS,I):FLinearColor(.72f,.76f,.78f));
}

void AOperatorHUD::DrawRadar(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    if(!bPlanMade){
        bPlanMade=true;Plan=FBox2D(ForceInit);
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
            if(!It->ActorHasTag(TEXT("Plan")))continue;
            const FBox B=It->GetComponentsBoundingBox(true);const FBox2D Flat{FVector2D(B.Min),FVector2D(B.Max)};Plan+=Flat;
            Walls.Add({Flat,B.Max.Z>200});
        }
    }
    if(!Plan.bIsValid)return;
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Mine=PS?PS->Team:-1;
    // Your side's start is always at the bottom.
    const float High=300,Scale=High/(Plan.Max.X-Plan.Min.X),Wide=(Plan.Max.Y-Plan.Min.Y)*Scale,X0=36,Y0=36,Way=Mine==GS->Attack||Mine<0?1:-1;
    const FVector2D Core=Plan.GetCenter();
    auto Spot=[&](const FVector2D& P){return FVector2D(X0+Wide/2+(P.Y-Core.Y)*Scale*Way,Y0+High/2-(P.X-Core.X)*Scale*Way);};
    Pen.Box(X0-8,Y0-8,Wide+16,High+16,FPen::Plate(.8f));Pen.Frame(X0-8,Y0-8,Wide+16,High+16,Fade(FPen::Tone(Mine),.35f),1);
    const auto* Mind=PlanOf(PC);
    if(const bool Cut=GS->BlackBy>=0&&GS->BlackBy!=Mine&&GS->Dark()>0;Mind&&(Cut||Mind->bJammed)&&GS->Phase==EOperatorPhase::Live){Pen.Text(Cut?TEXT("NO POWER"):TEXT("JAMMED"),X0+Wide/2,Y0+High/2-26,46,FPen::Warn(),.5f);return;}
    for(const auto& W:Walls){
        const FVector2D A=Spot(W.Key.Min),B=Spot(W.Key.Max);
        Pen.Box(FMath::Min(A.X,B.X),FMath::Min(A.Y,B.Y),FMath::Max(2.,FMath::Abs(A.X-B.X)),FMath::Max(2.,FMath::Abs(A.Y-B.Y)),W.Value?FLinearColor(.42f,.48f,.53f,.75f):FLinearColor(.42f,.48f,.53f,.32f));
    }
    for(int32 I=0;I<2;++I){
        const FVector2D P=Spot(FVector2D(GS->SiteAt[I]));const bool Known=Mind&&GS->bLocked&&GS->Layout[I]!=OperatorContracts::None&&(!Attacks(PC,GS)||Mind->SeenSites&(1<<I)||GS->Phase==EOperatorPhase::Over);
        // What the defenders built is only drawn for those who know it.
        if(Known)for(const auto& Q:OperatorContracts::Layouts()[GS->Layout[Attacks(PC,GS)&&Mind->Fooled&(1<<I)?1-I:I]].Pieces){
            const FVector2D A=Spot(FVector2D(OperatorContracts::Place(I,GS->SiteAt[I],Q.X0,Q.Y0,0))),B=Spot(FVector2D(OperatorContracts::Place(I,GS->SiteAt[I],Q.X1,Q.Y1,0)));
            const bool Up=Q.Kind==FOperatorPiece::Deck||Q.Kind==FOperatorPiece::Ramp;
            Pen.Box(FMath::Min(A.X,B.X),FMath::Min(A.Y,B.Y),FMath::Max(2.,FMath::Abs(A.X-B.X)),FMath::Max(2.,FMath::Abs(A.Y-B.Y)),Up?FLinearColor(.24f,.62f,.86f,.55f):FLinearColor(.50f,.57f,.62f,Q.Z1>200?.8f:.42f));
        }
        Pen.Diamond(P.X,P.Y,330*Scale*1.15f,Fade(SiteInk(PC,GS,I),Hot(PC,GS,I)?.75f:.16f));Pen.Text(I?TEXT("B"):TEXT("A"),P.X,P.Y-15,28,FPen::Ink(),.5f);
        if(Mind&&GS->Phase==EOperatorPhase::Live&&float(GS->GetServerWorldTimeSeconds())-Mind->SweptAt<5){Pen.Box(P.X-17,P.Y+12,34,34,FPen::Team(1-Mine));Pen.Text(FString::FromInt(Mind->Swept[I]),P.X,P.Y+10,34,FPen::Ink(),.5f);}
        else if(Mind&&GS->bLocked&&!Known)Pen.Text(TEXT("unknown"),P.X,P.Y+11,17,FPen::Soft(),.5f,false);
    }
    if(Mind&&GS->Phase==EOperatorPhase::Live)if(const float Age=float(GS->GetServerWorldTimeSeconds())-Mind->SpottedAt;Age<8)
        for(const auto& At:Mind->Spotted){const FVector2D E=Spot(FVector2D(At));Pen.Diamond(E.X,E.Y,8,Fade(FLinearColor(0,0,0),1-Age/10));Pen.Diamond(E.X,E.Y,6,Fade(FPen::Team(1-Mine),1-Age/10));}
    if(GS->Phase==EOperatorPhase::Live)for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->bOpen&&(It->Kind==AOperatorItem::Stash||It->Kind==AOperatorItem::Drop)){   // They make no noise, so they show here.
        const FVector2D E=Spot(FVector2D(It->Where()));const FLinearColor C=It->Kind==AOperatorItem::Stash?FLinearColor(.25f,.95f,1.f):FLinearColor(1,.62f,.12f);
        Pen.Box(E.X-7,E.Y-7,14,14,FLinearColor(0,0,0,.85f));Pen.Box(E.X-5,E.Y-5,10,10,C);Pen.Text(TEXT("i"),E.X,E.Y-9,17,FLinearColor(.02f,.03f,.04f),.5f);
    }
    if(GS->Loose>=0&&GS->Phase==EOperatorPhase::Live){
        const FVector2D G=Spot(FVector2D(GS->Tracked));Pen.Diamond(G.X,G.Y,9,FLinearColor(0,0,0,.8f));Pen.Diamond(G.X,G.Y,7,FLinearColor(1.f,.78f,.25f));
        if(Attacks(PC,GS)){const FVector2D E=Spot(FVector2D(GS->Exit));Pen.Frame(E.X-9,E.Y-9,18,18,FLinearColor(.42f,.92f,.52f),3);}
    }
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        if(It->Team!=Mine||Mine<0)continue;
        const FVector2D P=Spot(FVector2D(It->GetActorLocation()));
        if(!It->IsAlive()){if(GS->Phase==EOperatorPhase::Live){Pen.Line({P.X-4,P.Y-4},{P.X+4,P.Y+4},Fade(FPen::Team(Mine),.6f),2);Pen.Line({P.X+4,P.Y-4},{P.X-4,P.Y+4},Fade(FPen::Team(Mine),.6f),2);}continue;}
        const bool You=*It==PC->GetViewTarget();const FVector F=FRotator(0,You?PC->PlayerCameraManager->GetCameraRotation().Yaw:It->GetActorRotation().Yaw,0).Vector();
        const FVector2D D(F.Y*Way,-F.X*Way),N(-D.Y,D.X);const float R=You?9:7;
        Pen.Triangle(P+D*(R+2.5f),P-D*(R*.8f+1.5f)+N*(R*.8f+2),P-D*(R*.8f+1.5f)-N*(R*.8f+2),FLinearColor(0,0,0,.8f));
        Pen.Triangle(P+D*R,P-D*R*.8f+N*R*.8f,P-D*R*.8f-N*R*.8f,You?FPen::Ink():FPen::Team(Mine));
    }
}

void AOperatorHUD::DrawFeed(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const APlayerState* PS=PC->PlayerState;const FString Me=PS?PS->GetPlayerName():FString();const double Now=GetWorld()->GetTimeSeconds();
    float Y=36;
    for(const auto& K:GS->Feed){
        const float A=FMath::Clamp(float(7-(Now-K.At)),0.f,1.f);if(A<=0)continue;
        const bool ByMe=K.By==Me,IsMe=K.Down==Me;
        const FString By=ByMe?TEXT("You"):K.By,Down=IsMe?TEXT("You"):K.Down,Mid=K.By.IsEmpty()?TEXT("down"):K.bHead?TEXT("HEADSHOT"):Weapon(K.With)?TEXT(""):K.With==OperatorArmory::None?TEXT("killed"):OperatorArmory::NameOf(K.With);
        UTexture2D* Art=K.By.IsEmpty()?nullptr:Weapon(K.With);const float WA=Art?80+(Mid.IsEmpty()?0:8):0;
        const float WB=By.IsEmpty()?-14:Pen.Measure(By,26),WM=(Mid.IsEmpty()?0:Pen.Measure(Mid,20))+WA,WD=Pen.Measure(Down,26),Wide=WB+WM+WD+52,X=Pen.W-36-Wide;
        Pen.Box(X,Y,Wide,34,Fade(FPen::Plate(.68f),A));if(ByMe||IsMe)Pen.Frame(X,Y,Wide,34,Fade(ByMe?FPen::Ink():FPen::Warn(),A));
        Pen.Text(By,X+12,Y,26,Fade(FPen::Team(K.ByTeam),A));if(Art)Picture(Pen,Canvas,Art,X+26+WB,Y+2,80,30,Fade(FPen::Ink(),A));
        Pen.Text(Mid,X+26+WB+WA,Y+4,20,Fade(K.bHead?FPen::Alert():FPen::Soft(),A));
        Pen.Text(Down,X+40+WB+WM,Y,26,Fade(FPen::Team(K.ByTeam<0?-1:1-K.ByTeam),A));Y+=40;
    }
}

void AOperatorHUD::DrawRadio(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS||PC->bScoreboard)return;
    const double Now=GetWorld()->GetTimeSeconds();float Y=Pen.H-196;
    for(int32 I=PS->Radio.Num()-1;I>=0;--I){
        const auto& L=PS->Radio[I];const float Keep=L.bBoss?7.5f:5.f,A=FMath::Clamp(float(Keep-(Now-L.At))*1.5f,0.f,1.f)*FMath::Clamp(float(Now-L.At)*6,0.f,1.f);if(A<=0)continue;
        const float WN=Pen.Measure(L.Who,24),WT=Pen.Measure(L.Text,24,false);const FLinearColor Tone=L.bBoss?FPen::Alert():FPen::Tone(PS->Team);
        Pen.Box(28,Y,WN+WT+36,32,Fade(FPen::Plate(.62f),A));Pen.Box(28,Y,3,32,Fade(Tone,A));
        Pen.Text(L.Who,40,Y+2,24,Fade(Tone,A));Pen.Text(L.Text,50+WN,Y+2,24,Fade(FPen::Ink(),A),0,false);Y-=37;
    }
}

void AOperatorHUD::DrawMessages(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const float X=Pen.W/2;const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Mine=PS?PS->Team:-1;
    FString Big,Small;FLinearColor Tint=FPen::Ink();
    switch(GS->Phase){
    case EOperatorPhase::Waiting:
        if(GS->bLobby){
            int32 Seated=0;
            for(const APlayerState* P:GS->PlayerArray)if(const auto* O=Cast<AOperatorPlayer>(P);O&&O->Team>=0)++Seated;
            Big=FString::Printf(TEXT("LOBBY    %d / %d"),Seated,GS->SeatsPerTeam*2);
            Small=PC->HasAuthority()?TEXT("Space to start with this group. Bots fill spare seats."):TEXT("Waiting for the host or a full dedicated lobby");
        }else{Big=GS->Reason.IsEmpty()?TEXT("STARTING"):TEXT("LAYOUT ERROR");Small=GS->Reason;}
        break;
    case EOperatorPhase::Ready:
        if(Mine<0)break;
        Tint=FPen::Team(Mine);Big=Mine==GS->Attack?TEXT("ATTACK"):TEXT("DEFEND");
        if(const auto* P=PlanOf(PC);P&&P->Job!=OperatorContracts::None){
            const auto& J=OperatorContracts::Job(Mine==GS->Attack?0:1,P->Job);Big=FString(J.Name).ToUpper();
            Small=FString::Printf(TEXT("A is %s, B is %s"),*FString(Tag(PC,GS,0)).ToLower(),*FString(Tag(PC,GS,1)).ToLower());
            if(P->Vip&&P->Vip==PC->GetPawn())Small+=TEXT(".  You are the VIP");
            for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Bomb&&It->Carrier&&It->Carrier==PC->GetPawn())Small+=P->DecoyDevice.Get()==*It?TEXT(".  You carry the DECOY"):TEXT(".  You carry the bomb");
        }
        if(GS->Round==ContractMatch::RoundsPerHalf+1)Small=TEXT("Sides swapped.  ")+Small;else if(GS->bOvertime)Small=TEXT("Overtime.  ")+Small;
        break;
    case EOperatorPhase::Live:
        if(!PC->GetPawn()){if(Mine>=0)Small=TEXT("You join next round");}
        else if(GS->bLastPush){Big=TEXT("LAST PUSH");Tint=FPen::Alert();Small=Mine==GS->Attack?TEXT("Finish the contract. No pauses"):TEXT("Stop what they are doing");}
        break;
    default:
        Tint=FPen::Team(GS->Winner);
        Big=GS->Winner<0?TEXT("DRAW"):Mine<0?(GS->Winner==0?TEXT("BLUE WIN"):TEXT("ORANGE WIN")):GS->Phase==EOperatorPhase::Finished?(GS->Winner==Mine?TEXT("VICTORY"):TEXT("DEFEAT")):GS->Winner==Mine?TEXT("ROUND WON"):TEXT("ROUND LOST");
        Small=GS->Reason;
    }
    if(PS&&PS->Team==-2){
        Big=PS->PendingTeam>=0?TEXT("NEXT ROUND"):TEXT("TEAMS FULL");
        Small=PS->PendingTeam>=0?TEXT("Your seat is reserved"):TEXT("Rejoin when a seat is free");
    }
    const bool Final=GS->Phase==EOperatorPhase::Finished;
    if((Final||GS->Phase==EOperatorPhase::Over)&&(!PS||PS->Team!=-2)){
        // Use replicated time so a delayed or spectating client enters mid-transition.
        const float Left=GS->Left(),Duration=Final?12.f:6.f;
        const float Open=FMath::Clamp((Duration-Left)*4.f,0.f,1.f);
        const float Width=FMath::Min(760.f,Pen.W-64.f),L=X-Width*.5f,Y=190.f;
        const float Rail=Width*.5f*Open*(2.f-Open);
        Pen.Box(L,Y,Width,164,FPen::Plate(.92f));
        Pen.Box(X-Rail,Y,2*Rail,4,Tint);
        const TCHAR* Next=Final?TEXT("NEW MATCH"):GS->Round==ContractMatch::RoundsPerHalf?TEXT("SWAP SIDES"):
            GS->Round==ContractMatch::MaxRounds?TEXT("OVERTIME"):TEXT("NEXT ROUND");
        const FString Clock=FString::Printf(TEXT("%s   /   %d s"),Next,FMath::CeilToInt(Left));
        Pen.Text(Clock,X,Y+13,20,FPen::Soft(),.5f);
        Pen.Text(Big,X,Y+35,62,FPen::Ink(),.5f);
        Pen.Text(FString::FromInt(GS->Blue),L+62,Y+37,56,FPen::Tone(0),.5f);
        Pen.Text(FString::FromInt(GS->Orange),L+Width-62,Y+37,56,FPen::Tone(1),.5f);
        const float ReasonSize=26.f*FMath::Min(1.f,(Width-48.f)/FMath::Max(1.f,Pen.Measure(Small,26,false)));
        Pen.Text(Small,X,Y+113,ReasonSize,FPen::Ink(),.5f,false);
        Pen.Box(L,Y+161,Width*FMath::Clamp(Left/Duration,0.f,1.f),3,Fade(Tint,.8f));
    }else if(!Big.IsEmpty()||!Small.IsEmpty()){
        const float Wide=FMath::Max(Pen.Measure(Big,84),Pen.Measure(Small,30,false))+90,Y=218,High=(Big.IsEmpty()?0:80)+(Small.IsEmpty()?0:46)+14;
        Pen.Box(X-Wide/2,Y,Wide,High,FPen::Plate(.66f));Pen.Box(X-Wide/2,Y,Wide,4,Tint);
        if(!Big.IsEmpty())Pen.Text(Big,X,Y+2,84,Tint,.5f);
        if(!Small.IsEmpty())Pen.Text(Small,X,Y+(Big.IsEmpty()?8:84),30,FPen::Ink(),.5f,false);
    }
    if(PS)if(const float Age=GetWorld()->GetTimeSeconds()-PS->NoteAt;Age<4.5f){
        const float A=FMath::Clamp((4.5f-Age)*2,0.f,1.f),NW=Pen.Measure(PS->Note,28)+48,NY=GS->Phase==EOperatorPhase::Live&&!GS->bLastPush?238:372;
        Pen.Box(X-NW/2,NY,NW,42,Fade(FPen::Plate(.78f),A));Pen.Box(X-NW/2,NY,4,42,Fade(FPen::Alert(),A));Pen.Text(PS->Note,X,NY+4,28,Fade(FPen::Ink(),A),.5f);
    }
    const auto* Seen=Cast<AOperatorCharacter>(PC->GetViewTarget());const auto* Own=Cast<AOperatorCharacter>(PC->GetPawn());
    if(PS&&Own&&!Own->IsAlive()&&GS->Phase==EOperatorPhase::Live)if(const float Age=GetWorld()->GetTimeSeconds()-PS->End.At;Age<8){
        // Who it was, with what, and how close it had been.
        const auto& E=PS->End;const float A=FMath::Min(1.f,(8-Age)*1.5f),W=560,H=E.By.IsEmpty()?58:132,L=X-W/2,Y=Pen.H-(E.By.IsEmpty()?230:300);auto* Art=Weapon(E.With);
        if(Seen==Own)Pen.Box(0,0,Pen.W,Pen.H,FLinearColor(.28f,.01f,.005f,.34f));
        Pen.Box(L,Y,W,H,Fade(FPen::Plate(.82f),A));Pen.Box(L,Y,5,H,Fade(E.By.IsEmpty()?FPen::Soft():FPen::Team(E.Team),A));
        if(E.By.IsEmpty())Pen.Text(TEXT("You went down"),X,Y+8,32,Fade(FPen::Ink(),A),.5f);
        else{
            Pen.Text(E.bHead?TEXT("KILLED BY A HEADSHOT FROM"):TEXT("KILLED BY"),L+24,Y+10,18,Fade(FPen::Soft(),A));
            const float NameSize=42.f*FMath::Min(1.f,320.f/FMath::Max(1.f,Pen.Measure(E.By,42)));
            Pen.Text(E.By,L+24,Y+28,NameSize,Fade(FPen::Team(E.Team),A));
            if(Art)Picture(Pen,Canvas,Art,L+W-184,Y+10,160,60,Fade(FPen::Ink(),A));else if(E.With!=OperatorArmory::None)Pen.Text(OperatorArmory::NameOf(E.With),L+W-24,Y+28,34,Fade(FPen::Ink(),A),1);
            Pen.Box(L+24,Y+84,W-48,1,Fade(FPen::Ink(),A*.2f));
            Pen.Text(FString::Printf(TEXT("DEALT   %d      TAKEN   %d"),E.Dealt,E.Took),L+24,Y+92,24,Fade(FPen::Ink(),A),0,false);
            Pen.Text(E.Left>0?FString::Printf(TEXT("ENEMY HP   %d"),E.Left):FString(TEXT("ENEMY DOWN")),L+W-24,Y+92,24,Fade(E.Left>0&&E.Left<=30?FPen::Alert():FPen::Ink(),A),1,false);
        }
    }
    if(Seen&&Seen!=Own)if(const auto* Who=Seen->GetPlayerState()){
        Pen.Text(TEXT("WATCHING"),X,Pen.H-100,18,FPen::Soft(),.5f);Pen.Text(Who->GetPlayerName(),X,Pen.H-86,42,FPen::Tone(Seen->Team),.5f);
        int32 Mates=0;for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)Mates+=PS&&PS->MayWatch(It->Team)&&It->IsAlive();
        if(Mates>1)Pen.Text(PS&&PS->Team==-1?TEXT("E  next player"):TEXT("E  next teammate"),X,Pen.H-40,20,FPen::Ink(),.5f,false);
    }
}

void AOperatorHUD::DrawBoard(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const float Wide=1120,X=Pen.W/2-Wide/2,Y=372,R=X+Wide-24,L=X+176,Line=36;
    Pen.Box(X,Y,Wide,532,FPen::Plate(.88f));Pen.Text(TEXT("Contract"),X+24,Y+8,26,FPen::Soft(),0,false);
    Pen.Text(FString::Printf(TEXT("%s %d   first to %d"),GS->bOvertime?TEXT("Overtime, round"):TEXT("Round"),GS->Round,ContractMatch::RoundsPerHalf+1),R,Y+8,26,FPen::Soft(),1,false);Pen.Box(X+24,Y+42,Wide-48,1,FLinearColor(1,1,1,.14f));
    static const TCHAR* Heads[]={TEXT("Kills"),TEXT("Deaths"),TEXT("Assists"),TEXT("HS%"),TEXT("Damage")};const float Cols[]={R-392,R-306,R-216,R-130,R-46};
    for(int32 I=0;I<5;++I)Pen.Text(Heads[I],Cols[I],Y+48,20,FPen::Ink(),.5f,false);
    for(int32 T=0;T<2;++T){
        const float Top=Y+(T?338:74);const FLinearColor Tone=FPen::Tone(T);
        TArray<const AOperatorPlayer*> List;for(const APlayerState* P:GS->PlayerArray)if(const auto* O=Cast<AOperatorPlayer>(P);O&&O->Team==T)List.Add(O);
        List.Sort([](const AOperatorPlayer& A,const AOperatorPlayer& B){return A.Kills!=B.Kills?A.Kills>B.Kills:A.Damage>B.Damage;});
        int32 Up=0;const int32 N=FMath::Min(List.Num(),5);
        for(int32 I=0;I<N;++I){
            const auto* O=List[I];const float RY=Top+I*Line;const auto* C=Cast<AOperatorCharacter>(O->GetPawn());const bool Lives=C&&C->IsAlive();Up+=Lives;
            Pen.Box(L,RY,R-L,Line-2,O==PS?Fade(FPen::Team(T),.32f):FLinearColor(1,1,1,.07f));Pen.Box(R-92,RY,92,Line-2,FLinearColor(1,1,1,.07f));
            const FLinearColor Ink=Fade(Tone,Lives?1.f:.42f);
            Pen.Box(L+10,RY+3,28,28,FPen::Plate(.6f));Pen.Frame(L+10,RY+3,28,28,Fade(FPen::Team(T),Lives?1.f:.35f),2);Pen.Text(O->GetPlayerName().Left(1).ToUpper(),L+24,RY+3,22,Ink,.5f);
            Pen.Text(O->GetPlayerName().Left(18),L+50,RY+2,26,Ink);
            const FString Cells[]={FString::FromInt(O->Kills),FString::FromInt(O->Deaths),FString::FromInt(O->Assists),FString::FromInt(O->Kills?FMath::RoundToInt(100.f*O->HeadKills/O->Kills):0),FString::FromInt(O->Damage)};
            for(int32 K=0;K<5;++K)Pen.Text(Cells[K],Cols[K],RY+2,26,Ink,.5f);
        }
        Pen.Text(FString::FromInt(T?GS->Orange:GS->Blue),X+96,Top-6,84,Tone,.5f);Pen.Text(T==GS->Attack?TEXT("ATTACKERS"):TEXT("DEFENDERS"),X+96,Top+82,25,Tone,.5f);
        Pen.Text(FString::Printf(TEXT("Alive %d/%d"),Up,N),X+96,Top+110,21,FPen::Soft(),.5f,false);
        if(PS&&PS->Team==T)Pen.Text((PS->Plan.Bank<0?TEXT("Owes $"):TEXT("Bank $"))+FText::AsNumber(FMath::Abs(PS->Plan.Bank)).ToString(),X+96,Top+134,21,PS->Plan.Bank<0?FPen::Warn():FLinearColor(.42f,.92f,.52f),.5f);
    }
    // How each round went: blue's wins above the line, orange's below, with the way it was won.
    const float CY=Y+296;const int32 Slots=FMath::Max(ContractMatch::MaxRounds,GS->History.Num());const float Step=FMath::Min(46.f,640.f/Slots);
    for(int32 I=0;I<Slots;++I){
        const float TX=L+14+I*Step+(I>=ContractMatch::RoundsPerHalf?16:0),TW=Step-6;const bool Past=GS->History.IsValidIndex(I);const int32 T=Past?GS->History[I]&1:0;
        Pen.Box(TX,CY-1,TW,3,Past?FPen::Tone(T):FLinearColor(1,1,1,.2f));if(!Past)continue;
        const float PX=TX+TW/2,PY=CY+(T?18:-17);const FLinearColor Ink=FPen::Tone(T);Pen.Box(TX,T?CY+4:CY-31,TW,27,Fade(FPen::Team(T),.16f));
        const int32 SiteMark=GS->History[I]>>4;
        if(SiteMark)Pen.Text(SiteMark==1?TEXT("A"):TEXT("B"),PX,CY+(T?-22:6),16,Ink,.5f);
        switch((GS->History[I]>>1)&7){
        case AOperatorState::Wiped:Pen.Line({PX-7,PY-7},{PX+7,PY+7},Ink,3);Pen.Line({PX+7,PY-7},{PX-7,PY+7},Ink,3);break;
        case AOperatorState::Bombed:Pen.Box(PX-9,PY-4,18,12,Ink);Pen.Line({PX+3,PY-4},{PX+8,PY-11},Ink,2);break;
        case AOperatorState::Stolen:Pen.Triangle({PX-9,PY-10},{PX+9,PY-10},{PX,PY+4},Ink);Pen.Box(PX-1.5f,PY,3,7,Ink);Pen.Box(PX-6,PY+7,12,3,Ink);break;
        case AOperatorState::Held:Pen.Frame(PX-9,PY-9,18,18,Ink,2);Pen.Diamond(PX,PY,5,Ink);break;
        case AOperatorState::Defused_:Pen.Line({PX-8,PY},{PX-2,PY+7},Ink,3);Pen.Line({PX-2,PY+7},{PX+9,PY-7},Ink,3);break;
        default:Pen.Triangle({PX-7,PY-9},{PX+7,PY-9},{PX,PY},Ink);Pen.Triangle({PX-7,PY+9},{PX,PY},{PX+7,PY+9},Ink);
        }
    }
    Pen.Text(TEXT("Loss bonus"),R-50,CY-13,20,FPen::Ink(),.5f,false);
    for(int32 T=0;T<2;++T)for(int32 I=0;I<OperatorContracts::LossSteps;++I)Pen.Box(R-81+I*22,CY+(T?17:-22),18,4,I<GS->LossRow[T]?FPen::Tone(T):FLinearColor(1,1,1,.14f));
}
