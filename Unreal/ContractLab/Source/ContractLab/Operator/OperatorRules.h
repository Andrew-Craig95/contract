#pragma once

// Engine-independent policy used by the authoritative round code and the portable suite.
namespace OperatorRules {
// Capacity includes people waiting for the next round, never bot stand-ins.
constexpr int AssignTeam(int Blue,int Orange,int Size) {
    return Blue>=Size && Orange>=Size ? -1 : (Orange<Blue ? 1 : 0);
}
constexpr bool CanWatch(int Team,int Pending,int Seen) {
    return Seen>=0 && (Team>=0 ? Seen==Team : Pending>=0 ? Seen==Pending : Team==-1);
}
// A paid perk cannot shift a fast buyer's share onto the last teammate.
constexpr int Share(int Price,int Seats,int Seat) {
    return Price/Seats + (Seat<Price%Seats ? 1 : 0);
}
constexpr int AfterLoss(int Bank,int PriorLosses,int Debt,int Seats,bool Reset,bool Overtime) {
    const int Paid=Bank+9000+2000*(PriorLosses>2?2:PriorLosses);
    const int Left=(Paid>40000?40000:Paid)-Debt;
    return (Reset?4000:Overtime&&Left<20000?20000:Left<0?0:Left)/Seats;
}
constexpr bool LastRoundOnLoss(int Round,int Us,int Them,int Regulation,int ToWin) {
    return Round<=Regulation ? Them+1>=ToWin :
        (Round-Regulation)%2==0 && (Us!=Them+1 || Round-Regulation>=6);
}
constexpr bool CanThrow(int Held,int Requested,bool AliveAndArmed,int Stock) {
    return Requested>=0 && Requested<4 && Held==Requested && AliveAndArmed && Stock>0;
}
constexpr bool NextShotId(unsigned Last,unsigned Next) {
    return ((Last+1u)&65535u)==Next;
}
struct Cloud {
    float Radius,Height,Density;
    // Use the dense core of the noisy material, shrinking as its opacity fades.
    constexpr float Core() const {return Radius*.82f*Density;}
};
constexpr Cloud SmokeAt(float Age,float Size,float Life) {
    const float Rise=Age<0?0:Age>=.9f?1:Age/.9f;
    const float Growth=Rise*(2-Rise);
    const float Fade=(Life+1.5f-Age)/1.8f;
    return {Size*(Growth<.05f?.05f:Growth),20+75*Growth,Age<=0||Fade<0?0:Fade>1?1:Fade};
}
// Acceleration and the moving spread curve stay unchanged. The faster recovery
// only applies while grounded and inside the motor's accurate speed window.
constexpr float RecoverAim(float Shake,float Speed,float Dt,float Rate,bool Grounded,float Threshold) {
    const float Remaining=Shake-Dt*(Grounded&&Speed<=Threshold?12.f:Rate);
    return Remaining>Speed?Remaining:Speed;
}
// A shot names the move it was fired from. The server only ever uses its own record of that move.
// Stamps start over after Period seconds.
constexpr float StampGap(float Later,float Earlier,float Period) {
    const float Gap=Later-Earlier;
    return Gap>Period*.5f ? Gap-Period : Gap<-Period*.5f ? Gap+Period : Gap;
}
constexpr float StampWait=.05f;   // How long a shot waits for a move that has not arrived.
constexpr float StampAge=.1f;     // An older move than this cannot be claimed.
constexpr bool StampMissing(float Shot,float Newest,float Waited,float Period) {
    return StampGap(Shot,Newest,Period)>.0001f && Waited<StampWait;
}
constexpr bool StampAllowed(float Shot,float Newest,float LastShot,float Period) {
    return StampGap(Newest,Shot,Period)<=StampAge && (LastShot<0 || StampGap(Shot,LastShot,Period)>=0);
}
constexpr bool BeforeFuse(double Finish,double Expiry) {
    return Expiry<=0 || Finish<Expiry; // The explosion wins an exact tie.
}
constexpr bool InWindow(double Now,double Start,double End) {
    return Now>=Start && (End<=0 || Now<=End);
}
constexpr int RoundMark(int Winner,int Way,int Site) {
    return Winner|(Way<<1)|((Site+1)<<4);
}
constexpr int PaidSite(bool AttackWon,int Completed,int Armed) {
    return AttackWon ? (Completed>=0 ? Completed : Armed) : -1;
}
constexpr bool OpposingKill(int Killer,int Victim) {
    return Killer>=0 && Victim>=0 && Killer!=Victim;
}
}
