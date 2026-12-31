// The combat overlay, F6 or -OperatorCombat. Shows what the traces record, while you play. Not in Shipping builds.
#include "OperatorCharacter.h"
#include "OperatorGun.h"
#include "OperatorPen.h"
#include "OperatorRange.h"
#include "OperatorWeaponData.h"
#include "ContractFeedback.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"

void AOperatorHUD::DrawCombat(const FOperatorPen& Pen,const AOperatorController* PC,const AOperatorCharacter* C){
#if !UE_BUILD_SHIPPING
    using FPen=FOperatorPen;const auto& Gun=*C->Gun;const auto* W=Gun.Weapon();if(!W)return;
    const float Wide=372,X=Pen.W-36-Wide,Right=X+Wide-14,Now=GetWorld()->GetTimeSeconds();float Y=250;
    const auto& Notes=Gun.Notes();constexpr float Line=25;
    Pen.Box(X,Y,Wide,196+Line*FMath::Max(1,Notes.Num())+34,FPen::Plate(.8f));Pen.Box(X,Y,3,196+Line*FMath::Max(1,Notes.Num())+34,FPen::Alert());
    auto Row=[&](const TCHAR* Name,const FString& Value,const FLinearColor& Ink){Pen.Text(Name,X+16,Y,21,FPen::Soft());Pen.Text(Value,Right,Y,21,Ink,1);Y+=Line;};
    Y+=8;Pen.Text(TEXT("COMBAT"),X+16,Y,21,FPen::Alert());Pen.Text(TEXT("F6 hides this"),Right,Y+2,18,FPen::Soft(),1,false);Y+=28;
    const float Unsteady=C->Unsteady(),Moving=ContractFeedback::MotionPenalty(Unsteady),Cone=Gun.SpreadNow();const bool Air=C->GetCharacterMovement()->IsFalling();
    Row(TEXT("Speed"),FString::Printf(TEXT("%.2f of %.2f m/s"),C->GetVelocity().Size2D()/100,C->GetCharacterMovement()->GetMaxSpeed()/100),FPen::Ink());
    Row(TEXT("Cone"),FString::Printf(TEXT("%.2f\u00B0"),Cone),FPen::Ink());
    Row(TEXT("Aim"),Air?FString(TEXT("in the air")):Moving>0?FString::Printf(TEXT("unsteady, adds %.2f\u00B0"),(W->SpreadRunning-W->SpreadStanding)*Moving):FString(TEXT("steady")),Air||Moving>0?FPen::Alert():FPen::Ink());
    Row(TEXT("Spray"),FString::Printf(TEXT("%.1f rounds of heat"),Gun.HeatNow()),FPen::Ink());
    const auto* Net=PC->GetNetConnection();
    Row(TEXT("Connection"),Net&&GetNetMode()==NM_Client?FString::Printf(TEXT("%.0f ms, %.1f%% lost"),PC->PlayerState?PC->PlayerState->GetPingInMilliseconds():0.f,FMath::Max(Net->GetInLossPercentage().GetAvgLossPercentage(),Net->GetOutLossPercentage().GetAvgLossPercentage())*100):FString(TEXT("this PC is the host")),FPen::Ink());
    Y+=6;Pen.Box(X+16,Y,Wide-30,1,FLinearColor(1,1,1,.2f));Y+=4;
    const float A=X+16,B=X+78,D=X+196;
    Pen.Text(TEXT("Shot"),A,Y,18,FPen::Soft());Pen.Text(TEXT("You saw"),B,Y,18,FPen::Soft());Pen.Text(TEXT("Server"),D,Y,18,FPen::Soft());Pen.Text(TEXT("Cone"),Right,Y,18,FPen::Soft(),1);Y+=23;
    using EFate=UOperatorGun::EFate;
    auto Say=[](EFate F,int32 Who){return F==EFate::Miss?FString(TEXT("miss")):F==EFate::Refused?FString(TEXT("refused")):FString::Printf(TEXT("%s, %d"),F==EFate::Head?TEXT("head"):F==EFate::Friend?TEXT("teammate"):TEXT("body"),Who);};
    if(Notes.IsEmpty())Pen.Text(TEXT("Fire to compare what you saw with the server."),A,Y,19,FPen::Soft(),0,false);
    for(int32 I=Notes.Num()-1;I>=0;--I){   // The newest on top.
        const auto& N=Notes[I];const bool Waits=N.Server==EFate::Waiting,Same=UOperatorGun::Agrees(N);const FLinearColor Ink=Waits?FPen::Soft():Same?FPen::Ink():FPen::Warn();
        Pen.Text(FString::FromInt(N.Id),A,Y,20,FPen::Soft());Pen.Text(Say(N.Mine,N.Saw),B,Y,20,FPen::Ink());
        Pen.Text(Waits?(Now-N.At>1?TEXT("no answer"):TEXT("...")):*Say(N.Server,N.Met),D,Y,20,Ink);
        const bool Known=!Waits&&N.Server!=EFate::Refused;const float Off=N.ServerSpread-N.Spread;
        Pen.Text(!Known||FMath::Abs(Off)<.02f?FString::Printf(TEXT("%.2f\u00B0"),N.Spread):FString::Printf(TEXT("%.2f / %.2f\u00B0"),N.Spread,N.ServerSpread),Right,Y,20,Known&&FMath::Abs(Off)>=.02f?FPen::Warn():FPen::Ink(),1);Y+=Line;
    }
    if(Notes.IsEmpty())Y+=Line;
    Y+=2;Pen.Text(FString::Printf(TEXT("%d of %d answers agree, %d hits"),Gun.Agreed,Gun.Judged,Gun.Hits),A,Y,20,Gun.Agreed==Gun.Judged?FPen::Ink():FPen::Alert());
#endif
}
