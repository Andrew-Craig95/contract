#pragma once
// Server-only rules. Publish the two site deadlines, never this structure.
// Time is the scheduled completion of an action on the server clock.
namespace OperatorFalseFlag {
constexpr double Inspect = 2.;
enum class Effect { None, ClearDecoy, Defused, Explode };
struct Round {
    int Real = -1;
    int Fake = -1;
    bool Spent = false;
    double Until[2] = {};

    double Fuse() const { return Real < 0 ? 0. : Until[Real]; }
    bool CanPlant(bool decoy,int site) const {
        return site>=0 && site<2 && Until[site]==0 &&
               (decoy ? Fake<0 && !Spent : Real<0);
    }
    bool Plant(bool decoy,int site,double finish,double seconds) {
        if(!CanPlant(decoy,site) || seconds<=0 || (Real>=0 && finish>=Fuse()))return false;
        Until[site]=finish+seconds;
        if(decoy)Fake=site;else Real=site;
        return true;
    }
    // Both progress bars use normal defuse time. Only the server shortens the
    // work for the decoy. Releasing E before two seconds reveals nothing.
    double Complete(bool onDecoy,double start,double duration) const {
        return start+(onDecoy?Inspect:duration);
    }
    Effect InspectSite(int site,double finish) const {
        if(Real>=0 && finish>=Fuse())return Effect::Explode;
        if(site<0||site>=2||Until[site]<=finish)return Effect::None;
        return site==Fake ? Effect::ClearDecoy : Effect::Defused;
    }
    Effect Due(double now) const {
        if(Real>=0 && now>=Fuse())return Effect::Explode;
        if(Fake>=0 && now>=Until[Fake])return Effect::ClearDecoy;
        return Effect::None;
    }
    void ClearDecoy(){
        if(Fake>=0)Until[Fake]=0;
        Fake=-1;
        Spent=true;
    }
    // A dummy cannot buy overtime, preserve the round after a wipe or earn pay.
    bool KeepsRound(bool realPlantInProgress) const {return Real>=0 || realPlantInProgress;}
};
// Deliberately takes public information only, including for bot defenders.
inline int FirstAlarm(double a,double b){
    if(a<=0)return b>0?1:-1;
    return b>0 && b<a ? 1 : 0;
}
}
