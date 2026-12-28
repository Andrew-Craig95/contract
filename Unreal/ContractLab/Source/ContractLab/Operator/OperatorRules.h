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
constexpr bool BeforeFuse(double Finish,double Expiry) {
    return Expiry<=0 || Finish<Expiry; // The explosion wins an exact tie.
}
constexpr bool InWindow(double Now,double Start,double End) {
    return Now>=Start && (End<=0 || Now<=End);
}
constexpr int PaidSite(bool AttackWon,int Completed,int Armed) {
    return AttackWon ? (Completed>=0 ? Completed : Armed) : -1;
}
constexpr bool OpposingKill(int Killer,int Victim) {
    return Killer>=0 && Victim>=0 && Killer!=Victim;
}
}
