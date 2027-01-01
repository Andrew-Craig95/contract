// The contract side of the HUD: choosing one, what it asks for, and where its pieces are.
#include "OperatorArmory.h"
#include "OperatorDoubleCross.h"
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
        Pen.Line({CX-20,CY-24},{CX-29,CY-12},Gold,4);Pen.Line({CX-29,CY-12},{CX-12,CY-4},Gold,4);Pen.Line({CX+20,CY-24},{CX+29,CY-12},Gold,4);Pen.Line({CX+29,CY-12},{CX+12,CY-4},Gold,4);if(G.Flags&OperatorHold::Vip){Pen.Box(CX-17,Y+Size-21,34,19,FPen::Plate(1));Pen.Text(TEXT("VIP"),CX,Y+Size-22,20,Gold,.5f);}break;
    case EOperatorWork::Plant:
        Pen.Box(CX-24,CY-10,48,30,FPen::Warn());Pen.Box(CX-16,CY-3,32,14,FLinearColor(.03f,.03f,.04f));Pen.Text(FString::Printf(TEXT("%.0f"),G.Seconds),CX,CY-7,22,FPen::Warn(),.5f);
        Pen.Line({CX+12,CY-10},{CX+20,CY-26},Ink,3);Pen.Diamond(CX+21,CY-28,5,Gold);break;
    case EOperatorWork::Cut:   // A bolt over three switches.
        Pen.Triangle({CX+8,Y+12},{CX-20,CY+4},{CX+4,CY+4},Gold);Pen.Triangle({CX-6,CY-4},{CX+20,CY-4},{CX-8,CY+30},Gold);
        for(int32 I=0;I<3;++I)Pen.Box(CX-29+I*22,Y+Size-15,14,9,FPen::Warn());break;
    case EOperatorWork::Hunt:
        Ring(34,FPen::Warn());for(int32 I=0;I<G.Need;++I)Body(CX+(I-(G.Need-1)/2.f)*18,CY+3,FPen::Warn());
        for(const FVector2D D:{FVector2D(1,0),FVector2D(-1,0),FVector2D(0,1),FVector2D(0,-1)})Pen.Line(FVector2D(CX,CY)+D*28,FVector2D(CX,CY)+D*42,Ink,3);break;
    default:
        Ring(34,Ink);
        if(G.Flags&OperatorHold::Linked){
            Pen.Line({CX-16,CY},{CX+16,CY},Gold,4);
            for(float Offset:{-16.f,16.f}){Pen.Diamond(CX+Offset,CY,12,Gold);Pen.Diamond(CX+Offset,CY,6,FPen::Plate(1));}
        }
        else if(G.Flags&OperatorHold::Clear){Body(CX,CY,FPen::Warn());Pen.Line({CX-24,CY-24},{CX+24,CY+24},Ink,5);}
        else if(G.Flags&OperatorHold::Crew){Body(CX-19,CY+3,Ink);Body(CX+19,CY+3,Ink);Body(CX,CY-4,Ink);}
        else Body(CX,CY,G.Flags&OperatorHold::Vip?Gold:Ink);
        if(G.Flags&OperatorHold::Vip){Pen.Box(CX-17,Y+2,34,19,FPen::Plate(1));Pen.Text(TEXT("VIP"),CX,Y+1,20,Gold,.5f);}
        if(G.Flags&OperatorHold::Quiet){Pen.Box(CX-26,Y+Size-22,52,19,FPen::Plate(1));Pen.Text(TEXT("QUIET"),CX,Y+Size-23,20,FPen::Alert(),.5f);}
    }
}
}

void AOperatorHUD::DrawPlanning(const FPen& Pen,AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0)return;
    const auto& Ours=PS->Plan;const int32 Side=PS->Team==GS->Attack?0:1;const FLinearColor Tint=FPen::Team(PS->Team);
    const float Gap=14,Wide=FMath::Min(400.f,(Pen.W-60-3*Gap)/4),High=440,All=4*Wide+3*Gap,X0=Pen.W/2-All/2,Y=214;
    PC->ShopZones.Reset();float MX=-1,MY=-1;PC->GetMousePosition(MX,MY);
    auto Zone=[&](float X,float YY,float W,float H,int32 V){   // Lights up under the mouse.
        const FBox2D B(FVector2D(X,YY)*Pen.S,FVector2D(X+W,YY+H)*Pen.S);PC->ShopZones.Add({B,V});
        if(B.IsInsideOrOn(FVector2D(MX,MY))){Pen.Box(X,YY,W,H,FLinearColor(1,1,1,.07f));Pen.Frame(X,YY,W,H,FLinearColor(1,1,1,.55f),2);}
    };
    Pen.Box(X0,Y-92,All,78,FPen::Plate(.86f));Pen.Box(X0,Y-92,All,4,Tint);
    Pen.Text(Side?TEXT("DEFEND"):TEXT("ATTACK"),X0+20,Y-90,64,Tint);
    const bool Trial=!Side&&OC::IsFalseFlag(Ours.Offers[OC::Person(OC::FalseFlag)]);
    const bool Cross=!Side&&OC::IsDoubleCross(Ours.Offers[OC::Person(OC::DoubleCross)]);
    const FString How=Cross?TEXT("Double Cross   /   Two ways to defuse"):Trial?TEXT("False Flag   /   Split the defence"):Side?TEXT("Vote for one contract. It shapes both sites"):TEXT("Vote for one contract. Finish either job");
    Pen.Text(How,X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-80,30,FPen::Ink());
    if(Cross)Pen.Text(TEXT("Plant at one site. The other becomes a remote shutdown."),X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-47,23,FPen::Soft(),0,false);
    else if(Trial)Pen.Text(TEXT("Practice round. One real bomb, one decoy. Choose a site for each."),X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-47,23,FPen::Soft(),0,false);
    else Pen.Text((GS->Round==ContractMatch::RoundsPerHalf+1?FString(TEXT("Sides have swapped and the money starts over.  ")):FString())+TEXT("Vote with a click or 1 to 4. The most votes wins. That contact isn't on offer next round."),X0+Pen.Measure(TEXT("DEFEND"),64)+44,Y-47,24,FPen::Soft(),0,false);
    Pen.Text(TEXT("TEAM BANK"),X0+All-20,Y-86,18,FPen::Soft(),1);Pen.Text(Money(Ours.Bank),X0+All-20,Y-70,46,Cash,1);
    Pen.Text(TEXT("EACH OF YOU CAN SPEND"),X0+All-200,Y-86,18,FPen::Soft(),1);Pen.Text(Money(FMath::Max(0,Ours.Bank)/GS->SeatsPerTeam),X0+All-200,Y-70,46,FPen::Ink(),1);
    for(int32 I=0;I<4;++I){
        const float X=X0+I*(Wide+Gap);const auto& Who=OC::Broker(Side,I);const bool On=Ours.Offers[I]!=OC::None,Mine=Ours.Mine==I;
        if((Trial||Cross)&&!On){
            const TCHAR* Title=Cross?(I==0?TEXT("Choose a site"):I==2?TEXT("Watch the relay"):TEXT("Break the hold")):
                I==0?TEXT("Split up"):I==2?TEXT("Sell the fake"):TEXT("Protect the bomb");
            const TCHAR* Body=Cross?(I==0?TEXT("One bomb. Hold E to plant at A or B. The fuse lasts 32 seconds before upgrades."):
                I==2?TEXT("Defenders can defuse at the bomb or hold E for 15 seconds inside the other ring."):
                TEXT("Both teams see a remote shutdown start. Interrupt the defender before the timer runs out.")):
                I==0?TEXT("Two attackers carry devices. Your team can see which one is real. Choose opposite sites."):
                I==2?TEXT("Hold E to plant. Both sites sound the same. A convincing fake can pull defenders away from the real plant."):
                TEXT("Only the real bomb can win. The decoy cannot extend the round or save a wiped team.");
            const TCHAR* Tip=Cross?(I==0?TEXT("The harder plant pays more."):
                I==2?TEXT("A kit helps at the bomb only."):TEXT("A teammate watching the other site can save the round.")):
                I==0?TEXT("Walk over a dropped device to recover it. The bomb takes priority."):
                I==2?TEXT("Defenders can clear the decoy in two seconds. Time your push."):
                TEXT("The payout comes from the real site. A team wipe alone pays less.");
            Pen.Box(X,Y,Wide,High,FPen::Plate(.85f));
            Pen.Box(X,Y,Wide,4,I==2?FPen::Alert():Tint);
            Pen.Text(Cross?(I==0?TEXT("01   PLANT"):I==2?TEXT("02   RELAY"):TEXT("03   INTERRUPT")):I==0?TEXT("01   ROLES"):I==2?TEXT("02   DECEPTION"):TEXT("03   PAYOUT"),X+20,Y+22,21,FPen::Soft());
            Pen.Text(Title,X+20,Y+65,32,FPen::Ink());
            Lines(Pen,Body,X+20,Y+120,Wide-40,24,FPen::Ink());
            Pen.Box(X+20,Y+277,Wide-40,1,Fade(FPen::Soft(),.4f));
            Lines(Pen,Tip,X+20,Y+295,Wide-40,22,FPen::Alert());
            continue;
        }
        Pen.Box(X,Y,Wide,High,FPen::Plate(On?.86f:.6f));if(Mine)Pen.Frame(X,Y,Wide,High,Tint,4);if(On)Zone(X,Y,Wide,High,300+I);
        Pen.Box(X+16,Y+16,40,40,On?(Mine?Tint:FLinearColor(1,1,1,.16f)):FLinearColor(1,1,1,.05f));Pen.Text(FString::FromInt(I+1),X+36,Y+15,38,On?FPen::Ink():Fade(FPen::Soft(),.5f),.5f);
        Pen.Text(Who.Name,X+70,Y+10,32,On?FPen::Ink():Fade(FPen::Soft(),.7f));Pen.Text(Who.Trade,X+70,Y+38,23,Fade(FPen::Soft(),On?1.f:.6f),0,false);
        if(!On){Pen.Text(TEXT("RECOVERING"),X+Wide/2,Y+High/2-30,34,Fade(FPen::Soft(),.8f),.5f);Pen.Text(TEXT("Used last round. Back next round"),X+Wide/2,Y+High/2+8,22,Fade(FPen::Soft(),.8f),.5f,false);continue;}
        const uint8 O=Ours.Offers[I];Pen.Text(OC::Job(Side,O).Name,X+18,Y+68,36,FPen::Ink());
        for(int32 S=0;S<2;++S){   // The same two rows for both teams: site, how it is, what it is, what it pays.
            const auto& G=OC::GoalAt(Side,O,S);const bool Second=OC::GoalIndex(O,S)==1;const float RY=Y+112+S*114;const FLinearColor Mood=Second?FPen::Alert():FLinearColor(.42f,.80f,.98f);
            Pen.Box(X+10,RY,Wide-20,109,FLinearColor(1,1,1,.05f));Pen.Box(X+10,RY,4,109,Mood);
            if(Side)SitePlan(Pen,X+22,RY+5,100,S,G.Layout,GS->Attack);else GoalPicture(Pen,X+22,RY+5,100,S,G);
            Pen.Text(FString(S?TEXT("B  "):TEXT("A  "))+(Side?(Second?TEXT("WEAK"):TEXT("STRONG")):Second?TEXT("HARD"):TEXT("EASY")),X+134,RY+4,26,Mood);
            if(!Side)Pen.Text(Money(G.Pay),X+Wide-20,RY+4,26,Cash,1);
            Lines(Pen,G.Brief,X+134,RY+34,Wide-152,24,FPen::Ink());
        }
        Pen.Box(X+10,Y+342,Wide-20,52,Fade(FPen::Alert(),.13f));Pen.Box(X+10,Y+342,4,52,FPen::Alert());
        if(OC::Extras()){Pen.Text(FString(TEXT("FREE  "))+Who.Gift.Name,X+22,Y+343,24,FPen::Alert());Pen.Text(Who.Gift.Brief,X+22,Y+367,22,FPen::Ink(),0,false);}
        else{
            Pen.Text(FString(TEXT("SELLS  "))+Who.Perk.Name,X+22,Y+343,24,FPen::Alert());
            Pen.Text(Money(Who.Perk.Price),X+Wide-20,Y+343,24,Cash,1);
            float BriefSize=21;
            while(BriefSize>12&&Pen.Measure(Who.Perk.Brief,BriefSize,false)>Wide-44)--BriefSize;
            Pen.Text(Who.Perk.Brief,X+22,Y+369,BriefSize,FPen::Ink(),0,false);
        }
        Pen.Text(Side?Money(OC::GoalAt(1,O,0).Pay)+TEXT("  if you stop them"):FString(Trial?TEXT("Real bomb only"):TEXT("Finish either one")),X+18,Y+High-42,Side?28:24,Side?Cash:FPen::Soft());
        const int32 Votes=Ours.Votes[I];if(Votes)Pen.Text(FString::Printf(TEXT("%d VOTE%s"),Votes,Votes>1?TEXT("S"):TEXT("")),X+Wide-18,Y+High-43,28,Tint,1);
    }
    Pen.Box(X0,Y+High+12,All,30,FPen::Plate(.9f));Pen.Text(TEXT("OPTIONAL EXTRAS"),X0+14,Y+High+13,25,FPen::Alert());
    Pen.Text(TEXT("Shared bank. Y approves a teammate or cancels your request."),X0+190,Y+High+15,22,FPen::Ink(),0,false);
    const float SY=Y+High+50,SW=(All-3*Gap)/4;
    for(int32 I=0;I<OC::Services;++I){
        const auto& V=OC::Service(I);const float X=X0+I*(SW+Gap);const bool Own=(Ours.Bought&(1<<I))!=0,Can=Ours.Bank>=V.Price;
        Pen.Box(X,SY,SW,98,FPen::Plate(.86f));if(Own)Pen.Frame(X,SY,SW,98,Cash,3);Zone(X,SY,SW,98,310+I);
        Pen.Box(X+14,SY+14,32,32,FLinearColor(1,1,1,Can||Own?.16f:.05f));Pen.Text(FString::FromInt(I+5),X+30,SY+13,30,Can||Own?FPen::Ink():Fade(FPen::Soft(),.5f),.5f);
        Pen.Text(V.Name,X+58,SY+11,30,Can||Own?FPen::Ink():FPen::Soft());Pen.Text(Own?FString(TEXT("BOUGHT")):Money(V.Price),X+SW-14,SY+11,30,Own||Can?Cash:FPen::Warn(),1);
        FString Brief=V.Brief;if(I==OC::Embargo){const auto* W=OperatorArmory::Gun(Ours.BanOffer);Brief=Brief.Replace(TEXT("%s"),W?*W->DisplayName.ToString():TEXT("?"));}
        Lines(Pen,Brief,X+16,SY+46,SW-28,23,FPen::Ink());
    }
    // Moving on.
    const float BW=300,BY=SY+282;const bool Voted=Ours.Mine<4,In=PS->bReady;
    Pen.Box(X0,BY,All-BW-Gap,58,FPen::Plate(.86f));Pen.Text(TEXT("F5  how to play"),X0+All-BW-Gap-16,BY+15,24,FPen::Soft(),1);
    Pen.Box(X0+All-BW,BY,BW,58,Voted&&!In?Fade(Tint,.85f):FLinearColor(.12f,.15f,.18f,.9f));Pen.Text(In?TEXT("WAITING"):Voted?TEXT("LOCK IN   Space"):TEXT("PICK ONE FIRST"),X0+All-BW/2,BY+10,34,Voted||In?FPen::Ink():FPen::Soft(),.5f);Zone(X0+All-BW,BY,BW,58,400);
    Pen.Text(Side?TEXT("Blue is raised ground, white is a wall. Attackers come from the top. Put more people on the weak site."):TEXT("You don't have to choose now. Read the round and go for whichever looks better."),X0+16,BY+14,24,FPen::Ink(),0,false);
    // One Org Contract, and one of two Timed Clauses.
    const float OY=SY+146,OW=(All-4*Gap)/5;
    Pen.Box(X0,SY+108,3*OW+2*Gap,26,FPen::Plate(.86f));Pen.Text(TEXT("ORG CONTRACT   one a round, no refunds once the vote closes"),X0+12,SY+109,21,FPen::Ink());
    Pen.Box(X0+3*(OW+Gap),SY+108,2*OW+Gap,26,FPen::Plate(.86f));Pen.Text(TEXT("TIMED CLAUSE   a free bonus, hidden from them"),X0+3*(OW+Gap)+12,SY+109,21,FPen::Ink());
    for(int32 I=0;I<3;++I){
        const auto& G=OC::Org(I);const float X=X0+I*(OW+Gap);const bool Own=Ours.Org==I;const int32 Back=Ours.Org==OC::None?0:OC::Org(Ours.Org).Price[Ours.Kit];const bool Can=Ours.Bank+Back>=G.Price[0];
        Pen.Box(X,OY,OW,118,FPen::Plate(.86f));if(Own)Pen.Frame(X,OY,OW,118,Cash,3);
        Pen.Box(X+12,OY+12,38,30,FLinearColor(1,1,1,Can||Own?.16f:.05f));Pen.Text(FString::Printf(TEXT("F%d"),I+1),X+31,OY+12,26,FPen::Ink(),.5f);
        Pen.Text(G.Name,X+60,OY+9,29,Can||Own?FPen::Ink():FPen::Soft());if(I)Pen.Text(Own?FString(TEXT("BOOKED")):Money(G.Price[0]),X+OW-12,OY+10,26,Own||Can?Cash:FPen::Warn(),1);
        Lines(Pen,G.Brief,X+14,OY+42,OW-22,I?23:20,FPen::Ink());
        if(I){Zone(X,OY,OW,118,322+I);continue;}
        for(int32 K=0;K<3;++K){
            const float KW=(OW-24-12)/3,KX=X+12+K*(KW+6),KY=OY+84;const bool On=Own&&Ours.Kit==K,Ok=Ours.Bank+Back>=G.Price[K];
            Pen.Box(KX,KY,KW,28,On?Fade(Cash,.35f):FLinearColor(1,1,1,.09f));Pen.Text(OC::KitName(K),KX+6,KY+3,19,FPen::Ink());Pen.Text(FString::Printf(TEXT("$%.1fk"),G.Price[K]/1000.f),KX+KW-5,KY+4,17,Ok||On?Cash:FPen::Warn(),1);Zone(KX,KY,KW,28,320+K);
        }
    }
    for(int32 I=0;I<2;++I){
        const auto& G=OC::Clauses(Side)[Ours.Clauses[I]];const float X=X0+(I+3)*(OW+Gap);const bool Own=Ours.Clause==I;
        Pen.Box(X,OY,OW,118,FPen::Plate(.86f));if(Own)Pen.Frame(X,OY,OW,118,Tint,3);Zone(X,OY,OW,118,330+I);
        Pen.Box(X+12,OY+12,30,30,FLinearColor(1,1,1,.16f));Pen.Text(I?TEXT("0"):TEXT("9"),X+27,OY+11,28,FPen::Ink(),.5f);
        Pen.Text(G.Name,X+52,OY+9,29,FPen::Ink());Pen.Text(TEXT("+")+Money(G.Pay),X+OW-12,OY+10,26,Cash,1);
        Lines(Pen,G.Brief,X+14,OY+46,OW-22,23,FPen::Ink());
    }
}

/** The whole game on one page: before the first vote, and on F5. */
void AOperatorHUD::DrawGuide(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();const int32 Team=PS?PS->Team:-1;const bool Attack=Team<0||Team==GS->Attack;const FLinearColor Tint=FPen::Team(FMath::Max(0,Team));
    Pen.Box(0,0,Pen.W,Pen.H,FLinearColor(.006f,.010f,.016f,.93f));
    const float All=FMath::Min(1560.f,Pen.W-80),X=Pen.W/2-All/2,Gap=20;
    Pen.Text(TEXT("HOW TO PLAY"),X,54,64,FPen::Ink());Pen.Text(TEXT("5 against 5. First to 7 rounds. Sides swap after 6."),X,122,30,FPen::Soft(),0,false);
    // What you are here to do.
    const float Y=180;Pen.Box(X,Y,All,148,FLinearColor(1,1,1,.05f));Pen.Box(X,Y,6,148,Tint);
    const TCHAR* Title=GS->Round>1?(Attack?TEXT("YOU ARE ATTACKING"):TEXT("YOU ARE DEFENDING")):(Attack?TEXT("YOU ATTACK FIRST"):TEXT("YOU DEFEND FIRST"));Pen.Text(Title,X+26,Y+10,44,FPen::Tone(FMath::Max(0,Team)));
    Pen.Text(Attack?TEXT("Finish one job, at site A or site B. You never have to say which: change your mind whenever you like."):TEXT("Stop both jobs, at site A and site B, until the clock runs out. One site is strong, the other needs more people."),X+26,Y+62,30,FPen::Ink(),0,false);
    Pen.Text(Attack?TEXT("Taking out all five defenders wins the round too, but pays less than finishing a job."):TEXT("Taking out all five attackers wins the round too. If the bomb is down, it still has to be defused."),X+26,Y+100,30,FPen::Soft(),0,false);
    // The four kinds of job.
    static const struct {const TCHAR* Name;const TCHAR* Say;EOperatorWork Work;uint8 Flags;} Jobs[]={
        {TEXT("STEAL"),TEXT("Hold E by the trophy, then carry it to the DELIVER mark."),EOperatorWork::Carry,0},{TEXT("BOMB"),TEXT("Plant it, then guard it until it goes off."),EOperatorWork::Plant,0},
        {TEXT("HOLD"),TEXT("Fill the ring, cut three fuse boxes or take down the site's defenders."),EOperatorWork::Hold,0},{TEXT("VIP"),TEXT("Keep one marked teammate alive in the ring."),EOperatorWork::Hold,OperatorHold::Vip}};
    const float JY=Y+168,JW=(All-3*Gap)/4;
    for(int32 I=0;I<4;++I){
        const float JX=X+I*(JW+Gap);Pen.Box(JX,JY,JW,128,FLinearColor(1,1,1,.05f));FOperatorGoal G{Jobs[I].Work,TEXT(""),0,45.f,Jobs[I].Flags};
        GoalPicture(Pen,JX+14,JY+14,100,0,G);Pen.Text(Jobs[I].Name,JX+130,JY+10,34,FPen::Alert());Lines(Pen,Jobs[I].Say,JX+130,JY+48,JW-142,25,FPen::Ink());
    }
    // A round, in order.
    static const TCHAR* Steps[][2]={{TEXT("1  VOTE"),TEXT("The team picks a contract. It sets the job at each site and what it pays, and whoever you hire brings something free for the round.")},
        {TEXT("2  BUY"),TEXT("The team shares one bank. An equal share is yours to spend on guns, armour, grenades and a kit. Live and you keep it all.")},
        {TEXT("3  PLAY"),TEXT("You don't know what the other side chose. Terminals and the drop, on your radar, tell you more. Push out and take them, on either side.")}};
    const float SY=JY+148,SW=(All-2*Gap)/3;
    for(int32 I=0;I<3;++I){const float SX=X+I*(SW+Gap);Pen.Box(SX,SY,SW,160,FLinearColor(1,1,1,.05f));Pen.Text(Steps[I][0],SX+20,SY+10,38,FPen::Ink());Lines(Pen,Steps[I][1],SX+20,SY+54,SW-36,30,FPen::Ink());}
    // Keys.
    static const TCHAR* Keys[][2]={{TEXT("W A S D"),TEXT("Move. Stop, then shoot")},{TEXT("Shift"),TEXT("Walk, without a sound")},{TEXT("Ctrl"),TEXT("Crouch")},{TEXT("Space"),TEXT("Jump. The wheel works too")},
        {TEXT("E"),TEXT("Hold: plant, defuse, lift, take")},{TEXT("R"),TEXT("Reload")},{TEXT("1  2  3"),TEXT("Main gun, pistol, knife")},{TEXT("Z  X  C  V"),TEXT("Take out a grenade. Fire throws")},
        {TEXT("B"),TEXT("Shop, before the round")},{TEXT("G"),TEXT("Drop your gun or the trophy")},{TEXT("Tab"),TEXT("Score and contracts")},{TEXT("F10"),TEXT("Settings")}};
    const float KY=SY+190,KW=All/4;
    for(int32 I=0;I<12;++I){
        const float KX=X+(I/3)*KW,RY=KY+(I%3)*50,W=Pen.Measure(Keys[I][0],25)+22;
        Pen.Box(KX,RY,W,36,FPen::Ink());Pen.Text(Keys[I][0],KX+W/2,RY+3,25,FLinearColor(.02f,.03f,.04f),.5f);Pen.Text(Keys[I][1],KX+W+12,RY+3,25,FPen::Ink(),0,false);
    }
    const float BY=Pen.H-124;const bool Wait=GS->bBriefing&&PS&&PS->bReady;
    Pen.Box(Pen.W/2-230,BY,460,68,Wait?FLinearColor(.12f,.15f,.18f,1):Tint);Pen.Text(Wait?TEXT("WAITING FOR THE OTHERS"):GS->bBriefing?TEXT("LET'S GO   Space"):TEXT("BACK TO THE GAME   Space"),Pen.W/2,BY+12,40,FPen::Ink(),.5f);
    Pen.Text(GS->bBriefing?FString::Printf(TEXT("The first vote starts in %.0f.  F5 brings this page back."),FMath::CeilToFloat(GS->Left())):FString(TEXT("The match goes on behind this page.")),Pen.W/2,BY+76,24,FPen::Soft(),.5f,false);
}

void AOperatorHUD::DrawContract(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();
    if(!PS||PS->Team<0||PS->Plan.Job==OC::None||(GS->Phase!=EOperatorPhase::Live&&!(GS->Phase==EOperatorPhase::Ready&&GS->bLocked)))return;
    const auto& Ours=PS->Plan;const int32 Side=PS->Team==GS->Attack?0:1;const auto& J=OC::Job(Side,Ours.Job);
    const float X=28,Wide=330;float Y=386;
    if(GS->Phase==EOperatorPhase::Live&&!PC->bScoreboard){   // While playing, only what's needed at a glance. The scoreboard key brings back the rest.
        const float Time=float(GS->GetServerWorldTimeSeconds());
        auto Short=[](const FOperatorGoal& G)->FString{
            if(G.Work==EOperatorWork::Carry)return FString(G.Flags&OperatorHold::Vip?TEXT("VIP lifts it, to "):TEXT("Trophy to "))+(G.bNearExit?TEXT("mid"):TEXT("base"));if(G.Work==EOperatorWork::Cut)return TEXT("Cut 3 fuse boxes");if(G.Work==EOperatorWork::Hunt)return FString::Printf(TEXT("Kill %d within 7.2 m"),G.Need);if(G.Work==EOperatorWork::Plant)return TEXT("Plant the bomb");
            const TCHAR* What=G.Flags&OperatorHold::Clear?TEXT("Keep them off"):G.Flags&OperatorHold::Crew?TEXT("Three hold it"):G.Flags&OperatorHold::Vip?(G.Flags&OperatorHold::Quiet?TEXT("VIP, no noise"):TEXT("VIP holds it")):G.Flags&OperatorHold::Quiet?TEXT("Hold, no noise"):TEXT("Hold it");
            return FString::Printf(TEXT("%s  %.0f s"),What,G.Seconds);};
        for(int32 I=0;I<34;++I)Pen.Box(I*10,346,10,200,FLinearColor(0,0,0,.5f*(1-I/34.f)));   // Fades out, so it reads over a bright wall without a box.
        Pen.Text(FString::Printf(TEXT("Round %d%s"),GS->Round,Side?TEXT("  Defending"):TEXT("  Attacking")),X,350,25,FPen::Tone(PS->Team));
        for(int32 S=0;S<2;++S){
            const auto& G=OC::GoalAt(Side,Ours.Job,S);const bool Second=OC::GoalIndex(Ours.Job,S)==1;const FLinearColor Mood=Second?FPen::Alert():FLinearColor(.42f,.80f,.98f);
            Pen.Text(S?TEXT("B"):TEXT("A"),X,Y,27,Mood);const float W=Pen.Text(Side?FString(OC::Layouts()[G.Layout].Name):Short(G),X+24,Y+1,25,FPen::Ink());
            Pen.Text(Side?FString(Second?TEXT("weak"):TEXT("strong")):Money(G.Pay),X+36+W,Y+4,21,Side?Mood:Cash);Y+=30;
        }
        if(OC::Extras()){const auto& Gift=OC::Broker(Side,OC::Person(Ours.Job)).Gift;Pen.Text(Gift.Name,X,Y,22,FPen::Alert());Y+=27;}
        const uint8 AttackJob=Side?Ours.Seen:Ours.Job;
        if(AttackJob!=OC::None&&(OC::GoalAt(0,AttackJob,0).Flags&OperatorHold::Linked)){
            const bool Linked=GS->Taking[0]==1&&GS->Taking[1]==1;
            Pen.Text(Linked?TEXT("LINK ACTIVE     2x speed"):Side?TEXT("Contest either ring to stop 2x"):TEXT("Hold both for double speed"),X,Y,21,Linked?FPen::Alert():FPen::Ink());Y+=26;
        }
        if(!Side&&OC::IsDoubleCross(Ours.Job)&&GS->RelaySite<0){
            Pen.Text(TEXT("Watch both rings after planting"),X,Y,20,FPen::Alert());Y+=25;
        }
        if(Side&&GS->RelaySite>=0&&(GS->RelayEnds>0||GS->FuseEnds-Time>OperatorDoubleCross::Shutdown)){
            Pen.Text(TEXT("Remote shutdown takes 15s"),X,Y,20,FPen::Alert());Y+=25;
            Pen.Text(TEXT("Kits help at the bomb only"),X,Y,20,FPen::Ink());Y+=25;
        }
        if(!Side&&Ours.DecoyDevice){
            const bool CarryFake=PC->GetPawn()&&Ours.DecoyDevice->Carrier==PC->GetPawn();
            Pen.Text(CarryFake?TEXT("DECOY   Draw a rotation"):TEXT("Only the real bomb wins"),X,Y,21,FPen::Alert());Y+=27;
        }
        if(Side&&(GS->SignalUntil[0]>0||GS->SignalUntil[1]>0)){
            Pen.Text(GS->bDecoyGone?TEXT("The decoy is gone. This one is real"):TEXT("Hold E for 2s to rule out a fake"),X,Y,20,FPen::Alert());Y+=25;
            Pen.Text(GS->bDecoyGone?TEXT("Hold E to defuse"):TEXT("Keep holding to defuse"),X,Y,20,FPen::Ink());Y+=25;
        }
        if(Ours.Seen!=OC::None){Pen.Text(FString(TEXT("They have "))+OC::Job(1-Side,Ours.Seen).Name+(OC::Extras()?TEXT(", ")+FString(OC::Broker(1-Side,OC::Person(Ours.Seen)).Gift.Name).ToLower():FString()),X,Y,22,FPen::Warn());Y+=27;}
        if(Ours.ClauseState==1||Ours.ClauseState==2){
            const auto& B=OC::Clauses(Side)[Ours.Clauses[Ours.Clause&1]];const bool Done=Ours.ClauseState==2,Soon=Ours.ClauseFrom>Time;const float Ends=Soon?Ours.ClauseFrom:Ours.ClauseTo;
            FString Line=B.Name;if(Done)Line+=TEXT("  +")+Money(B.Pay);else{if(B.Need>1)Line+=FString::Printf(TEXT("  %d/%d"),Ours.ClauseHave,B.Need);if(Ends>0)Line+=FString::Printf(TEXT("  %s%.0f s"),Soon?TEXT("in "):TEXT(""),FMath::CeilToFloat(FMath::Max(0.f,Ends-Time)));}
            Pen.Text(Line,X,Y,22,Done?Cash:FPen::Ink());Y+=27;
        }
        if(Ours.Org!=OC::None&&Ours.OrgState<2){
            const bool Key=Ours.Org!=OC::Vanguard&&!Ours.OrgState;if(Key){Pen.Box(X,Y+3,24,24,FPen::Ink());Pen.Text(TEXT("F"),X+12,Y+2,23,FLinearColor(.02f,.03f,.04f),.5f);}
            Pen.Text(FString(OC::Org(Ours.Org).Name)+(Ours.OrgState?TEXT("  coming"):TEXT("")),X+(Key?32:0),Y+1,22,Cash);
        }
        return;
    }
    Pen.Box(X,Y,Wide,158,FPen::Plate(.62f));Pen.Box(X,Y,4,158,FPen::Team(PS->Team));
    Pen.Text(FString(TEXT("CONTRACT  "))+OC::Broker(Side,OC::Person(Ours.Job)).Name,X+16,Y+5,18,FPen::Soft());Pen.Text(J.Name,X+16,Y+22,28,FPen::Ink());
    if(Side)Pen.Text(Money(J.Goals[0].Pay),X+Wide-12,Y+22,24,Cash,1);
    for(int32 S=0;S<2;++S){
        const auto& G=OC::GoalAt(Side,Ours.Job,S);const bool Second=OC::GoalIndex(Ours.Job,S)==1;const FLinearColor Mood=Second?FPen::Alert():FLinearColor(.42f,.80f,.98f);const float RY=Y+56+S*50;
        Pen.Text(FString(S?TEXT("B  "):TEXT("A  "))+(Side?(Second?TEXT("WEAK"):TEXT("STRONG")):Second?TEXT("HARD"):TEXT("EASY")),X+16,RY,20,Mood);
        if(!Side)Pen.Text(Money(G.Pay),X+16,RY+21,20,Cash);
        Lines(Pen,Side?OC::Layouts()[G.Layout].Name:G.Brief,X+104,RY,Wide-112,18,FPen::Ink());
    }
    Y+=164;if(OC::Extras()){const auto& Gift=OC::Broker(Side,OC::Person(Ours.Job)).Gift;Pen.Box(X,Y,Wide,48,FPen::Plate(.62f));Pen.Box(X,Y,4,48,FPen::Alert());Pen.Text(FString(TEXT("FREE  "))+Gift.Name,X+16,Y+3,20,FPen::Alert());Pen.Text(Gift.Brief,X+16,Y+24,18,FPen::Ink(),0,false);Y+=54;}
    Pen.Box(X,Y,Wide,54,FPen::Plate(.62f));
    if(Ours.Seen==OC::None)Pen.Text(TEXT("THEIR CONTRACT IS UNKNOWN"),X+16,Y+4,18,FPen::Soft());else Pen.Text(FString(TEXT("THEIR CONTRACT  "))+OC::Job(1-Side,Ours.Seen).Name,X+16,Y+4,20,FPen::Alert());
    Pen.Text((Ours.Bank<0?TEXT("OWED  "):TEXT("OUR BANK  "))+Money(FMath::Abs(Ours.Bank)),X+16,Y+27,20,Ours.Bank<0?FPen::Warn():Cash);
    Y+=60;
    if(GS->Phase==EOperatorPhase::Live||GS->bLocked){
        const float Time=float(GS->GetServerWorldTimeSeconds());
        const auto& B=OC::Clauses(Side)[Ours.Clauses[Ours.Clause&1]];const bool Done=Ours.ClauseState==2,Lost=Ours.ClauseState==3,Soon=Ours.ClauseState==1&&Ours.ClauseFrom>Time;
        const FLinearColor Mood=Done?Cash:Lost?FPen::Soft():FPen::Alert();const float CH=Lost?28:70;
        Pen.Box(X,Y,Wide,CH,FPen::Plate(.62f));Pen.Box(X,Y,4,CH,Mood);Pen.Text(FString(TEXT("CLAUSE  "))+B.Name,X+16,Y+3,20,Mood);
        const float Ends=Soon?Ours.ClauseFrom:Ours.ClauseTo;
        Pen.Text(Done?TEXT("+")+Money(B.Pay):Lost?FString(TEXT("MISSED")):Ours.ClauseState==1&&Ends>0?FString::Printf(TEXT("%s%.0f s"),Soon?TEXT("in "):TEXT(""),FMath::CeilToFloat(FMath::Max(0.f,Ends-Time))):TEXT("+")+Money(B.Pay),X+Wide-12,Y+3,22,Done||Ours.ClauseState==0?Cash:Mood,1);
        if(!Lost){Lines(Pen,B.Brief,X+16,Y+26,Wide-(B.Need>1?80:28),17,FPen::Ink());if(B.Need>1&&!Done)Pen.Text(FString::Printf(TEXT("%d / %d"),Ours.ClauseHave,B.Need),X+Wide-12,Y+30,26,FPen::Ink(),1);}
        Y+=CH+6;
        if(Ours.Org!=OC::None){
            const auto& O=OC::Org(Ours.Org);const bool Spent=Ours.OrgState==2,Key=Ours.Org!=OC::Vanguard&&!Ours.OrgState&&GS->Phase==EOperatorPhase::Live;
            Pen.Box(X,Y,Wide,38,FPen::Plate(.62f));Pen.Box(X,Y,4,38,Spent?FPen::Soft():Cash);
            Pen.Text(FString(O.Name)+(Ours.Org==OC::Vanguard?FString::Printf(TEXT("  %s kit"),*FString(OC::KitName(Ours.Kit)).ToLower()):FString()),X+16,Y+6,22,Spent?FPen::Soft():FPen::Ink());
            if(Key){Pen.Box(X+Wide-40,Y+6,28,26,FPen::Ink());Pen.Text(TEXT("F"),X+Wide-26,Y+4,26,FLinearColor(.02f,.03f,.04f),.5f);}
            else Pen.Text(Spent?TEXT("USED"):Ours.OrgState?TEXT("COMING"):TEXT("READY"),X+Wide-12,Y+8,20,Spent?FPen::Soft():Cash,1);
            Y+=44;
        }
    }
    if(!Ours.Deal)return;
    const auto& Perk=OC::Broker(Side,OC::Person(Ours.Job)).Perk;const bool Later=Ours.Deal==2;
    // Keep the perk and its repayment terms inside the left column.
    const float TextWidth=Wide-32;
    const float PerkHeight=(Later?72.f:50.f)+(Pen.Measure(Perk.Brief,16,false)>TextWidth?17.f:0.f);
    Pen.Box(X,Y,Wide,PerkHeight,FPen::Plate(.62f));Pen.Box(X,Y,4,PerkHeight,FPen::Alert());
    Pen.Text(Perk.Name,X+16,Y+3,20,FPen::Alert());
    const float Used=Lines(Pen,Perk.Brief,X+16,Y+25,TextWidth,16,FPen::Soft());
    if(Later)Pen.Text(FString::Printf(TEXT("Win: %s   Lose: %s"),*Money(Perk.IfWon()),*Money(Perk.IfLost())),X+16,Y+30+Used,18,FPen::Warn());
}

void AOperatorHUD::DrawPrompt(const FPen& Pen,const AOperatorCharacter* C){
    static const TCHAR* Words[]={TEXT(""),TEXT("take the trophy"),TEXT("plant the bomb"),TEXT("defuse the bomb"),TEXT("read the terminal"),TEXT("open the drop"),TEXT("pick up the gun"),TEXT("take it from them"),TEXT("switch off the fuse box"),TEXT("switch the fuse box back on"),TEXT("shut down remotely (15s)")};
    static_assert(UE_ARRAY_COUNT(Words)==int32(EOperatorUse::RemoteDefuse)+1);
    if(!C->IsAlive())return;
    if(const auto* GS=GetWorld()->GetGameState<AOperatorState>();GS&&GS->Phase>EOperatorPhase::Live)return;   // Nothing left to do.
    if(C->bHauling){
        const TCHAR* Say=C->bUnarmed?TEXT("Put the trophy down"):TEXT("Drop your gun to move freely");const float Wide=Pen.Measure(Say,26)+74,X=Pen.W/2,Y=Pen.H-206;
        Pen.Box(X-Wide/2,Y,Wide,42,FPen::Plate(.72f));Pen.Box(X-Wide/2+8,Y+7,28,28,FPen::Ink());Pen.Text(TEXT("G"),X-Wide/2+22,Y+5,28,FLinearColor(.02f,.03f,.04f),.5f);Pen.Text(Say,X-Wide/2+50,Y+5,26,FPen::Ink());
    }
    if(C->Prompt==EOperatorUse::None){   // Next to a trophy, but it can't be lifted: say why.
        const auto* PS=C->GetPlayerState<AOperatorPlayer>();const auto* GS=GetWorld()->GetGameState<AOperatorState>();
        if(PS&&GS&&PS->Team==GS->Attack&&GS->Phase==EOperatorPhase::Live&&GS->Loose<0&&PS->Plan.Job!=OC::None)for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Trophy&&It->bHome&&FVector::Dist(It->Where(),C->GetActorLocation())<260){
            const auto& G=OC::GoalAt(0,PS->Plan.Job,It->Site);const TCHAR* Why=G.Work!=EOperatorWork::Carry?nullptr:(G.Flags&OperatorHold::Vip)&&PS->Plan.Vip!=C?TEXT("Only your VIP can lift this one"):TEXT("Get closer, then hold E to lift it");
            if(Why){const float W=Pen.Measure(Why,26)+30;Pen.Box(Pen.W/2-W/2,Pen.H*.64f,W,42,FPen::Plate(.78f));Pen.Text(Why,Pen.W/2,Pen.H*.64f+5,26,FPen::Alert(),.5f);}
        }
        return;
    }
    FString Word=Words[int32(C->Prompt)];if(C->Prompt==EOperatorUse::Defuse)Word+=C->bKit?TEXT(" with your kit"):TEXT(" without a kit");
    if(C->Prompt==EOperatorUse::PlantBomb){
        if(const auto* PS=PlayerOwner->GetPlayerState<AOperatorPlayer>();PS&&PS->Plan.DecoyDevice)
            Word=PS->Plan.DecoyDevice->Carrier==C?TEXT("plant the decoy"):TEXT("plant the real bomb");
    }
    if(C->Prompt==EOperatorUse::TakeGun){   // Say which one.
        const AOperatorItem* Best=nullptr;for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Gun&&(!Best||FVector::DistSquared(It->Where(),C->GetActorLocation())<FVector::DistSquared(Best->Where(),C->GetActorLocation())))Best=*It;
        if(Best)Word=TEXT("take the ")+OperatorArmory::NameOf(Best->Site);
    }
    const float X=Pen.W/2,Y=Pen.H*.64f;const FString Line=TEXT("Hold to ")+Word;
    const float Wide=Pen.Measure(Line,28)+82;Pen.Box(X-Wide/2,Y,Wide,46,FPen::Plate(.78f));
    Pen.Box(X-Wide/2+10,Y+8,30,30,FPen::Ink());Pen.Text(TEXT("E"),X-Wide/2+25,Y+6,30,FLinearColor(.02f,.03f,.04f),.5f);Pen.Text(Line,X-Wide/2+54,Y+6,28,FPen::Ink());
    if(C->PromptPart)Pen.Bar(X-Wide/2,Y+46,Wide,7,C->PromptPart/100.f,FPen::Alert());
}

void AOperatorHUD::DrawGoalMarks(const FPen& Pen,const AOperatorController* PC,const AOperatorState* GS){
    const auto* PS=PC->GetPlayerState<AOperatorPlayer>();if(!PS||PS->Team<0||GS->Phase!=EOperatorPhase::Live)return;
    if(GS->BlackBy>=0&&GS->BlackBy!=PS->Team&&GS->Dark()>0)return;
    const bool Attack=PS->Team==GS->Attack;const auto& Ours=PS->Plan;const FVector From=PC->PlayerCameraManager->GetCameraLocation();const FVector2D Mid(Pen.W/2,Pen.H/2);
    TArray<FVector2D,TInlineAllocator<8>> Placed;
    auto Mark=[&](const FVector& At,const TCHAR* Word,const FLinearColor& Tint){
        const FVector P=Project(At);FVector2D Q(P.X/Pen.S,P.Y/Pen.S);
        if(P.Z<=0||Q.X<60||Q.X>Pen.W-60||Q.Y<190||Q.Y>Pen.H-170){
            const float Yaw=FMath::DegreesToRadians(FRotator::NormalizeAxis((At-From).Rotation().Yaw-PC->PlayerCameraManager->GetCameraRotation().Yaw));
            Q=Mid+FVector2D(FMath::Clamp(FMath::Sin(Yaw)*Pen.W*.5f,-Pen.W/2+90,Pen.W/2-90),FMath::Clamp(-FMath::Cos(Yaw)*330.f,-290.f,320.f));
        }
        if(Q.X<400&&Q.Y>290&&Q.Y<580)Q.X=400;   // Clear of the contract panel.
        if(const int32 N=GS->Alarms();N&&FMath::Abs(Q.X-Mid.X)<270)Q.Y=FMath::Max(Q.Y,160.+N*58);   // Below the alarms, not behind them.
        const float Step=Q.Y>330?-68:68;
        for(int32 N=0;N<4;++N)if(const auto* Under=Placed.FindByPredicate([&](const FVector2D& O){return FMath::Abs(O.X-Q.X)<130&&FMath::Abs(O.Y-Q.Y)<66;}))Q.Y=Under->Y+Step;   // One above the other, never on top.
        Placed.Add(Q);
        const float A=FVector2D::Distance(Q,Mid)<110?.35f:1.f,Wide=Pen.Measure(Word,24)+20;
        Pen.Box(Q.X-Wide/2,Q.Y-34,Wide,30,Fade(FPen::Plate(.8f),A));Pen.Box(Q.X-Wide/2,Q.Y-6,Wide,3,Fade(Tint,A));Pen.Text(Word,Q.X,Q.Y-35,24,Fade(Tint,A),.5f);
        Pen.Triangle({Q.X-7,Q.Y-1},{Q.X+7,Q.Y-1},{Q.X,Q.Y+8},Fade(Tint,A));
        Pen.Text(FString::Printf(TEXT("%.0f m"),FVector::Dist2D(From,At)/100),Q.X,Q.Y+9,18,Fade(FPen::Ink(),A*.85f),.5f);
    };
    const FLinearColor Gold(1.f,.78f,.25f);const APawn* Mine=PC->GetPawn();
    for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::Gun&&It->Pool==PS->Team&&FVector::Dist2D(It->Where(),From)<1100)Mark(It->Where()+FVector(0,0,45),*(TEXT("FREE ")+OperatorArmory::NameOf(It->Site)),Cash);
    if(!Attack)for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->bOpen&&(It->Kind==AOperatorItem::Stash||It->Kind==AOperatorItem::Drop)&&FVector::Dist2D(It->Where(),From)<2600)Mark(It->Where()+FVector(0,0,150),It->Kind==AOperatorItem::Stash?TEXT("TAKE THEIR INTEL"):TEXT("TAKE THE DROP"),Cash);
    if(!Attack&&Ours.Seen!=OC::None)for(TActorIterator<AOperatorItem> It(GetWorld());It;++It)if(It->Kind==AOperatorItem::FuseBox&&!It->bOpen&&OC::GoalAt(0,Ours.Seen,It->Site).Work==EOperatorWork::Cut)Mark(It->Where()+FVector(0,0,160),TEXT("SWITCH ON"),FPen::Warn());
    if(!Attack){if(GS->Loose>=0)Mark(FVector(GS->Tracked)+FVector(0,0,150),TEXT("TROPHY"),Gold);return;}
    if(Ours.Job==OC::None)return;auto Asks=[&](EOperatorWork W,int32 I){return OC::GoalAt(0,Ours.Job,I).Work==W;};
    for(TActorIterator<AOperatorItem> It(GetWorld());It;++It){
        if(It->Carrier&&It->Carrier==Mine)continue;
        if(It->Kind==AOperatorItem::Trophy&&(It->bHome?GS->Loose<0&&Asks(EOperatorWork::Carry,It->Site):true))Mark(It->Where()+FVector(0,0,It->Carrier?230:It->bHome?175:95),!It->bHome?(It->Carrier?TEXT("TROPHY"):TEXT("WALK OVER IT TO CARRY IT")):OC::GoalAt(0,Ours.Job,It->Site).Flags&OperatorHold::Vip&&Ours.Vip!=Mine?TEXT("VIP LIFTS THIS"):FVector::Dist2D(It->Where(),From)<1300?TEXT("HOLD E TO LIFT"):It->Site?TEXT("TROPHY  B"):TEXT("TROPHY  A"),Gold);
        if(It->Kind==AOperatorItem::FuseBox&&It->bOpen&&Asks(EOperatorWork::Cut,It->Site)&&FVector::Dist2D(It->Where(),From)<2200)Mark(It->Where()+FVector(0,0,160),TEXT("FUSE BOX"),FPen::Alert());
        if(It->Kind==AOperatorItem::Bomb&&(Asks(EOperatorWork::Plant,0)||Asks(EOperatorWork::Plant,1))){
            if(It->bPlanted&&Ours.DecoyDevice&&FVector::Dist2D(It->Where(),From)>1300)continue;   // The site has a marker, and the alarm says which one it is.
            const bool Fake=Ours.DecoyDevice.Get()==*It;
            if(It->bPlanted||(!It->Carrier&&It->At.Z>-500)||(Ours.DecoyDevice&&It->Carrier))
                Mark(It->Where()+FVector(0,0,It->Carrier?220:70),Fake?TEXT("DECOY"):Ours.DecoyDevice?TEXT("REAL BOMB"):TEXT("BOMB"),Fake?FPen::Alert():FPen::Warn());
        }
    }
    if(GS->Loose>=0)Mark(FVector(GS->Exit)+FVector(0,0,120),TEXT("DELIVER"),Cash);
    if(Ours.Vip&&Ours.Vip!=Mine&&Ours.Vip->IsAlive())Mark(Ours.Vip->Eye()+FVector(0,0,62),TEXT("VIP"),FPen::Alert());
}
