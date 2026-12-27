#include "../Source/ContractLab/Public/ContractBotRules.h"
#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ContractBots;

int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream map(argv[1]);
    Routes field;
    Point site[2], starts[10];
    for(auto& p:site)map>>p.x>>p.y;
    for(auto& p:starts)map>>p.x>>p.y;
    int gates=0;
    map>>gates;
    assert(map.good()&&(gates==0||gates==2));
    for(int i=0;i<gates;++i){
        Point pt;
        map>>pt.x>>pt.y;
        field.SetGate(i,pt);
    }
    float x,y,z,w,d,h;
    struct Box { float x,y,w,d; };
    std::vector<Box> boxes;
    while(map>>x>>y>>z>>w>>d>>h){
        field.Block(x,y,z,w,d,h);
        if(z+h*.5f>5&&z-h*.5f<180)boxes.push_back({x,y,w*.5f,d*.5f});
    }
    assert(map.eof());

    int checked=0;
    for(int s=0;s<2;++s){
        assert(field.Build(s,site[s]));
        for(int slot=0;slot<5;++slot)for(const auto start:starts){

            assert(field.next[s*5+slot][Index(start)]>=0);
            for(int wide=0;wide<=(gates&&start.x<0?1:0);++wide)for(int hz:{30,60,144}){
                bool outer=wide;
                Point pos=start,aim{};
                ContractMotor::V2 v{},input{};
                for(int f=0;f<hz*28;++f){
                    if(f%int(std::ceil(.05f*hz))==0){
                        aim=field.AimPoint(s,slot,pos,outer);
                        if(Dist2(pos,aim)<=18*18)input={};
                        else input=ContractMotor::Normalize({aim.x-pos.x,aim.y-pos.y});
                    }
                    for(float left=1.f/hz;left>1.e-6f;){
                        float dt=std::min(left,1.f/128);
                        v=ContractMotor::Step(v,input,ContractMotor::Length(input),550,true,dt);
                        // Slide along blocked axes with a conservative square capsule footprint.
                        auto blocked=[&](Point p){
                            for(const auto& box:boxes)if(std::abs(p.x-box.x)<box.w+34&&std::abs(p.y-box.y)<box.d+34)return true;
                            return false;
                        };
                        if(blocked({pos.x+v.x*dt,pos.y}))v.x=0;
                        pos.x+=v.x*dt;
                        if(blocked({pos.x,pos.y+v.y*dt}))v.y=0;
                        pos.y+=v.y*dt;left-=dt;
                    }
                    if(Dist2(pos,site[s])<235*235)break;
                }
                if(Dist2(pos,site[s])>=235*235){
                    std::cerr<<"stalled "<<s<<" slot "<<slot<<" "<<start.x<<" "<<start.y<<" "<<hz<<" at "<<pos.x<<","<<pos.y<<" goal "<<aim.x<<","<<aim.y<<"\n";
                    return 1;
                }
                assert(!outer);
                ++checked;
            }
        }
    }
    for(int n=0;n<=15000;n+=50){
        ContractMatch::Ledger b;b.bank=n;
        for(int slot=1;slot<5;++slot){
            const int share=std::max(0,(n-2400)/4);
            const int cost=ContractMatch::WeaponPrice(Buy(share,slot,1));
            assert(cost<=share);
            b.bank-=cost+(share-cost>=400?400:0);
        }
        assert(b.bank>=std::min(n,2400));
    }
    assert(Difficulty(1).reaction>Difficulty(2).reaction && Difficulty(2).scatter>Difficulty(3).scatter);
    for(int i=0;i<5;i++){
        assert(Objective(false,i,1,0,40)==1&&Objective(true,i,1,35,0)==0);
        assert(Objective(true,i,1,0,0)!=Objective(true,i,2,0,0));
    }
    std::cout<<"BOTS: "<<checked<<" simulated paths, purchase reserves, rotations and difficulty checks passed\n";
}
