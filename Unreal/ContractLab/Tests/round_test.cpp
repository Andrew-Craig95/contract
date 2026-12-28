// Rules of the 5v5 contract match that don't need the engine. Named after the review's findings.
#undef NDEBUG
#include "../Source/ContractLab/Public/ContractRoundRules.h"
#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include <cassert>
#include <iostream>
using namespace ContractRound;
/** Milliseconds from a full run until aim is steady, by letting go or by braking the other way. */
static float Settle(float run,bool reverse,int hz){
    ContractMotor::V2 v{run,0};float shake=1;const float dt=1.f/hz;bool braked=false;
    for(int i=1;i<hz*2;++i){
        const bool back=reverse&&v.x>0;v=ContractMotor::Step(v,{back?-1.f:0.f,0},back?1.f:0.f,run,true,dt);braked|=back;
        shake=std::max(ContractMotor::Length(v)/run,shake-dt*SettleRate(run,braked));if(shake<.02f)return 1000*i*dt;
    }
    return 9999;
}
int main(){
    // OP-08: the moment it was finished decides, not the moment the server looked. A tie goes to the defenders.
    assert(DefuseInTime(100,10,110));assert(DefuseInTime(100,5,140));
    assert(!DefuseInTime(100.05f,10,110));assert(!DefuseInTime(105.25f,5,110));
    // OP-32: nothing counts after its time is up, and no limit means always.
    assert(InTime(20,20)&&!InTime(20.1f,20)&&InTime(500,0));
    // OP-17: the money the HUD promises is the money the server pays.
    assert(OpeningBank(1,900)==4000&&OpeningBank(7,33000)==4000);
    assert(OpeningBank(2,-3000)==-3000&&OpeningBank(12,500)==500);
    assert(OpeningBank(13,500)==20000&&OpeningBank(14,31000)==31000);
    assert(LossPay(1)==9000&&LossPay(2)==11000&&LossPay(3)==13000&&LossPay(9)==13000);
    assert(AfterRound(38000,15000,3000)==37000);   // The cap first, then the debt.
    assert(AfterRound(-4000,9000,0)==5000);
    assert(ShareAfterLoss(2,1000,0,0,5)==2000&&ShareAfterLoss(2,1000,0,0,2)==5000);
    assert(ShareAfterLoss(6,30000,2,0,5)==800);    // Sides swap: everything starts over.
    assert(ShareAfterLoss(12,0,0,0,5)==4000);      // A lost twelfth round can lead to overtime with a full buy, not to a fresh start.
    assert(ShareAfterLoss(3,-9000,0,5000,5)==0);
    for(int round=1;round<18;++round)for(int bank=-10000;bank<=40000;bank+=500)for(int row=0;row<4;++row)
        assert(ShareAfterLoss(round,bank,row,0,5)*5<=BankMost&&ShareAfterLoss(round,bank,row,2000,5)<=ShareAfterLoss(round,bank,row,0,5));
    // OP-16: alone you decide. In company somebody else has to agree, and asking twice takes it back.
    assert(Agree(1,false,false)==Consent::Go&&Agree(1,true,true)==Consent::Go);
    assert(Agree(2,false,false)==Consent::Ask&&Agree(3,true,false)==Consent::Go&&Agree(2,true,true)==Consent::Withdraw);
    // OP-17: what the HUD says about the next round depends on there being one.
    assert(Finished(7,2,9)&&!Finished(6,5,11)&&!Finished(6,6,12)&&Finished(7,5,12)&&!Finished(7,6,13)&&Finished(8,6,14)&&!Finished(7,7,14)&&Finished(9,9,18));
    // OP-07: never more than a team holds.
    assert(Seat(0,0,5)==0&&Seat(1,0,5)==1&&Seat(5,4,5)==1&&Seat(5,5,5)==-1&&Seat(1,1,1)==-1);
    int team[2]={0,0};for(int i=0;i<10;++i)++team[Seat(team[0],team[1],5)];assert(team[0]==5&&team[1]==5&&Seat(team[0],team[1],5)==-1);
    // OP-20: nothing blocks sight before it can be seen or after it has gone, and the blocking part is never larger than the drawn one.
    assert(!SmokeAt(0,16,300).Blocks&&SmokeAt(.9f,16,300).Blocks&&SmokeAt(10,16,300).Radius==300&&SmokeAt(10,16,300).Height==95);
    int changes=0;bool was=false;for(float age=0;age<20;age+=.01f){const auto s=SmokeAt(age,16,300);assert(!s.Blocks||(s.Thick>=.5f&&s.Radius>=150));changes+=s.Blocks!=was;was=s.Blocks;}assert(changes==2&&!was);
    // OP-28: stopping on purpose beats letting go with every gun, and is still not instant.
    for(const float run:{470.f,530.f,550.f,575.f,600.f})for(const int hz:{64,128,240}){
        const float pressed=Settle(run,true,hz),released=Settle(run,false,hz);assert(pressed<released*.6f&&pressed>90&&released>330);
        if(hz==128)std::cout<<"Steady at run speed "<<run<<": counter-strafe "<<pressed<<" ms, letting go "<<released<<" ms\n";
    }
    std::cout<<"Round rules passed.\n";
}
