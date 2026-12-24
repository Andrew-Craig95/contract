#pragma once
#include <algorithm>
namespace ContractBreach {
constexpr float ArmSeconds=3.f,DefuseSeconds=5.f,FuseSeconds=35.f;
constexpr bool Eligible(bool attacking,int site,int planted){
    return (site==0||site==1)&&(attacking?planted<0:planted==site);
}
constexpr float Duration(bool armed){return armed?DefuseSeconds:ArmSeconds;}
enum class Result { Ongoing,Attack,Defence,Draw };
constexpr Result Wipe(int attackers,int defenders,bool planted){
    if(defenders==0)return attackers>0||planted?Result::Attack:Result::Draw;
    if(!attackers&&!planted)return Result::Defence;
    return Result::Ongoing;
}
struct Hold {
    float start=-1;
    int site=-1;
    void Cancel(){start=-1;site=-1;}
    bool Active()const{return site>=0;}
    bool Update(float now,int requested,bool held,bool steady){
        if(!held||!steady||requested<0){Cancel();return false;}
        if(site==requested)return false;
        site=requested;start=now;return true;
    }
    bool Complete(float now,bool armed,float deadline)const{
        const float finish=start+Duration(armed);
        return Active()&&now>=finish&&finish<deadline;
    }
};
inline float Fraction(float now,float start,bool armed){
    return start<0?0.f:std::clamp((now-start)/Duration(armed),0.f,1.f);
}
inline float PulseGap(float remaining){return remaining<=5?.23f:remaining<=12?.5f:1.f;}
}
