// Offline human-input hypotheses. Recipe order and compilation live in duel_lab.py.
#include "../Source/ContractLab/Operator/OperatorShopRules.h"
#include "../Source/ContractLab/Public/ContractMoveMath.h"
#include "../Source/ContractLab/Public/ContractFeedback.h"
#include <array>
#include <cassert>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr double Rad=3.141592653589793/180, Window=2.5;
struct Gun {
    std::string name;
    float price,rpm,automatic,mag,reserve,reload,commit,equip,speed,damage,head,limb,pierce,start,end,scale;
    float still,run,air,bloom,crouch,hip,zoom,reset,kickSpeed,recovery,climb,up,side,count;
    float interval()const{return 60.f/rpm;}
    float base(int m)const{return damage*(1+std::clamp((m*100-start)/(end-start),0.f,1.f)*(scale-1));}
    int hits(int m,bool high,bool armour)const{
        return OperatorShopRules::HitsToKill(base(m)*(high?head:1),pierce,high,armour);
    }
    std::pair<double,double> kick(int i)const{
        const int n=int(count);
        if(i>=n)i=n-6+(i-n)%6;
        if(!climb){
            constexpr double seq[]={0,1,-1.2,1.4,-.8,.6};
            return {side*seq[i],up};
        }
        return {side*up*.36*std::sin(std::max(0,i-2)*.42)*std::min(1.,i/6.),
                up*(i<8?.62+.38*std::min(1.,i/4.):.47)};
    }
};
Gun parse(const std::string& line){
    Gun g{};
    std::istringstream s(line);
    if(!(s>>g.name>>g.price>>g.rpm>>g.automatic>>g.mag>>g.reserve>>g.reload>>g.commit>>g.equip
         >>g.speed>>g.damage>>g.head>>g.limb>>g.pierce>>g.start>>g.end>>g.scale>>g.still>>g.run
         >>g.air>>g.bloom>>g.crouch>>g.hip>>g.zoom>>g.reset>>g.kickSpeed>>g.recovery
         >>g.climb>>g.up>>g.side>>g.count)||g.count<6||g.rpm<=0||g.end<=g.start||g.mag<1)
        throw std::runtime_error("bad weapon row: "+line);
    return g;
}
int steady(const Gun& g,bool reverse){
    ContractMotor::V2 v{g.speed,0};
    float shake=1;
    const float rate=2.6f+2*std::clamp(((g.zoom?530.f:g.speed)-530)/60.f,0.f,1.f);
    constexpr float dt=1.f/128;
    for(int n=1;n<=256;n++){
        v=ContractMotor::Step(v,{reverse?-1.f:0.f,0},reverse?1:0,g.speed,true,dt);
        if(reverse&&v.x<0)v={}; // release the opposite key at the stop
        shake=OperatorRules::RecoverAim(shake,v.x/g.speed,dt,rate,true,ContractFeedback::SteadyFraction);
        if(ContractFeedback::MotionPenalty(shake)==0)return int(std::round(1000*n*dt));
    }
    throw std::runtime_error("no steady state");
}
struct Profile {const char* name; double delay,error,control,tap;};
constexpr Profile profiles[]={{"loose",.30,.52,.48,.22},{"regular",.235,.30,.73,.17},{"precise",.18,.15,.90,.13}};
enum Mode {Standing,Running,Crouching,Burst,Body,NoArmour,Hip};
constexpr const char* names[]={"standing","running","crouching","burst","body","no_armour","hip"};
struct Noise {double x,y,px,py;};
struct Trial {
    double delay,x,y,aim;
    std::array<Noise,40> shots; // More than 2.5 s at 880 RPM, including the first shot.
    Trial(std::mt19937& rng){
        std::normal_distribution<double> normal;
        std::uniform_real_distribution<double> unit;
        delay=normal(rng);x=normal(rng);y=normal(rng);aim=unit(rng);
        for(auto& q:shots){
            const double a=unit(rng)*360*Rad,r=std::sqrt(unit(rng));
            q={normal(rng),normal(rng),r*std::cos(a),r*std::sin(a)};
        }
    }
};
enum Zone {Miss,Head,Torso,Arm,Leg};
Zone hit(double x,double y){
    const double w=std::abs(x);
    if(w<=9&&y>=27&&y<=51)return Head;
    if(y>=-35&&y<27)return w<=18?Torso:w<=28?Arm:Miss;
    return y>=-110&&y< -35&&w<=18?Leg:Miss;
}
struct Result {double time=0; bool first=false;};
Result fire(const Gun& g,int m,Profile p,Mode mode,const Trial& t,double headShare){
    Result result;
    const double interval=g.interval(),cadence=g.automatic?interval:std::max(interval,p.tap);
    double now=std::max(.10,p.delay+.044*t.delay),heat=0,dx=0,dy=0;
    const double aim=mode!=Body&&t.aim<headShare?39.:0.;
    const double motion=ContractFeedback::MotionPenalty(mode==Running?1.f:0.f);
    const double spread=g.still*(mode==Crouching?g.crouch:1)+(g.run-g.still)*motion+(mode==Hip?g.hip:0);
    float hp=100;
    int plate=mode==NoArmour?0:100;
    for(int i=0;i<g.mag&&now<=Window;++i){
        const auto& q=t.shots.at(i);
        const double cone=std::tan((spread+std::min(heat,12.)*g.bloom)*Rad)*100*m;
        const double x=100*m*Rad*(dx+p.error*(.8*t.x+.6*q.x))+q.px*cone;
        const double y=aim+100*m*Rad*(dy+p.error*(.8*t.y+.6*q.y))+q.py*cone;
        const Zone zone=hit(x,y);
        if(!i)result.first=zone!=Miss;
        if(zone!=Miss){
            float amount=g.base(m)*(zone==Head?g.head:zone==Torso?1:g.limb);
            if(plate&&zone!=Leg){
                const float through=amount*g.pierce;
                if(zone!=Head)plate=std::max(0,int(plate-(amount-through)*.6f));
                amount=through;
            }
            hp-=amount;
            if(hp<=0){result.time=now;break;}
        }
        const double pause=mode==Burst&&g.automatic&&i%3==2?.32:cadence;
        const auto [yaw,pitch]=g.kick(int(heat));
        const double residual=(1-p.control)*(1-std::exp(-g.kickSpeed*pause));
        // Hypothetical player re-centring plus vertical camera return after 140 ms.
        dx=(dx+yaw*residual)*std::exp(-pause*2.5);
        dy=(dy+pitch*residual)*std::exp(-pause*2.5);
        dy-=std::min(2.25,dy)*(1-std::exp(-g.recovery*std::max(0.,pause-.14)));
        heat=(heat+1)*(1-std::clamp((pause-1.6*interval)/g.reset,0.,1.));
        now+=pause;
    }
    return result;
}
struct Counts {
    int first=0,wins=0,losses=0,ties=0;
    std::vector<double> kills;
    void record(Result shot,Result opponent){
        first+=shot.first;
        if(shot.time)kills.push_back(shot.time);
        if(shot.time==opponent.time)++ties;
        else if(shot.time&&(!opponent.time||shot.time<opponent.time))++wins;
        else ++losses;
    }
    int median(){
        if(kills.empty())return -1;
        std::sort(kills.begin(),kills.end());
        return int(std::round(500*(kills[kills.size()/2]+kills[(kills.size()-1)/2])));
    }
};
}
int main(int argc,char** argv){
    if(argc!=5)return 2;
    const int n=std::stoi(argv[1]);
    std::mt19937 rng(std::stoul(argv[2]));
    std::vector<Gun> guns;
    for(std::string row;std::getline(std::cin,row);)guns.push_back(parse(row));
    if(guns.size()!=15||n<1)return 2;
    auto find=[&](const char* name){
        for(auto& g:guns)if(g.name==name)return g;
        throw std::runtime_error("missing named gun");
    };
    const Gun m4=find("M4"),reference=find(argv[3]);
    const double headShare=std::stod(argv[4]);
    // Sensitivity only. These copies never go into an asset or game process.
    Gun test=m4;test.name="M4_test77";test.pierce=.77f;guns.push_back(test);
    assert(hit(0,39)==Head&&hit(21,0)==Arm&&hit(0,-60)==Leg);
    std::cout<<"gun,metres,profile,mode,trials,first_hits,kills,median_kill_ms,wins,losses,draws,body,vest,head,helmet,vest_ms,brake_ms,coast_ms,opponent,head_share,seed\n";
    for(int m:{5,10,20,30,50})for(auto p:profiles)for(Mode mode:{Standing,Running,Crouching,Burst,Body,NoArmour,Hip}){
        std::vector<Counts> stats(guns.size());
        for(int t=0;t<n;t++){
            const Trial left(rng),right(rng);
            const Result opponent=fire(reference,m,p,mode,right,headShare);
            for(size_t j=0;j<guns.size();++j)stats[j].record(fire(guns[j],m,p,mode,left,headShare),opponent);
        }
        for(size_t j=0;j<guns.size();++j){
            const auto& g=guns[j]; auto& s=stats[j];
            assert(s.wins+s.losses+s.ties==n);
            std::cout<<g.name<<','<<m<<','<<p.name<<','<<names[mode]<<','<<n<<','<<s.first<<','<<s.kills.size()
                     <<','<<s.median()<<','<<s.wins<<','<<s.losses<<','<<s.ties<<','<<g.hits(m,false,false)<<','<<g.hits(m,false,true)
                     <<','<<g.hits(m,true,false)<<','<<g.hits(m,true,true)<<','<<std::round(1000*g.interval()*(g.hits(m,false,true)-1))
                     <<','<<steady(g,true)<<','<<steady(g,false)<<','<<reference.name<<','<<(mode==Body?0.:headShare)<<','<<argv[2]<<'\n';
        }
    }
}
