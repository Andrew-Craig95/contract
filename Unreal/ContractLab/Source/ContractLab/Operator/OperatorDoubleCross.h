#pragma once

// A single bomb and two ways to disarm it. Server times, in seconds.
namespace OperatorDoubleCross {
constexpr float Fuse=32.f;
constexpr float Shutdown=15.f;
constexpr int Relay(bool enabled,int plantedSite) {
    return enabled && (plantedSite==0 || plantedSite==1) ? 1-plantedSite : -1;
}
constexpr bool CanStart(double now,double fuseEnds) {
    return now+Shutdown<fuseEnds;
}
// Parallel holds never pool time. Only the earliest valid finish goes public.
constexpr double Earliest(double current,double start,double fuseEnds) {
    return CanStart(start,fuseEnds) && (current<=0 || start+Shutdown<current) ?
        start+Shutdown : current;
}
constexpr bool InRing(double distance,double heightDelta,double radius) {
    return distance<radius && heightDelta>-80 && heightDelta<80;
}
}
