#pragma once
#include <charconv>
#include <string>
#include <string_view>

// Numeric snapshot just before the second round's offers. Fixed order, no
// UObject references, player names, file paths or raw struct memory.
namespace OperatorPistol {
struct Seat {
    int primary=255, pistol=0, armour=0, helmet=0, kit=0, nades[4]={};
};
struct Team {
    int cash=0, job=0, offers[4]={}, clauses[2]={0,3};
    Seat seats[5]{};
};
struct Opening {
    int version=1, seed=0, level=2, mark=0;
    Team teams[2]{};

    template<class Visit> void Fields(Visit field){
        field(version,1,1);field(seed,1,10000000);field(level,1,3);field(mark,0,255);
        for(auto& t:teams){
            field(t.cash,-10000,40000);field(t.job,0,63);
            for(int& offer:t.offers)field(offer,0,63);
            field(t.clauses[0],0,2);field(t.clauses[1],3,255);
            for(auto& s:t.seats){
                field(s.primary,5,255);field(s.pistol,0,4);field(s.armour,0,100);
                field(s.helmet,0,1);field(s.kit,0,1);
                for(int i=0;i<4;++i)field(s.nades[i],0,i?1:2);
            }
        }
    }
    std::string Encode() const{
        Opening copy=*this;
        std::string out;
        copy.Fields([&](int v,int,int){
            if(!out.empty())out+='.';
            out+=std::to_string(v);
        });
        return out;
    }
    bool Decode(std::string_view text,int expectedSeed,int expectedLevel){
        Opening decoded;
        bool ok=true;
        decoded.Fields([&](int& v,int low,int high){
            if(!ok||text.empty()){ok=false;return;}
            const auto n=text.find('.');
            const auto part=text.substr(0,n);
            const auto end=part.data()+part.size();
            const auto value=std::from_chars(part.data(),end,v);
            ok=value.ec==std::errc{}&&value.ptr==end&&v>=low&&v<=high&&n!=text.size()-1;
            text.remove_prefix(n==text.npos?text.size():n+1);
        });
        if(!ok||!text.empty()||decoded.seed!=expectedSeed||decoded.level!=expectedLevel)return false;
        for(const auto& t:decoded.teams){
            if(t.offers[(t.job>>3)&3]!=t.job)return false;
            for(int i=0;i<4;++i)if(((t.offers[i]>>3)&3)!=i)return false;
            for(const auto& s:t.seats)if(s.primary!=255&&s.primary>=15)return false;
        }
        *this=decoded;
        return true;
    }
};
}
