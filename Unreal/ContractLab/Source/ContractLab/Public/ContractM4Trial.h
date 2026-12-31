#pragma once

// One session per standalone range. A life is one fresh armoured target.
// Never write a weapon asset or change the normal damage curve.
namespace ContractM4Trial {
constexpr float Candidate=.77f;
constexpr float LimitCm=2000.f;
struct Session {
    static constexpr int Pairs=4, Required=2;
    int pair=0, side=0, order=0, original=0, alternative=0, ties=0;
    int downs[2]={}, clean[2]={}, totals[2]={}, torso[2]={};
    bool enabled=false, valid=true, bodyOnly=true;
    int hits=0;

    void Begin(unsigned draw){
        // All six ways for each version to lead exactly two comparisons.
        constexpr int orders[]={3,5,6,9,10,12};
        *this=Session{};
        order=orders[draw%6];
        enabled=true;
    }
    bool Done() const{return pair>=Pairs;}
    bool Active() const{return enabled&&!Done();}
    bool Changed() const{return Active()&&(((order>>pair)&1)!=side);}
    bool Ready() const{return Active()&&downs[0]>=Required&&downs[1]>=Required;}
    void Fresh(){hits=0;valid=bodyOnly=true;}
    void Hit(bool localM4,bool body,float cm){
        if(!Active())return;
        ++hits;
        valid&=localM4&&cm>0&&cm<=LimitCm;
        bodyOnly&=body;
    }
    void Down(){
        if(!Active()||!valid||hits==0)return;
        ++downs[side];++totals[Changed()];
        if(bodyOnly){++clean[side];++torso[Changed()];}
        Fresh();
    }
    // Any action discards partial target damage only if it succeeds.
    bool Switch(){
        if(!Active())return false;
        side=1-side;Fresh();return true;
    }
    bool Vote(bool tie){
        if(!Ready())return false;
        if(tie)++ties;
        else if(Changed())++alternative;
        else ++original;
        ++pair;side=0;
        downs[0]=downs[1]=clean[0]=clean[1]=0;
        Fresh();return true;
    }
};
}
