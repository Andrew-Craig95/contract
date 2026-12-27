#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "ContractMatchRules.h"

// Plot the ground routes around solid cover and optional raised shortcuts. Build a shared walking grid once
// from the loaded map. Cells store clearance for a standing operator, not rays.
namespace ContractBots {
constexpr int Cell=50, Width=201, Height=161, Count=Width*Height;
struct Point { float x=0,y=0; };
inline int Index(Point p){
    const int x=std::clamp(int(std::round(p.x/Cell))+Width/2,0,Width-1);
    const int y=std::clamp(int(std::round(p.y/Cell))+Height/2,0,Height-1);
    return y*Width+x;
}
inline Point At(int i){return {float((i%Width-Width/2)*Cell),float((i/Width-Height/2)*Cell)};}
inline float Dist2(Point a,Point b){return (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y);}
struct Routes {
    std::vector<unsigned char> solid=std::vector<unsigned char>(Count);
    std::vector<int> next[10], approach[2];
    Point gate[2]{};
    bool hasGate[2]{};
    void SetGate(int site,Point p){hasGate[site]=true;gate[site]=p;}
    void Block(float x,float y,float z,float w,float d,float h){
        if(z+h*.5f<=5.f||z-h*.5f>=180.f)return;
        // Reserve room around corners to brake before a change of direction.
        const float rx=w*.5f+58, ry=d*.5f+58;
        const int lo=Index({x-rx,y-ry}), hi=Index({x+rx,y+ry});
        for(int row=lo/Width;row<=hi/Width;++row){
            for(int col=lo%Width;col<=hi%Width;++col){
                const int i=row*Width+col;
                auto p=At(i);
                if(std::abs(p.x-x)<rx && std::abs(p.y-y)<ry)solid[i]=1;
            }
        }
    }
    int Closest(Point p,const std::vector<int>* route=nullptr) const{
        int best=-1;
        float score=1.e12f;
        for(int i=0;i<Count;++i){
            if(solid[i]||(route&&(*route)[i]<0))continue;
            const float ds=Dist2(p,At(i));
            if(ds<score){best=i;score=ds;}
        }
        return best;
    }
    void Flood(std::vector<int>& route,int goal) const{
        route.assign(Count,-1);
        std::vector<int> open{goal};
        route[goal]=goal;
        for(std::size_t j=0;j<open.size();++j){
            const int from=open[j];
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                const int to=from+dy*Width+dx;
                if(to<0||to>=Count||std::abs(to%Width-from%Width)>1)continue;
                if(solid[to]||route[to]>=0||solid[from+dx]||solid[from+dy*Width])continue;
                route[to]=from;open.push_back(to);
            }
        }
    }
    bool Build(int site,Point centre){
        constexpr Point spread[]={{0,0},{-145,0},{145,0},{0,-125},{0,125}};
        for(int slot=0;slot<5;++slot){
            const int goal=Closest({centre.x+spread[slot].x,centre.y+spread[slot].y});
            if(goal<0||Dist2(At(goal),centre)>220*220)return false;
            Flood(next[site*5+slot],goal);
        }
        if(hasGate[site]){
            const int target=Closest(gate[site]);
            if(target<0||next[site*5][target]<0)return false;
            Flood(approach[site],target);
        }
        return true;
    }
    static bool OuterSlot(int slot){return slot==0||slot==1||slot==3;}
    Point AimPoint(int site,int slot,Point pos,bool& outer) const{
        if(outer&&(!hasGate[site]||Dist2(pos,gate[site])<145*145))outer=false;
        const auto& route=outer?approach[site]:next[site*5+slot];
        if(route.empty())return pos;
        int i=Index(pos);
        if(route[i]<0){
            i=Closest(pos,&route);
            return i<0?pos:At(i);
        }
        const int stride=route[i]-i;
        // Avoid cutting corners: look ahead only along the current straight.
        for(int k=0;k<5&&route[i]-i==stride;++k)i=route[i];
        return At(i);
    }
};
inline int Objective(bool attacking,int slot,int round,int a,int b){
    const int mainSite=(round+round/3)%2;
    if(!attacking){
        if(a!=b&&std::max(a,b)>=5)return a>b?0:1;
        return slot%2;
    }
    // Three commit, two split. Rotate onto a sustained capture.
    if(a!=b&&std::max(a,b)>=20)return a>b?0:1;
    return slot<3?mainSite:1-mainSite;
}
inline int Buy(int allowance,int slot,int round){
    if(allowance>=1700&&(round+slot)%3==0)return 3;
    if(allowance>=1600)return 2;
    return allowance>=850?1:0;
}
struct Skill {float reaction,scatter,pause;};
inline Skill Difficulty(int level){
    return level==1?Skill{.52f,3.2f,.58f}:level==3?Skill{.19f,.72f,.21f}:Skill{.32f,1.55f,.35f};
}
}
