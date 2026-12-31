#pragma once

// Engine-independent policy used by the authoritative round code and the portable suite.
namespace OperatorRules {
// NewRound selects the opening post during planning. The live clock still
// belongs to the last round until GoLive runs, even on a fast simulation.
constexpr bool MayPush(bool live,float elapsed,float goAt,bool vip) {
    return live && elapsed>=goAt+(vip?6.f:0.f);
}
// Lanes 0 and 2 lead to sites A and B. Lane 1 goes through mid.
// The experiment changes only the decoy carrier's opening posts. Intel and
// the live device locations still decide where it eventually plants.
constexpr int AttackLane(int formation,int seat,int target,bool splitDecoy) {
    constexpr int lanes[][5]={{0,0,0,1,1},{0,0,1,1,2},{1,1,1,0,0},{0,0,0,0,1}};
    if(splitDecoy)return 2*(1-target);
    const int lane=lanes[formation][seat%5];
    return target?2-lane:lane;
}
// Simulation trials. Keep the full 12 s gathering window, and never change a rush.
constexpr float PushTime(float planned,bool quick) {
    return quick && planned>12.f ? 12.f+(planned-12.f)*.5f : planned;
}
// Count only attackers who could pick up the decoy. Keep the original lane
// on a tie. This assigns opening posts only, never orders a bodyguard.
constexpr int SupportedLane(int original,const int (&helpers)[3]) {
    int best=original;
    for(int lane=0;lane<3;++lane)if(helpers[lane]>helpers[best])best=lane;
    return best;
}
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
// A computer player with a scope brings it up as soon as it has somebody, and shoots once it has settled. This
// close there is no time for that, and the shot goes from the hip.
constexpr float HipRange=600.f;
constexpr bool WaitsForScope(bool scoped,float distance) {
    return scoped && distance>HipRange;
}
// Which gun a computer player carries when nobody is about: the main one while it has any rounds, loaded or not.
constexpr int CarriedSlot(int inHand,bool hasMain,int mainRounds) {
    return inHand>1 ? inHand : hasMain && mainRounds>0 ? 0 : 1;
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
constexpr float StampAge=.25f;    // An older move than this cannot be claimed. Long enough for a shot that was lost and sent again.
constexpr bool StampMissing(float Shot,float Newest,float Waited,float Period) {
    return StampGap(Shot,Newest,Period)>.0001f && Waited<StampWait;
}
// The nearest stamp to the claimed one that the server accepts: not ahead of the moves that came, not too old, not before the last shot.
constexpr float StampWithin(float Shot,float Newest,float LastShot,float Period) {
    float Use=Shot;
    if(!(StampGap(Newest,Shot,Period)<=StampAge)) Use=Newest>=StampAge?Newest-StampAge:Newest-StampAge+Period;
    if(LastShot>=0 && StampGap(Use,LastShot,Period)<0) Use=LastShot;
    return StampGap(Use,Newest,Period)>0 ? Newest : Use;
}
// The allowed shot time can lie between records. Enforce both bounds again
// on the pose we actually use. Records arrive oldest first, including at wrap.
template<class Record>
const Record* NearestShotMove(const Record* Moves,int Count,float ShotTime,float LastShot,float Period) {
    if(Count<=0)return nullptr;
    const float Newest=Moves[Count-1].Stamp;
    const Record* Best=nullptr;
    float BestDistance=0;
    for(int I=Count-1;I>=0;--I){
        const float Time=Moves[I].Stamp;
        const float Age=StampGap(Newest,Time,Period);
        if(Age<0 || Age>StampAge || (LastShot>=0 && StampGap(Time,LastShot,Period)<0))continue;
        const float Gap=StampGap(Time,ShotTime,Period);
        const float Distance=Gap<0?-Gap:Gap;
        if(!Best || Distance<BestDistance){Best=&Moves[I];BestDistance=Distance;}
    }
    return Best;   // Prefer the more recent record on an exact tie.
}
// Stamps start over, so after a long pause the gap between two of them says nothing. Then the clock has to do.
constexpr bool StampsCompare(float Pause,float Period) { return Pause<Period*.25f; }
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
