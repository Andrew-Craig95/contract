#include "../Source/ContractLab/Operator/OperatorRules.h"
#include <cassert>
#include <iostream>
#include <initializer_list>

#include "../Source/ContractLab/Operator/OperatorFalseFlag.h"

#include "../Source/ContractLab/Operator/OperatorDoubleCross.h"

#include "../Source/ContractLab/Operator/OperatorShopRules.h"

static void CheckShop(){
    namespace S=OperatorShopRules;
    using A=S::Action;
    // 10, 30 and 50 m samples from the weapon curves. No mixed hit zones.
    assert(S::HitsToKill(37.f*3.7f,.79f,true,true)==1);
    assert(S::HitsToKill(37.f*(1.f-.2f/6)*3.7f,.79f,true,true)==1);
    assert(S::HitsToKill(37.f*.9f*3.7f,.79f,true,true)==2);
    assert(S::HitsToKill(33.f*3.3f,.75f,true,false)==1);
    assert(S::HitsToKill(33.f*.9f*3.3f,.75f,true,false)==2);
    assert(S::HitsToKill(33.f,.75f,false,true)==5);
    assert(S::HitsToKill(60.f,.86f,false,true)==2);
    assert(S::HitsToKill(60.f*(1.f-.15f*25/65),.86f,false,true)==3);
    assert(S::HitsToKill(50.f,0.f,false,true)==6);  // vest gone after four
    assert(S::HitsToKill(50.f,0.f,true,true)==0);   // helmet never wears down from head hits
    assert(S::HitsToKill(0.f,1.f,true,false)==0);
    const auto upgrade=S::Gun(2900,2700,false,false);
    assert(upgrade.What==A::Swap && upgrade.Cost==200 && upgrade.Fits(200) && !upgrade.Fits(199));
    assert(S::Gun(2700,2900,false,false).Cost==-200);
    assert(S::Gun(2700,2700,false,false).Fits(0));
    assert(S::Gun(2900,0,false,false).What==A::Buy);
    assert(!S::Gun(2900,0,false,false).Fits(200));
    assert(!S::Gun(2900,0,true,false).Available());  // pool or carried over
    assert(!S::Gun(2900,2700,false,true).Available());
    assert(S::Gun(2900,2700,true,true).Cost==-2700);  // original receipt, even under embargo
    assert(!S::Gun(0,2700,false,false).Available());
    assert(S::Stack(200,1,0,2).Cost==200);
    assert(S::Stack(200,2,1,2).Cost==-200);
    assert(S::Stack(200,2,2,2).Cost==-400);
    assert(S::Stack(400,1,1,1).Cost==-400 && !S::Stack(400,1,0,1).Available());
    for(int price:{200,300,1750,2700,2900,5000})for(int paid:{0,300,2700,5000}){
        const auto offer=S::Gun(price,paid,false,false);
        for(int cash=0;cash<=6000;cash+=25){
            assert(offer.Fits(cash)==(cash+paid>=price));
            if(!offer.Fits(cash))continue;
            const S::Budget initial{cash,10000,4000};
            auto after=initial.Purchase(offer.Cost);
            assert(after.Wallet>=0 && after.Bank-initial.Bank==after.Wallet-cash);
            auto returned=after.Purchase(S::Gun(price,price,true,false).Cost);
            assert(returned.Bank==10000+paid && returned.Wallet==cash+paid && returned.DebtOnLoss==4000);
        }
    }
    for(int seats=1;seats<=5;++seats){
        int total=0;
        for(int seat=0;seat<seats;++seat){
            const S::Budget b{3000,15000,0};
            const auto now=b.Perk(2501,6252,seats,seat,false);
            total+=b.Wallet-now.Wallet;
            assert(now.Bank==12499 && now.Next(0,seats,false,false)==21499/seats);
            const auto later=b.Perk(2501,6252,seats,seat,true);
            assert(later.Wallet==3000 && later.Bank==15000);
            assert(later.Next(0,seats,false,false)==17748/seats);
            const auto gift=later.Transfer(300);
            assert(gift.Wallet==2700 && gift.Bank==15000 && gift.DebtOnLoss==6252);
            assert(gift.Next(2,seats,true,false)==4000/seats);
            assert(gift.Purchase(2700).Next(0,seats,false,true)==20000/seats);
        }
        assert(total==2501);
    }
    const S::Budget capped{8000,40000,7500};
    assert(capped.Purchase(5000).Next(0,5,false,false)==6500);
    assert(capped.Purchase(5000).Next(1,5,false,false)==6500);
}

static void CheckDoubleCross(){
    namespace DC=OperatorDoubleCross;
    for(int site:{-1,0,1,2}){
        assert(DC::Relay(false,site)==-1);
        assert(DC::Relay(true,site)==((site==0||site==1)?1-site:-1));
    }
    for(double radius:{250.,330.,400.}){
        assert(DC::InRing(radius-.01,79.99,radius));
        assert(!DC::InRing(radius,0,radius));
        assert(!DC::InRing(0,-80,radius)&&!DC::InRing(0,80,radius));
    }
    for(double perk:{0.,5.}){
        const double fuse=100+DC::Fuse-perk;
        const double last=fuse-DC::Shutdown;
        for(int ms=-100;ms<=100;++ms){
            const double start=last+ms*.001;
            assert(DC::CanStart(start,fuse)==(ms<0));
            assert(OperatorRules::BeforeFuse(start+DC::Shutdown,fuse)==(ms<0));
            assert(DC::Earliest(0,start,fuse)==(ms<0?start+DC::Shutdown:0));
        }
        // Concurrent defenders, iteration order, release, no shared progress.
        const double a=DC::Earliest(0,101,fuse),b=DC::Earliest(0,105,fuse);
        assert(a==116&&b==120);
        assert(DC::Earliest(a,105,fuse)==a&&DC::Earliest(b,101,fuse)==a);
        assert(DC::Earliest(0,105,fuse)==b&&DC::Earliest(a,last,fuse)==a);
    }
    std::cout<<"DOUBLE CROSS: sites, height, overlap and 402 fuse boundaries passed\n";
}

static void CheckFalseFlag(){
    using namespace OperatorFalseFlag;
    for(int live:{0,1})for(double fuse:{40.,45.})for(double duration:{5.,10.}){
        const int fake=1-live;
        Round r;
        assert(!r.CanPlant(false,-1)&&!r.CanPlant(true,2));
        assert(!r.KeepsRound(false)&&r.KeepsRound(true));
        assert(r.Plant(true,fake,10,fuse));
        assert(!r.KeepsRound(false)&&r.Fuse()==0);
        assert(!r.CanPlant(true,live)&&!r.CanPlant(false,fake));
        assert(r.Due(10+fuse)==Effect::ClearDecoy);
        assert(r.Due(10+fuse-.001)==Effect::None);
        assert(FirstAlarm(r.Until[0],r.Until[1])==fake);
        assert(r.Plant(false,live,15,fuse));
        assert(r.KeepsRound(false)&&r.Fuse()==15+fuse);
        assert(r.Complete(true,20,duration)==22);
        assert(r.Complete(false,20,duration)==20+duration);
        assert(r.InspectSite(fake,22)==Effect::ClearDecoy);
        assert(r.InspectSite(fake,10+fuse)==Effect::None);
        assert(r.Due(10+fuse)==Effect::ClearDecoy);
        r.ClearDecoy();
        assert(r.Until[fake]==0&&r.Fuse()==15+fuse&&!r.CanPlant(true,fake));
        assert(r.InspectSite(fake,23)==Effect::None);
        assert(FirstAlarm(r.Until[0],r.Until[1])==live);
        assert(r.InspectSite(live,15+fuse-.001)==Effect::Defused);
        assert(r.InspectSite(live,15+fuse)==Effect::Explode);
        assert(r.Due(15+fuse+.01)==Effect::Explode);
        assert(OperatorRules::PaidSite(true,-1,r.Real)==live);
        assert(OperatorRules::PaidSite(false,-1,r.Real)==-1);

        // Same public timelines when the roles are reversed.
        Round a,b;
        assert(a.Plant(true,fake,5,fuse)&&a.Plant(false,live,10,fuse));
        assert(b.Plant(false,fake,5,fuse)&&b.Plant(true,live,10,fuse));
        for(int i:{0,1})assert(a.Until[i]==b.Until[i]);
        assert(FirstAlarm(a.Until[0],a.Until[1])==FirstAlarm(b.Until[0],b.Until[1]));
        assert(b.Due(5+fuse)==Effect::Explode);
        assert(b.InspectSite(live,5+fuse)==Effect::Explode);
        Round equal;
        assert(equal.Plant(false,live,10,fuse)&&equal.Plant(true,fake,10,fuse));
        assert(equal.Due(10+fuse)==Effect::Explode);
        assert(FirstAlarm(equal.Until[0],equal.Until[1])==0);
        Round cleared;
        assert(cleared.Plant(true,fake,5,fuse));
        cleared.ClearDecoy();
        assert(FirstAlarm(cleared.Until[0],cleared.Until[1])==-1);
        assert(cleared.CanPlant(false,fake)&&!cleared.CanPlant(true,fake));
        assert(cleared.Plant(false,fake,10,fuse));
        cleared={};
        assert(cleared.CanPlant(true,fake)&&cleared.Fuse()==0);
    }
    std::cout<<"FALSE FLAG: 8 site, kit and fuse combinations passed\n";
}

int main(){
    static_assert(OperatorRules::SecuredPlant(99.999,100,false,false));
    static_assert(!OperatorRules::SecuredPlant(100,100,false,false));
    static_assert(!OperatorRules::SecuredPlant(100.01,100,false,false));
    static_assert(!OperatorRules::SecuredPlant(10,0,false,false)); // decoy only
    static_assert(!OperatorRules::SecuredPlant(10,100,true,false));
    static_assert(!OperatorRules::SecuredPlant(10,100,false,true)); // Clean Up won first
    CheckShop();
    // Opening route selection must ignore the previous round and briefing.
    for(float go:{6.f,24.f,48.f,62.f}){
        assert(!OperatorRules::MayPush(false,115.f,go,false));
        assert(!OperatorRules::MayPush(false,115.f,go,true));
        assert(!OperatorRules::MayPush(true,go-.01f,go,false));
        assert(OperatorRules::MayPush(true,go,go,false));
        assert(!OperatorRules::MayPush(true,go+5.99f,go,true));
        assert(OperatorRules::MayPush(true,go+6.f,go,true));
    }
    for(int site:{0,1}){
        int openings[3]={};
        for(int formation=0;formation<4;++formation)for(int seat=0;seat<5;++seat){
            ++openings[OperatorRules::AttackLane(formation,seat,site,false)];
            assert(OperatorRules::AttackLane(formation,seat,site,true)==2*(1-site));
        }
        assert(openings[site*2]==11&&openings[1]==8&&openings[(1-site)*2]==1);
    }
    std::cout<<"OPERATOR: opening clock, VIP delay and both attack lanes passed\n";
    for(float planned:{6.f,11.f,12.f,24.f,34.f,48.f,62.f}){
        assert(OperatorRules::PushTime(planned,false)==planned);
        const float quick=OperatorRules::PushTime(planned,true);
        assert(planned<=12.f ? quick==planned : (quick-12.f)*2.f==planned-12.f);
    }
    for(int a=0;a<=3;++a)for(int m=0;m<=3-a;++m)for(int b=0;b<=3-a-m;++b){
        const int helpers[]={a,m,b};
        for(int lane=0;lane<3;++lane){
            const int chosen=OperatorRules::SupportedLane(lane,helpers);
            for(int count:helpers)assert(helpers[chosen]>=count);
            if(helpers[chosen]==helpers[lane])assert(chosen==lane);
        }
    }
    // Four formations times twenty ordered pairs of carriers per target.
    for(int site:{0,1}){
        int alone=0,splitAlone=0,changed=0;
        for(int form=0;form<4;++form)for(int real=0;real<5;++real)for(int fake=0;fake<5;++fake){
            if(real==fake)continue;
            int helpers[3]={};
            for(int seat=0;seat<5;++seat)if(seat!=real&&seat!=fake)
                ++helpers[OperatorRules::AttackLane(form,seat,site,false)];
            const int normal=OperatorRules::AttackLane(form,fake,site,false);
            const int group=OperatorRules::SupportedLane(normal,helpers);
            alone+=helpers[normal]==0;
            splitAlone+=helpers[OperatorRules::AttackLane(form,fake,site,true)]==0;
            changed+=normal!=group;
            assert(helpers[group]>0);
        }
        assert(alone==16&&splitAlone==68&&changed==44);
    }
    CheckDoubleCross();
    CheckFalseFlag();
    {   // Shots are matched to the server's own record of a move, also when the stamps start over.
        using namespace OperatorRules;const float P=240;
        assert(StampGap(1.f,239.f,P)==2.f&&StampGap(239.f,1.f,P)==-2.f&&StampGap(5,3,P)==2);
        assert(!StampMissing(10,10,0,P)&&!StampMissing(9.9f,10,0,P)&&StampMissing(10.01f,10,0,P));
        assert(!StampMissing(10.01f,10,StampWait,P));          // It never waits for long.
        auto Near=[](float A,float B){return A-B<.001f&&B-A<.001f;};
        assert(StampWithin(9.8f,10,-1,P)==9.8f&&StampWithin(239.99f,.02f,239.9f,P)==239.99f);   // Lost and sent again.
        assert(Near(StampWithin(9.5f,10,-1,P),9.75f));         // Too old to claim: as old as allowed, not the newest.
        assert(Near(StampWithin(239.5f,.05f,-1,P),239.8f));
        assert(StampWithin(9.95f,10,9.97f,P)==9.97f);          // Not before the last shot.
        assert(StampWithin(9.5f,10,9.9f,P)==9.9f);
        assert(StampWithin(10.1f,10,9.9f,P)==10);              // Not ahead of the moves that came.
        // Two shots that were both held up keep the pause between them.
        const float A=StampWithin(9.8f,10,9.7f,P),B=StampWithin(9.9f,10,A,P);assert(Near(StampGap(B,A,P),.1f));
        assert(StampsCompare(2,P)&&!StampsCompare(130,P)&&!StampsCompare(239,P));   // Half a period looks like going back, a whole one like no time.
    }
    {
        using namespace OperatorRules;
        struct Move {float Stamp;};
        const Move Sparse[]={{9.748f},{9.764f},{10.f}};
        for(float Shot : {9.5f,9.751f,9.764f}){
            const float Allowed=StampWithin(Shot,10.f,-1.f,240.f);
            assert(NearestShotMove(Sparse,3,Allowed,-1.f,240.f)==&Sparse[1]);
        }
        assert(NearestShotMove(Sparse,3,9.765f,9.765f,240.f)==&Sparse[2]);
        assert(NearestShotMove(Sparse,3,9.764f,9.764f,240.f)==&Sparse[1]);
        assert(!NearestShotMove(Sparse,0,10.f,-1.f,240.f));
        assert(!NearestShotMove(Sparse,3,10.f,10.1f,240.f));
        const Move Edge[]={{9.75f},{9.875f},{10.f}};
        assert(NearestShotMove(Edge,3,9.75f,-1.f,240.f)==&Edge[0]);
        assert(NearestShotMove(Edge,3,9.8125f,-1.f,240.f)==&Edge[1]);
        for(float P : {20.f,240.f}){
            const Move Wrapped[]={{P-.203f},{P-.187f},{.05f}};
            const float Use=StampWithin(P-.5f,.05f,-1.f,P);
            assert(NearestShotMove(Wrapped,3,Use,-1.f,P)==&Wrapped[1]);
            assert(NearestShotMove(Wrapped,3,Use,.01f,P)==&Wrapped[2]);
        }
    }
    using namespace OperatorRules;
    for(int size=1;size<=5;size++){
        int teams[2]={};
        for(int seat=0;seat<2*size;seat++){
            int side=AssignTeam(teams[0],teams[1],size);
            assert(side==seat%2);
            ++teams[side];assert(teams[side]<=size);
        }
        assert(AssignTeam(teams[0],teams[1],size)==-1);
        assert(AssignTeam(size,size-1,size)==1);
    }
    assert(CanWatch(-1,-1,0)&&CanWatch(-1,-1,1));
    assert(!CanWatch(-2,-1,0)&&!CanWatch(-2,-1,1));
    assert(CanWatch(-2,1,1)&&!CanWatch(-2,1,0));
    assert(CanWatch(0,-1,0)&&!CanWatch(0,-1,1));
    for(int seats=1;seats<=5;++seats){
        int charged=0;
        for(int i=0;i<seats;++i)charged+=Share(3001,seats,i);
        assert(charged==3001);
    }
    assert(Share(3000,5,4)==600);
    assert(AfterLoss(0,0,7500,5,false,false)==300);
    assert(AfterLoss(0,0,7500,2,false,false)==750);
    assert(AfterLoss(39000,2,7500,5,false,false)==6500);
    assert(AfterLoss(8000,2,0,2,true,false)==2000);
    assert(AfterLoss(0,0,0,5,false,true)==4000);
    assert(LastRoundOnLoss(11,4,6,12,7)&&!LastRoundOnLoss(12,6,5,12,7));
    assert(!LastRoundOnLoss(13,6,6,12,7)&&LastRoundOnLoss(14,6,7,12,7));
    assert(!LastRoundOnLoss(14,7,6,12,7)&&LastRoundOnLoss(18,9,8,12,7));
    assert(CanThrow(1,1,true,1)&&!CanThrow(-1,1,true,1)&&!CanThrow(1,0,true,1));
    assert(!CanThrow(4,4,true,1)&&!CanThrow(1,1,false,1)&&!CanThrow(1,1,true,0));
    assert(NextShotId(65535,0)&&NextShotId(0,1)&&!NextShotId(3,3)&&!NextShotId(3,5));
    const auto full=SmokeAt(1,300,16),early=SmokeAt(.45f,300,16),late=SmokeAt(17,300,16);
    assert(SmokeAt(0,300,16).Core()==0&&SmokeAt(17.5f,300,16).Core()==0);
    assert(early.Radius==225&&early.Height<full.Height&&early.Core()<full.Core());
    assert(full.Radius==300&&full.Height==95&&late.Core()>0&&late.Core()<full.Core());
    for(double duration : {5.,10.}){
        for(double shift : {0.001,0.05,0.1}){
            const double start = 100.-duration;
            assert(BeforeFuse(start-shift+duration,100.));
            assert(!BeforeFuse(start+shift+duration,100.));
        }
        assert(!BeforeFuse(100.,100.));
    }
    assert(!BeforeFuse(95.03+5.,100.));
    assert(BeforeFuse(110.,0.));
    for(int team:{0,1})for(int way=0;way<=5;++way)for(int site:{-1,0,1}){
        int mark=RoundMark(team,way,site);
        assert((mark&1)==team&&((mark>>1)&7)==way&&(mark>>4)-1==site);
    }
    for(int cut : {0,1}){
        assert(PaidSite(true,cut,1-cut)==cut);
        assert(PaidSite(true,-1,1-cut)==1-cut);
        assert(PaidSite(false,cut,1-cut)==-1);
    }
    assert(PaidSite(true,-1,-1)==-1);
    assert(InWindow(20.,20.,30.)&&InWindow(30.,20.,30.));
    assert(!InWindow(19.99,20.,30.)&&!InWindow(30.01,20.,30.));
    assert(!InWindow(20.01,0.,20.));
    assert(OpposingKill(1,0)&&OpposingKill(0,1));
    assert(!OpposingKill(-1,0)&&!OpposingKill(1,1));
    std::cout<<"OPERATOR: deadlines, opposing kills and payout site passed\n";
}
