// The contract side of the HUD: choosing one, what it asks for, and where its pieces are.
#include "OperatorArmory.h"
#include "OperatorCharacter.h"
#include "OperatorWeaponData.h"
#include "OperatorItem.h"
#include "OperatorMatch.h"
#include "OperatorPen.h"
#include "OperatorRange.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace {
using FPen=FOperatorPen;namespace OC=OperatorContracts;
FLinearColor Fade(FLinearColor C,float A){C.A*=A;return C;}
FString Money(int32 V){return (V<0?TEXT("-$"):TEXT("$"))+FText::AsNumber(FMath::Abs(V)).ToString();}
const FLinearColor Cash(.42f,.92f,.52f),Raised(.24f,.62f,.86f,.85f);

/** Breaks a line at spaces. Returns the height used. */
float Lines(const FPen& Pen,const FString& V,float X,float Y,float Wide,float Size,const FLinearColor& C){
    TArray<FString> Words;V.ParseIntoArray(Words,TEXT(" "));FString Row;const float Top=Y;
    for(const auto& W:Words){
        const FString Next=Row.IsEmpty()?W:Row+TEXT(" ")+W;
        if(!Row.IsEmpty()&&Pen.Measure(Next,Size,false)>Wide){Pen.Text(Row,X,Y,Size,C,0,false);Y+=Size*1.02f;Row=W;}else Row=Next;
    }
    if(!Row.IsEmpty()){Pen.Text(Row,X,Y,Size,C,0,false);Y+=Size*1.02f;}
    return Y-Top;
}
/** A small plan of one site as the defenders see it on their radar: attackers come from the top. */
void SitePlan(const FPen& Pen,float X,float Y,float Size,int32 Site,int32 Layout,int32 AttackTeam){
    const auto& L=OC::Layouts()[Layout];const float K=Size/1420,CX=X+Size/2,CY=Y+Size/2;
    Pen.Box(X,Y,Size,Size,FLinearColor(.10f,.13f,.16f,.9f));Pen.Box(X,Y,Size,3,FPen::Team(AttackTeam));
    Pen.Diamond(CX,CY,L.Radius*K,FLinearColor(1,1,1,.12f));
    for(const auto& P:L.Pieces){
        const FVector A=OC::Place(Site,FVector::ZeroVector,P.X0,P.Y0,0),B=OC::Place(Site,FVector::ZeroVector,P.X1,P.Y1,0);
        const float X0=CX-FMath::Max(A.Y,B.Y)*K,Y0=CY+FMath::Min(A.X,B.X)*K,W=FMath::Max(2.5,FMath::Abs(A.Y-B.Y)*K),H=FMath::Max(2.5,FMath::Abs(A.X-B.X)*K);
        const FLinearColor C=P.Kind==FOperatorPiece::Deck?Raised:P.Kind==FOperatorPiece::Ramp?Fade(Raised,.5f):P.Kind==FOperatorPiece::Wall?(P.Z1-P.Z0<130?FPen::Soft():FPen::Ink()):FLinearColor(.72f,.55f,.33f,.9f);
        Pen.Box(FMath::Clamp(X0,X,X+Size-2),FMath::Clamp(Y0,Y,Y+Size-2),FMath::Min(W,X+Size-X0),FMath::Min(H,Y+Size-Y0),C);
    }
    Pen.Text(Site?TEXT("B"):TEXT("A"),CX,CY-14,26,FPen::Ink(),.5f);
}
/** The attackers' counterpart: what they'll be doing there, as a picture. */
void GoalPicture(const FPen& Pen,float X,float Y,float Size,int32 Site,const FOperatorGoal& G){
    const float CX=X+Size/2,CY=Y+Size/2;const FLinearColor Ink=FPen::Ink(),Gold(1.f,.78f,.25f);
    Pen.Box(X,Y,Size,Size,FLinearColor(.10f,.13f,.16f,.9f));
    auto Ring=[&](float R,const FLinearColor& C){for(int32 I=0;I<20;++I){const float A=I*2*PI/20,B=A+.24f;Pen.Line({CX+FMath::Cos(A)*R,CY+FMath::Sin(A)*R},{CX+FMath::Cos(B)*R,CY+FMath::Sin(B)*R},C,3);}};
    auto Body=[&](float PX,float PY,const FLinearColor& C){Pen.Diamond(PX,PY-13,8,C);Pen.Triangle({PX-11,PY+15},{PX+11,PY+15},{PX,PY-8},C);};
    switch(G.Work){
    case EOperatorWork::Carry:
        Pen.Triangle({CX-20,CY-28},{CX+20,CY-28},{CX,CY+12},Gold);Pen.Box(CX-3,CY+2,6,16,Gold);Pen.Box(CX-13,CY+18,26,7,Gold);
        Pen.Line({CX-20,CY-24},{CX-29,CY-12},Gold,4);Pen.Line({CX-29,CY-12},{CX-12,CY-4},Gold,4);Pen.Line({CX+20,CY-24},{CX+29,CY-12},Gold,4);Pen.Line({CX+29,CY-12},{CX+12,CY-4},Gold,4);break;
    case EOperatorWork::Plant:
        Pen.Box(CX-24,CY-10,48,30,FPen::Warn());Pen.Box(CX-16,CY-3,32,14,FLinearColor(.03f,.03f,.04f));Pen.Text(FString::Printf(TEXT("%.0f"),G.Seconds),CX,CY-7,22,FPen::Warn(),.5f);
        Pen.Line({CX+12,CY-10},{CX+20,CY-26},Ink,3);Pen.Diamond(CX+21,CY-28,5,Gold);break;
    default:
        Ring(34,Ink);
        if(G.Flags&OperatorHold::Clear){Body(CX,CY,FPen::Warn());Pen.Line({CX-24,CY-24},{CX+24,CY+24},Ink,5);}
        else Body(CX,CY,G.Flags&OperatorHold::Vip?Gold:Ink);
        if(G.Flags&OperatorHold::Vip)Pen.Text(TEXT("VIP"),CX,Y+1,20,Gold,.5f);
        if(G.Flags&OperatorHold::Quiet)Pen.Text(TEXT("QUIET"),CX,Y+Size-23,20,FPen::Alert(),.5f);
    }
}
}

void AOperatorHUD::DrawPlanning(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0)return;
    const auto& Ours=PS->Plan;const int32 Side=PS->Team==GS->Attack?0:1;const FLinearColor Tint=FPen::Team(PS->Team);
    const float Wide=344,Gap=14,High=404,All=4*Wide+3*Gap,X0=Pen.W/2-All/2,Y=300;
    Pen.Box(X0,Y-92,All,78,FPen::Plate(.86f));Pen.Box(X0,Y-92,All,4,Tint);
    Pen.Text(Side?TEXT("DEFEND"):TEXT("ATTACK"),X0+20,Y-90,64,Tint);
    const FString How=Side?TEXT("Choose your two sites: one strong, one weak"):TEXT("Choose your two goals: one easy, one hard");
    Pen.Text(How,X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-80,30,FPen::Ink());
    Pen.Text(TEXT("Press 1 to 4. Most votes wins. That person sits out the next round."),X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-47,22,FPen::Soft(),0,false);
    Pen.Text(TEXT("TEAM BANK"),X0+All-20,Y-86,18,FPen::Soft(),1);Pen.Text(Money(Ours.Bank),X0+All-20,Y-70,46,Cash,1);
    for(int32 I=0;I<4;++I){
        const float X=X0+I*(Wide+Gap);const auto& Who=OC::Broker(Side,I);const bool On=Ours.Offers[I]!=OC::None,Mine=Ours.Mine==I;
        Pen.Box(X,Y,Wide,High,FPen::Plate(On?.86f:.6f));if(Mine)Pen.Frame(X,Y,Wide,High,Tint,4);
        Pen.Box(X+16,Y+16,40,40,On?(Mine?Tint:FLinearColor(1,1,1,.16f)):FLinearColor(1,1,1,.05f));Pen.Text(FString::FromInt(I+1),X+36,Y+15,38,On?FPen::Ink():Fade(FPen::Soft(),.5f),.5f);
        Pen.Text(Who.Name,X+70,Y+10,32,On?FPen::Ink():Fade(FPen::Soft(),.7f));Pen.Text(Who.Trade,X+70,Y+39,20,Fade(FPen::Soft(),On?1.f:.6f),0,false);
        if(!On){Pen.Text(TEXT("RECOVERING"),X+Wide/2,Y+High/2-30,34,Fade(FPen::Soft(),.8f),.5f);Pen.Text(TEXT("Paid out last round. Back next round"),X+Wide/2,Y+High/2+8,22,Fade(FPen::Soft(),.8f),.5f,false);continue;}
        const uint8 O=Ours.Offers[I];Pen.Text(OC::Job(Side,O).Name,X+18,Y+68,36,FPen::Ink());
        for(int32 S=0;S<2;++S){   // The same two rows for both teams: site, how it is, what it is, what it pays.
            const auto& G=OC::GoalAt(Side,O,S);const bool Second=OC::GoalIndex(O,S)==1;const float RY=Y+114+S*122;const FLinearColor Mood=Second?FPen::Alert():FLinearColor(.42f,.80f,.98f);
            Pen.Box(X+10,RY,Wide-20,116,FLinearColor(1,1,1,.05f));Pen.Box(X+10,RY,4,116,Mood);
            if(Side)SitePlan(Pen,X+22,RY+8,100,S,G.Layout,GS->Attack);else GoalPicture(Pen,X+22,RY+8,100,S,G);
            Pen.Text(FString(S?TEXT("B  "):TEXT("A  "))+(Side?(Second?TEXT("WEAK"):TEXT("STRONG")):Second?TEXT("HARD"):TEXT("EASY")),X+134,RY+4,26,Mood);
            if(!Side)Pen.Text(Money(G.Pay),X+Wide-20,RY+4,26,Cash,1);
            Lines(Pen,G.Brief,X+134,RY+34,Wide-156,21,FPen::Ink());
        }
        Pen.Text(Side?Money(OC::GoalAt(1,O,0).Pay)+TEXT("  if you stop them"):FString(TEXT("Finish either one")),X+18,Y+High-42,Side?28:24,Side?Cash:FPen::Soft());
        const int32 Votes=Ours.Votes[I];if(Votes)Pen.Text(FString::Printf(TEXT("%d VOTE%s"),Votes,Votes>1?TEXT("S"):TEXT("")),X+Wide-18,Y+High-43,28,Tint,1);
    }
    const float SY=Y+High+Gap,SW=(All-3*Gap)/4;
    for(int32 I=0;I<OC::Services;++I){
        const auto& V=OC::Service(I);const float X=X0+I*(SW+Gap);const bool Own=(Ours.Bought&(1<<I))!=0,Can=Ours.Bank>=V.Price;
        Pen.Box(X,SY,SW,98,FPen::Plate(.86f));if(Own)Pen.Frame(X,SY,SW,98,Cash,3);
        Pen.Box(X+14,SY+14,32,32,FLinearColor(1,1,1,Can||Own?.16f:.05f));Pen.Text(FString::FromInt(I+5),X+30,SY+13,30,Can||Own?FPen::Ink():Fade(FPen::Soft(),.5f),.5f);
        Pen.Text(V.Name,X+58,SY+11,30,Can||Own?FPen::Ink():FPen::Soft());Pen.Text(Own?FString(TEXT("BOUGHT")):Money(V.Price),X+SW-14,SY+11,30,Own||Can?Cash:FPen::Warn(),1);
        FString Brief=V.Brief;if(I==OC::Embargo){const auto* W=OperatorArmory::Gun(Ours.BanOffer);Brief=Brief.Replace(TEXT("%s"),W?*W->DisplayName.ToString():TEXT("?"));}
        Lines(Pen,Brief,X+16,SY+48,SW-28,20,FPen::Soft());
    }
    Pen.Text(Side?TEXT("Blue is raised ground, white lines are walls. Attackers come from the top. Put more people on the weak site."):TEXT("You don't have to choose now. Read the round and go for whichever looks better."),Pen.W/2,SY+104,22,FPen::Ink(),.5f,false);
}

void AOperatorHUD::DrawContract(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();
    if(!PS||PS->Team<0||PS->Plan.Job==OC::None||(GS->Phase!=EOperatorPhase::Live&&!(GS->Phase==EOperatorPhase::Ready&&GS->bLocked)))return;
    const auto& Ours=PS->Plan;const int32 Side=PS->Team==GS->Attack?0:1;const auto& J=OC::Job(Side,Ours.Job);
    const float X=28,Wide=330;float Y=360;
    Pen.Box(X,Y,Wide,158,FPen::Plate(.62f));Pen.Box(X,Y,4,158,FPen::Team(PS->Team));
    Pen.Text(FString(TEXT("CONTRACT  "))+OC::Broker(Side,OC::Person(Ours.Job)).Name,X+16,Y+5,18,FPen::Soft());Pen.Text(J.Name,X+16,Y+22,28,FPen::Ink());
    if(Side)Pen.Text(Money(J.Goals[0].Pay),X+Wide-12,Y+22,24,Cash,1);
    for(int32 S=0;S<2;++S){
        const auto& G=OC::GoalAt(Side,Ours.Job,S);const bool Second=OC::GoalIndex(Ours.Job,S)==1;const FLinearColor Mood=Second?FPen::Alert():FLinearColor(.42f,.80f,.98f);const float RY=Y+56+S*50;
        Pen.Text(FString(S?TEXT("B  "):TEXT("A  "))+(Side?(Second?TEXT("WEAK"):TEXT("STRONG")):Second?TEXT("HARD"):TEXT("EASY")),X+16,RY,20,Mood);
        if(!Side)Pen.Text(Money(G.Pay),X+16,RY+21,20,Cash);
        Lines(Pen,Side?OC::Layouts()[G.Layout].Name:G.Brief,X+104,RY,Wide-112,18,FPen::Ink());
    }
    Y+=164;Pen.Box(X,Y,Wide,54,FPen::Plate(.62f));
    if(Ours.Seen==OC::None)Pen.Text(TEXT("THEIR CONTRACT IS UNKNOWN"),X+16,Y+4,18,FPen::Soft());else Pen.Text(FString(TEXT("THEIR CONTRACT  "))+OC::Job(1-Side,Ours.Seen).Name,X+16,Y+4,20,FPen::Alert());
    Pen.Text((Ours.Bank<0?TEXT("OWED  "):TEXT("BANK  "))+Money(FMath::Abs(Ours.Bank)),X+16,Y+27,20,Ours.Bank<0?FPen::Warn():Cash);
    if(!Ours.Deal)return;
    const auto& Perk=OC::Broker(Side,OC::Person(Ours.Job)).Perk;const bool Later=Ours.Deal==2;
    Y+=60;Pen.Box(X,Y,Wide,Later?72:50,FPen::Plate(.62f));Pen.Box(X,Y,4,Later?72:50,FPen::Alert());Pen.Text(Perk.Name,X+16,Y+3,20,FPen::Alert());Pen.Text(Perk.Brief,X+16,Y+25,16,FPen::Soft(),0,false);
    if(Later)Pen.Text(FString::Printf(TEXT("Win: %s   Lose: %s"),*Money(Perk.IfWon()),*Money(Perk.IfLost())),X+16,Y+46,18,FPen::Warn());
}

void AOperatorHUD::DrawPrompt(const FPen& Pen,const AOperatorCharacter* C){
    static const TCHAR* Words[]={TEXT(""),TEXT("take the trophy"),TEXT("plant the bomb"),TEXT("defuse the bomb"),TEXT("read the terminal"),TEXT("open the drop"),TEXT("pick up the gun"),TEXT("destroy the intel")};
    if(!C->IsAlive())return;
    if(C->bHauling){
        const TCHAR* Say=C->bUnarmed?TEXT("Put the trophy down"):TEXT("Drop your gun to move freely");const float Wide=Pen.Measure(Say,26)+74,X=Pen.W/2,Y=Pen.H-206;
        Pen.Box(X-Wide/2,Y,Wide,42,FPen::Plate(.72f));Pen.Box(X-Wide/2+8,Y+7,28,28,FPen::Ink());Pen.Text(TEXT("G"),X-Wide/2+22,Y+5,28,FLinearColor(.02f,.03f,.04f),.5f);Pen.Text(Say,X-Wide/2+50,Y+5,26,FPen::Ink());
    }
    if(C->Prompt==EOperatorUse::None)return;
    const float X=Pen.W/2,Y=Pen.H*.64f;const FString Line=FString(TEXT("Hold to "))+Words[int32(C->Prompt)];
    const float Wide=Pen.Measure(Line,28)+82;Pen.Box(X-Wide/2,Y,Wide,46,FPen::Plate(.78f));
    Pen.Box(X-Wide/2+10,Y+8,30,30,FPen::Ink());Pen.Text(TEXT("E"),X-Wide/2+25,Y+6,30,FLinearColor(.02f,.03f,.04f),.5f);Pen.Text(Line,X-Wide/2+54,Y+6,28,FPen::Ink());
    if(C->PromptPart)Pen.Bar(X-Wide/2,Y+46,Wide,7,C->PromptPart/100.f,FPen::Alert());
}

void AOperatorHUD::DrawGoalMarks(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0||GS->Phase!=EOperatorPhase::Live)return;
    const bool Attack=PS->Team==GS->Attack;const auto& Ours=PS->Plan;const FVector From=PC->PlayerCameraManager->GetCameraLocation();const FVector2D Mid(Pen.W/2,Pen.H/2);
    auto Mark=[&](const FVector& At,const TCHAR* Word,const FLinearColor& Tint){
        const FVector P=Project(At);FVector2D Q(P.X/Pen.S,P.Y/Pen.S);
        if(P.Z<=0||Q.X<60||Q.X>Pen.W-60||Q.Y<190||Q.Y>Pen.H-170){
            const float Yaw=FMath::DegreesToRadians(FRotator::NormalizeAxis((At-From).Rotation().Yaw-PC->PlayerCameraManager->GetCameraRotation().Yaw));
            Q=Mid+FVector2D(FMath::Clamp(FMath::Sin(Yaw)*Pen.W*.5f,-Pen.W/2+90,Pen.W/2-90),FMath::Clamp(-FMath::Cos(Yaw)*330.f,-290.f,320.f));
        }
        if(Q.X<450&&Q.Y>290&&Q.Y<700)Q.X=450;   // Clear of the contract panel.
        const float A=FVector2D::Distance(Q,Mid)<110?.35f:1.f,Wide=Pen.Measure(Word,24)+20;
        Pen.Box(Q.X-Wide/2,Q.Y-34,Wide,30,Fade(FPen::Plate(.8f),A));Pen.Box(Q.X-Wide/2,Q.Y-6,Wide,3,Fade(Tint,A));Pen.Text(Word,Q.X,Q.Y-35,24,Fade(Tint,A),.5f);
        Pen.Triangle({Q.X-7,Q.Y-1},{Q.X+7,Q.Y-1},{Q.X,Q.Y+8},Fade(Tint,A));
        Pen.Text(FString::Printf(TEXT("%.0f m"),FVector::Dist2D(From,At)/100),Q.X,Q.Y+9,18,Fade(FPen::Ink(),A*.85f),.5f);
    };
    const FLinearColor Gold(1.f,.78f,.25f);const APawn* Mine=PC->GetPawn();
    if(!Attack){if(GS->Loose>=0)Mark(FVector(GS->Tracked)+FVector(0,0,150),TEXT("TROPHY"),Gold);return;}
    if(Ours.Job==OC::None)return;auto Asks=[&](EOperatorWork W,int32 I){return OC::GoalAt(0,Ours.Job,I).Work==W;};
    for(TActorIterator<AOperatorItem> It(GetWorld());It;++It){
        if(It->Carrier&&It->Carrier==Mine)continue;
        if(It->Kind==AOperatorItem::Trophy&&(It->bHome?GS->Loose<0&&Asks(EOperatorWork::Carry,It->Site):true))Mark(It->Where()+FVector(0,0,It->Carrier?230:It->bHome?175:95),It->bHome?(It->Site?TEXT("TROPHY  B"):TEXT("TROPHY  A")):TEXT("TROPHY"),Gold);
        if(It->Kind==AOperatorItem::Bomb&&(Asks(EOperatorWork::Plant,0)||Asks(EOperatorWork::Plant,1))&&(It->bPlanted||(!It->Carrier&&It->At.Z>-500)))Mark(It->Where()+FVector(0,0,70),TEXT("BOMB"),FPen::Warn());
    }
    if(GS->Loose>=0)Mark(FVector(GS->Exit)+FVector(0,0,120),TEXT("DELIVER"),Cash);
    if(Ours.Vip&&Ours.Vip!=Mine&&Ours.Vip->IsAlive())Mark(Ours.Vip->Eye()+FVector(0,0,62),TEXT("VIP"),FPen::Alert());
}
