// Contract 5v5 economy experiments, C++17. No Unreal build or game configuration changes.
// See ECONOMY.md for assumptions. Money is in dollars. Every alternative reuses
// the same random draws for the same match, round, team and player.
#include "../Source/ContractLab/Operator/OperatorRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
using std::cout;

namespace lab {
enum Policy { Force, Light, Reserve, Eco, Hoard };
const char* names[]={"force","light","reserve","eco","hoard"};
struct Rules {
    double gear=1.55, skill=0, attackBias=0, objectives=.50, hard=.30;
    double mid=1.;
    double winnerLives=.48, loserLives=.10, clause=.30, optional=0, credit=0;
    int plain=15000, cap=40000, ceiling=32000, firstLoss=9000, pressure=0;
    int secondExtra=0, smg=1050, debt=7500;
    bool pool=false, decay=false, m4=false;
};
struct Dice {
    double win, objective, hard, job, setup;
    struct Side {
        double clause, bonus, optional, credit;
        double survive[5], wear[5];
    } side[2];
};
using Tape=std::array<Dice,18>;
Tape draw(std::mt19937& rng){
    auto u=[&](){return rng()/4294967296.;};
    Tape d{};
    for(auto& r:d){
        r.win=u();r.objective=u();r.hard=u();r.job=u();r.setup=u();
        for(auto& s:r.side){
            s.clause=u();s.bonus=u();s.optional=u();s.credit=u();
            for(int i=0;i<5;i++){s.survive[i]=u();s.wear[i]=u();}
        }
    }
    return d;
}
struct Gear {
    int gun=0; // starter, P250, MAC10, G36C, premium rifle
    int plate=0; // none, vest, vest and helmet
    double power(double mid) const {
        constexpr double gunValue[]={0,.10,.40,.61,.77};
        return gunValue[gun]*(gun==2||gun==3?mid:1.)+(plate==2?.19:plate?.14:0);
    }
    bool full() const {return gun==4 && plate==2;}
};
struct Team {
    int bank=4000, streak=0;
    Gear bag[5]{};
    bool rested=false;
};
struct State {Team team[2];int score[2]={};};
struct Buy {
    double power=0;
    int full=0, spent=0;
    bool credit=false, rest=false;
};
int loss(const Rules& r,int streak){return std::min(13000,r.firstLoss+2000*streak+(streak==1?r.secondExtra:0));}
bool over(int round,const State& s){
    if(round<=12)return s.score[0]>=7||s.score[1]>=7;
    return round%2==0&&(s.score[0]!=s.score[1]||round==18);
}
double result(const State& s){return s.score[0]==s.score[1]?.5:s.score[0]>s.score[1]?1.:0.;}
int attacker(int round){return round<=6?0:round<=12?1:(round-1)%2;}
int cost(Gear have,Gear want,int rifle,int smg=1050){
    const int price[]={0,300,smg,2000,rifle};
    const int armour[]={0,700,1000};
    return (want.gun>have.gun?price[want.gun]:0)+std::max(0,armour[want.plate]-armour[have.plate]);
}
// Best modelled loadout within a seat's budget. Consumables expire every round.
// Baseline allows a smoke after a full loadout, or when it fits an eco budget.
double equip(Gear& g,int cash,int rifle,int& spent,bool utility,double mid,int smg){
    Gear pick=g;
    int paid=0;
    if(cash>=cost(g,{4,2},rifle)){
        paid=cost(g,{4,2},rifle);pick={4,2};
    }else{
        for(int gun=g.gun;gun<=4;++gun)for(int plate=g.plate;plate<=2;++plate){
            const Gear option{gun,plate};
            const int price=cost(g,option,rifle,smg);
            if(price<=cash&&option.power(mid)>pick.power(mid)){pick=option;paid=price;}
        }
    }
    g=pick;
    const bool smoke=utility&&cash-paid>=300;
    spent+=paid+(smoke?300:0);
    return g.power(mid)+(smoke?.04:0);
}
Buy shop(Team& t,const Rules& r,Policy p,int round,bool last,bool attack,const Dice::Side& d){
    Buy b;
    const int rifle=r.m4&&!attack?2900:2700;
    // Optional spending represents a $3k team service. No assumed combat bonus.
    if(t.bank>=13000&&d.optional<r.optional)t.bank-=3000;
    b.credit=round!=6&&round<12&&t.bank>-10000&&d.credit<r.credit;
    const int wallet=std::max(0,t.bank)/5;
    int need=0,high=0;
    for(auto g:t.bag){int n=cost(g,{4,2},rifle);need+=n;high=std::max(high,n);}
    const bool can=r.pool?need<=t.bank:high<=wallet;
    const bool opener=round==1||round==7;
    const bool protect=!last&&!opener&&p!=Force&&
        (p==Hoard?wallet<rifle+1600:!can&&(p!=Reserve||(!t.rested&&wallet<3000)));
    int budget=wallet;
    if(protect){
        // Protect a complete rifle rebuy after a wipe, even with no clause.
        int income=loss(r,t.streak)-(b.credit?r.debt:0);
        int spare=std::max(0,t.bank+income-5*(rifle+1000))/5;
        if(p==Light)budget=std::min(wallet,1000);
        else if(p==Reserve)budget=std::min(wallet,spare);
        else budget=0;
    }
    b.rest=protect&&budget<wallet;
    t.rested=b.rest;
    // Coordinated stress case shares exactly when the team can cover all five.
    const bool pooled=r.pool&&can&&!protect;
    for(auto& g:t.bag){
        const int allowance=pooled?cost(g,{4,2},rifle)+(t.bank-need)/5:budget;
        b.power+=equip(g,allowance,rifle,b.spent,!opener,r.mid,r.smg);
        b.full+=g.full();
    }
    b.power/=5;
    if(b.spent>std::max(0,t.bank))throw std::logic_error("overspent");
    t.bank-=b.spent;
    return b;
}
// Marginal payout distributions for the 22 normal attack jobs and 24 setups.
int reward(bool attack,const Dice& d,const Rules& r){
    if(!attack)return d.setup<17./24?16500:d.setup<19./24?19000:21500;
    if(d.objective>=r.objectives)return r.plain;
    constexpr int hard[]={25,25,25,26,27,27,27,27,27,27,28,28,28,28,29,29,29,30,30,31,31,32};
    const int i=int(d.job*22);
    return std::min(r.ceiling,d.hard<r.hard?hard[i]*1000:i<4?17000:i<20?18000:19000);
}
void settle(Team& t,const Rules& r,bool won,int payout,int bonus,bool borrowed,int foesAlive){
    int pay=won?payout:loss(r,t.streak)+(foesAlive<=1?r.pressure:0);
    t.streak=won?(r.decay?std::max(0,t.streak-1):0):std::min(3,t.streak+1);
    t.bank=std::min(r.cap,t.bank+bonus+pay)-(borrowed?(won?4500:r.debt):0);
}
struct Ratio {
    double hits=0,n=0;
    void add(double value){hits+=value;++n;}
    double pct()const{return n?100*hits/n:0;}
};
struct Stats {
    Ratio points, sweep, recover, follow, pistol, premium, rest, consecutive, cap, close, attack, repeat;
};
struct Trace {double next=0,ready=0,second=0,spending=0;};
double play(const Rules& r,const Tape& tape,State s={},int start=1,Policy p=Reserve,
            Policy enemy=Reserve,Stats* stats=nullptr,Trace* trace=nullptr,bool firstOnly=false){
    int prev=-1,pistol=-1,leader=-1;
    for(int round=start;round<=18;round++){
        if(round==7)s.team[0]=s.team[1]=Team{};
        if(round>12)for(auto& t:s.team)t.bank=std::max(20000,t.bank);
        const int atk=attacker(round);
        const auto& d=tape[round-1];
        Buy b[2];
        const bool regular=round<=12&&round!=1&&round!=7;
        for(int i=0;i<2;i++){
            Team& t=s.team[i];
            const bool last=round==6||OperatorRules::LastRoundOnLoss(round,s.score[i],s.score[1-i],12,7);
            const bool prior=t.rested;
            if(stats&&regular)stats->cap.add(t.bank>=r.cap);
            b[i]=shop(t,r,i?enemy:(firstOnly&&round!=start?Reserve:p),round,last,i==atk,d.side[i]);
            if(stats&&regular){
                stats->premium.add(b[i].full==5);
                stats->rest.add(b[i].rest);
                if(prior)stats->consecutive.add(b[i].rest);
            }
        }
        const double diff=b[0].power-b[1].power;
        const double odds=r.gear*diff+r.skill+(atk?-1:1)*r.attackBias;
        const int winner=d.win<1/(1+std::exp(-odds))?0:1;
        ++s.score[winner];
        int alive[2]={};
        for(int i=0;i<2;i++){
            const bool won=i==winner;
            const double prob=!won?r.loserLives:r.winnerLives==0?0.:
                std::clamp(r.winnerLives+.10*(i?-diff:diff),.0,1.);
            for(int j=0;j<5;j++){
                auto& g=s.team[i].bag[j];
                if(d.side[i].survive[j]>=prob)g={};
                else{
                    ++alive[i];
                    if(d.side[i].wear[j]<.30)g.plate=0;
                }
            }
        }
        for(int i=0;i<2;i++){
            const auto& side=d.side[i];
            int bonus=side.clause<r.clause?(side.bonus<.50?2000:4000):0;
            settle(s.team[i],r,i==winner,reward(i==atk,d,r),bonus,b[i].credit,alive[1-i]);
        }
        if(trace){
            if(round==start){trace->next=winner==0;trace->spending=b[0].spent;}
            if(round==start+1){trace->ready=b[0].full==5;trace->second=winner==0;}
        }
        if(stats){
            stats->attack.add(winner==atk);
            if(regular)stats->follow.add(winner==prev);
            if(round==2||round==8)stats->repeat.add(winner==prev);
            if(round==1)pistol=winner;
            if(round==3&&s.score[winner]==3)leader=winner;
            prev=winner;
        }
        if(over(round,s))break;
    }
    const double points=result(s);
    if(stats){
        stats->points.add(points);
        stats->sweep.add(std::min(s.score[0],s.score[1])<=2);
        stats->close.add(std::min(s.score[0],s.score[1])>=5);
        stats->pistol.add(pistol?1-points:points);
        if(leader>=0)stats->recover.add(leader?points:1-points);
    }
    return points;
}
struct Pair {
    double sum=0,squares=0,n=0;
    void add(double x){sum+=x;squares+=x*x;++n;}
    double delta()const{return 100*sum/n;}
    double margin()const{return 196*std::sqrt(std::max(0.,squares-sum*sum/n)/(n*(n-1)));}
};
struct Opening {Ratio immediate,ready,next,points;Pair paired;};
struct Retake {
    int round,people,opponents,cash,streak;
    double safety;
    Ratio save{},fail{},win{};
    Pair diff{};
    // A conditional decision, after both teams have spent. The three paths
    // replay identical future randomness and use the same spending policy.
    void run(const Rules& r,const Tape& tape){
        const auto& d=tape[round-1];
        double ev[3]={};
        for(int path=0;path<3;++path){
            bool success=path==2;
            State s;
            s.score[0]=round/2;s.score[1]=round-1-s.score[0];
            if(round==12){s.score[0]=6;s.score[1]=5;}
            int def=1-attacker(round),atk=1-def;
            ++s.score[success?def:atk];
            int saved=0,remaining=opponents;
            for(int j=0;j<people;j++){
                if(path==0&&d.side[def].survive[j]<safety)++saved;
                if(path==1&&d.side[atk].survive[j]<.5&&remaining>1)--remaining;
            }
            if(success){saved=1;remaining=0;}
            for(int i=0;i<2;++i){
                auto& t=s.team[i];t.bank=cash;
                t.streak=i==def?streak:0;
                int n=i==def?saved:remaining;
                for(int j=0;j<n;j++)t.bag[j]={4,2};
                settle(t,r,i==(success?def:atk),i==def?16500:17000,0,false,i==def?remaining:saved);
            }
            double v=over(round,s)?result(s):play(r,tape,s,round+1);
            ev[path]=def?1-v:v;
        }
        save.add(ev[0]);fail.add(ev[1]);win.add(ev[2]);
        diff.add(ev[0]-ev[1]);
    }
    void print(const char* label) const {
        double range=win.pct()-fail.pct();
        if(range<=0)throw std::logic_error("no win premium");
        cout<<label<<" "<<round<<" "<<people<<"v"<<opponents<<" "<<cash<<" "<<streak<<" "<<safety
            <<" "<<save.pct()<<" "<<fail.pct()<<" "<<win.pct()<<" "<<100*diff.delta()/range
            <<" "<<diff.margin()<<"\n";
    }
};
void checks(){
    Rules r;
    for(int n=0;n<=4;n++)for(int bank:{0,500,4000,15000,37000,40000})for(bool credit:{true,false}){
        Team t;t.bank=bank;t.streak=n;
        settle(t,r,false,0,0,credit,3);
        if(t.bank/5!=OperatorRules::AfterLoss(bank,n,credit?7500:0,5,false,false))
            throw std::logic_error("loss mismatch");
    }
    Team t;t.bank=9500;t.streak=1;
    auto b=shop(t,r,Reserve,2,false,true,Dice::Side{});
    if(b.spent!=1500||!b.rest)throw std::logic_error("reserve");
    settle(t,r,false,0,0,false,3);
    if(t.bank!=19000||shop(t,r,Reserve,3,false,true,Dice::Side{}).full!=5)
        throw std::logic_error("rebuy");
    t=Team{};t.bank=9500;
    if(shop(t,r,Force,2,false,true,Dice::Side{}).spent!=8750)throw std::logic_error("force");
    Rules alt;alt.secondExtra=1000;
    if(loss(alt,0)!=9000||loss(alt,1)!=12000||loss(alt,2)!=13000)throw std::logic_error("loss schedule");
    t=Team{};t.bank=9000;t.streak=1;
    if(shop(t,alt,Reserve,2,false,true,Dice::Side{}).spent>2500)throw std::logic_error("protected buy");
    settle(t,alt,false,0,0,false,5);
    if(t.bank<18500)throw std::logic_error("lost reserve");
    t=Team{};t.bank=14800;t.bag[0]={4,2};r.pool=true;
    if(shop(t,r,Reserve,3,false,true,Dice::Side{}).full!=5||t.bank!=0)throw std::logic_error("pool");
    State s;s.score[0]=6;s.score[1]=6;
    if(over(12,s)||over(13,s)||over(16,s)||!over(18,s))throw std::logic_error("overtime");
    s.score[0]=7;
    if(!over(12,s)||over(13,s)||!over(14,s))throw std::logic_error("match point");
    // Gear must have zero causal impact when the multiplier is zero.
    r.gear=0;std::mt19937 generator(7);
    for(int i=0;i<100;i++){
        auto d=draw(generator);
        if(play(r,d,{},1,Force)!=play(r,d,{},1,Hoard))throw std::logic_error("draw mismatch");
    }
}
void experiment(const char* label,Rules r,int count,unsigned seed,bool detail){
    std::mt19937 gen(seed);
    Stats st;
    Ratio policy[5];Pair paired[5],vsForce[5];Stats bothForce;
    Opening opening[5];
    Retake trials[]={{3,1,3,500,0,.85},{3,2,4,500,0,.85},{3,3,3,500,0,.85},
        {3,2,4,500,1,.85},{3,2,4,500,0,.5},{3,2,4,12000,0,.85},
        {5,2,4,500,0,.85},{6,2,4,500,0,.85},{12,2,4,500,0,.85}};
    for(int n=0;n<count;n++){
        const auto tape=draw(gen);
        double base=play(r,tape,{},1,Reserve,Reserve,&st);
        if(!detail)continue;
        // Vary the side receiving the experimental strategy while keeping
        // the opponent, first-round loss and subsequent dice fixed.
        const double both=play(r,tape,{},1,Force,Force,&bothForce);
        double ref=0;
        for(Policy p:{Reserve,Force,Light,Eco,Hoard}){
            double score=p==Reserve?base:play(r,tape,{},1,p);
            if(n%2)score=1-play(r,tape,{},1,Reserve,p);
            policy[p].add(score);
            double vs=n%2?1-play(r,tape,{},1,Force,p):play(r,tape,{},1,p,Force);
            vsForce[p].add(vs-(n%2?1-both:both));
            paired[p].add(score-(n%2?1-base:base));
            State s;
            s.score[1]=1;
            s.team[0].bank=500+loss(r,0);s.team[0].streak=1;
            s.team[1].bank=17000;
            for(int i=0;i<3;i++)s.team[1].bag[i]={0,1};
            Trace tr;
            double value=play(r,tape,s,2,p,Reserve,nullptr,&tr,true);
            if(p==Reserve)ref=value;
            auto& a=opening[p];
            a.points.add(value);a.immediate.add(tr.next);a.ready.add(tr.ready);
            a.next.add(tr.second);a.paired.add(value-ref);
        }
        for(auto& trial:trials)trial.run(r,tape);
    }
    cout<<"match "<<label;
    for(auto z:{st.points,st.attack,st.pistol,st.repeat,st.follow,st.premium,st.rest,st.consecutive,st.cap,st.sweep,st.close,st.recover})cout<<" "<<z.pct();
    cout<<" "<<int(st.recover.n)<<"\n";
    if(detail){
        cout<<"forceMirror "<<label;
        for(auto z:{bothForce.pistol,bothForce.repeat,bothForce.follow,bothForce.premium,bothForce.sweep,bothForce.close,bothForce.recover})cout<<" "<<z.pct();
        cout<<"\n";
        for(Policy p:{Force,Light,Reserve,Eco,Hoard}){
            cout<<"strategy "<<label<<" "<<names[p]<<" "<<policy[p].pct()<<" "<<paired[p].delta()<<" "<<paired[p].margin()<<" "<<vsForce[p].delta()<<" "<<vsForce[p].margin()<<"\n";
            auto& a=opening[p];
            cout<<"round2 "<<label<<" "<<names[p]<<" "<<a.immediate.pct()<<" "<<a.ready.pct()<<" "<<a.next.pct()
                <<" "<<a.points.pct()<<" "<<a.paired.delta()<<" "<<a.paired.margin()<<"\n";
        }
        for(auto& trial:trials){cout<<"retake ";trial.print(label);}
    }
}
// Search the parts of the post-plant bank range where two saved rifles
// are enough to convert a partial buy to a team buy. Separate from the
// baseline to keep the default run small. Defenders have lost no prior rounds
// in a row. Cash is the same on both sides, after this round's spending.
void scan(int n,unsigned seed){
    cout<<"# retake scenario round alive bank priorLosses safeChance save fail win breakEven saveMinusFail95halfwidth\n";
    for(int variant=0;variant<4;variant++){
        Rules r;
        r.pool=variant%2;
        if(variant>=2)r.gear=2.50;
        std::mt19937 gen(seed);
        std::array<Retake,23> tests{};
        for(int i=0;i<int(tests.size());i++)tests[i]={3,2,4,500*i,0,.85};
        for(int i=0;i<n;i++){
            const auto tape=draw(gen);
            for(auto& tr:tests)tr.run(r,tape);
        }
        const char* labels[]={"equal","pool","strong","strongPool"};
        for(auto& tr:tests){cout<<"retake ";tr.print(labels[variant]);}
    }
}
} // namespace lab

int main(int argc,char** argv){
    using namespace lab;
    checks();
    const int n=argc>1?std::stoi(argv[1]):50000;
    const unsigned seed=argc>2?std::stoul(argv[2]):95;
    if(n<100||n>1000000)throw std::invalid_argument("use 100 to 1000000 matches");
    cout<<std::fixed<<std::setprecision(2)<<"# games per scenario "<<n<<" seed "<<seed<<"\n"
        <<"# match scenario points0 attack pistolMatch pistolRepeat repeat allFive rest restAgain capped 7-2orWorse both5 recover03 n03\n"
        <<"# forceMirror scenario pistolMatch pistolRepeat repeat allFive 7-2orWorse both5 recover03\n"
        <<"# strategy scenario policy points delta vsReserve95halfwidth deltaVsForce vsForce95halfwidth\n"
        <<"# round2 scenario policy win2 five3 win3 points delta vsReserve95halfwidth\n"
        <<"# retake scenario round alive bank priorLosses safeChance save fail win breakEven saveMinusFail95halfwidth\n";
    if(argc>3&&std::string(argv[3])=="scan"){scan(n,seed);return 0;}
    auto run=[&](const char* label,Rules r,bool detail=false){experiment(label,r,n,seed,detail);};
    Rules r;
    if(argc>3&&std::string(argv[3])=="prices"){
        run("live",r,true);
        r.smg=1200;run("smg1200",r,true);
        r.smg=1250;run("smg1250",r,true);
        r={};r.credit=.30;r.debt=6000;run("debt6",r,true);
        r={};r.credit=.30;run("credit",r,true);
        return 0;
    }
    run("live",r,true);
    r={};r.gear=.80;run("weakGear",r,true);
    r={};r.gear=2.50;run("strongGear",r,true);
    r={};r.mid=.65;run("longLanes",r,true);
    r={};r.mid=1.20;run("shortLanes",r,true);
    r={};r.gear=0;run("neutral",r);
    r={};r.pool=true;run("sharing",r,true);
    r={};r.m4=true;run("defM4",r,true);
    r={};r.winnerLives=0;r.loserLives=0;run("wipe",r);
    r={};r.winnerLives=.65;r.loserLives=.30;run("carry",r);
    r={};r.clause=0;run("noClause",r,true);
    r={};r.clause=.75;run("manyClauses",r);
    r={};r.objectives=.85;r.hard=.70;run("richGoals",r);
    r={};r.objectives=.2;r.hard=.1;run("lowGoals",r);
    r={};r.credit=.3;run("credit",r,true);
    r={};r.optional=.6;run("services",r);
    r={};r.skill=.405465;run("skill60",r);
    r={};r.attackBias=-.619039;run("attack35",r);
    r={};r.cap=30000;run("cap30",r);
    r={};r.ceiling=24000;run("goal24",r);
    r={};r.plain=16500;run("plain165",r);
    r={};r.firstLoss=10500;run("loss105",r,true);
    r={};r.secondExtra=1000;run("second12",r,true);
    r={};r.secondExtra=1000;r.mid=.65;run("second12Long",r,true);
    r={};r.secondExtra=1000;r.mid=1.20;run("second12Short",r,true);
    r={};r.secondExtra=1000;r.skill=.405465;run("second12Skill",r);
    r={};r.firstLoss=9500;run("loss95",r,true);
    r={};r.decay=true;run("decay",r);
    r={};r.pressure=1000;run("pressure",r,true);
}
