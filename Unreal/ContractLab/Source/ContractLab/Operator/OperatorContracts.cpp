#include "OperatorContracts.h"
#include "OperatorDoubleCross.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace OperatorContracts {
using enum EOperatorWork;
namespace H=OperatorHold;
// Layout numbers, in the order of Layouts() below.
enum {Open,Tower,Catwalk,Keyhole,Bunker,Maze,Crossfire,Stage,Stacks,Trench};

const FOperatorJob& FalseFlagJob(){
    static const FOperatorJob JobData{TEXT("False Flag"),{
        {Plant,TEXT("3.5s to plant. Guard for 45s."),17000,Fuse},
        {Plant,TEXT("7s to plant. Guard for 45s."),26000,Fuse,0,false,0,7}}};
    return JobData;
}

const FOperatorJob& DoubleCrossJob(){
    static const FOperatorJob JobData{TEXT("Double Cross"),{
        {Plant,TEXT("Plant in 3.5s. Watch both sites for 32s."),17000,OperatorDoubleCross::Fuse},
        {Plant,TEXT("Plant in 7s. Watch both sites for 32s."),26000,OperatorDoubleCross::Fuse,0,false,0,7}}};
    return JobData;
}

static const TArray<FOperatorBroker>& Attack(){
    auto Take=[](const TCHAR* Brief,int32 Pay,float Lift,bool bNear,uint8 Flags=0){return FOperatorGoal{Carry,Brief,Pay,Lift,Flags,bNear};};
    auto Bomb=[](const TCHAR* Brief,int32 Pay,float Arm=3.5f){return FOperatorGoal{Plant,Brief,Pay,Fuse,0,false,0,Arm};};
    auto Stay=[](const TCHAR* Brief,int32 Pay,float For,uint8 Flags=0){return FOperatorGoal{Hold,Brief,Pay,For,Flags};};
    auto Power=[](const TCHAR* Brief,int32 Pay,float Each){return FOperatorGoal{Cut,Brief,Pay,0,0,false,0,Each,Boxes};};
    auto Kill=[](const TCHAR* Brief,int32 Pay,int32 Need){return FOperatorGoal{Hunt,Brief,Pay,0,0,false,0,0,Need};};
    // Each person has a speciality, and the two halves of a job ask for different things wherever they can.
    static const TArray<FOperatorBroker> All={
        {TEXT("Magpie"),TEXT("Thief"),{
            {TEXT("Silverware"),{Take(TEXT("Carry the trophy to mid"),18000,1.5f,true),Take(TEXT("Carry the trophy to your base"),27000,1.5f,false)}},
            {TEXT("Bolted Down"),{Take(TEXT("Spend 4 seconds lifting the trophy, then carry it to mid"),19000,4,true),Take(TEXT("Spend 5 seconds lifting the trophy, then carry it to your base"),32000,5,false)}},
            {TEXT("Smash and Grab"),{Kill(TEXT("Kill 2 opposing defenders within 7.2 m of the site centre"),18000,2),Take(TEXT("Carry the trophy to your base"),27000,1.5f,false)}},
            {TEXT("Alarm System"),{Power(TEXT("Switch off all 3 fuse boxes around the site"),18000,2.5f),Take(TEXT("Carry the trophy to your base"),27000,1.5f,false)}},
            {TEXT("Soft Shoes"),{Take(TEXT("Carry the trophy to mid"),18000,1.5f,true),Stay(TEXT("Hold the ring for 10 seconds. A shot or a running step starts it over"),27000,10,H::Quiet)}},
            {TEXT("Inside Job"),{Stay(TEXT("Keep your VIP in the ring for 6 seconds"),18000,6,H::Vip),Take(TEXT("Only your VIP can lift the trophy. Carry it to your base"),30000,2,false,H::Vip)}}},
            {TEXT("Light Fingers"),TEXT("Trophies lift twice as fast and barely slow you down"),3000},
            {TEXT("Quick feet"),TEXT("Your whole team runs a tenth faster"),TEXT("In fast, out faster. Don't scratch anything.")}},
        {TEXT("Fuse"),TEXT("Demolition"),{
            {TEXT("Short and Long"),{Bomb(TEXT("Plant the bomb and guard it for 45 seconds"),17000),Bomb(TEXT("Spend 7 seconds planting the bomb, then guard it for 45 seconds"),26000,7)}},
            {TEXT("Blown Fuse"),{Power(TEXT("Switch off all 3 fuse boxes around the site"),18000,2.5f),Bomb(TEXT("Spend 7 seconds planting the bomb, then guard it for 45 seconds"),25000,7)}},
            {TEXT("Lights Out"),{Bomb(TEXT("Plant the bomb and guard it for 45 seconds"),17000),Power(TEXT("Switch off all 3 fuse boxes around the site, 5 seconds each"),28000,5)}},
            {TEXT("Clean Up"),{Bomb(TEXT("Plant the bomb and guard it for 45 seconds"),17000),Kill(TEXT("Kill 3 opposing defenders within 7.2 m of the site centre"),25000,3)}},
            {TEXT("Grid Failure"),{Power(TEXT("Switch off all 3 fuse boxes around the site"),18000,2.5f),Power(TEXT("Switch off all 3 fuse boxes around the site, 5 seconds each"),28000,5)}}},
            {TEXT("Short Fuse"),TEXT("Plant and cut in half the time. The bomb goes off 5 seconds sooner"),3000},
            {TEXT("Fireworks"),TEXT("A frag and a fire grenade for each of you"),TEXT("Get in, light it, get out. Make some noise.")}},
        {TEXT("Madame Voss"),TEXT("Fixer"),{
            {TEXT("House Call"),{Stay(TEXT("Keep your VIP in the ring for 5 seconds"),18000,5,H::Vip),Stay(TEXT("Keep your VIP in the ring for 12 seconds"),29000,12,H::Vip)}},
            {TEXT("Discretion"),{Stay(TEXT("Keep your VIP in the ring for 6 seconds"),18000,6,H::Vip),Stay(TEXT("Keep your VIP in the ring for 7 seconds without a shot or a running step"),31000,7,H::Vip|H::Quiet)}},
            {TEXT("Collector"),{Take(TEXT("Only your VIP can lift the trophy. Carry it to mid"),19000,2,true,H::Vip),Stay(TEXT("Keep your VIP in the ring for 12 seconds"),29000,12,H::Vip)}},
            {TEXT("Settling Up"),{Kill(TEXT("Kill 2 opposing defenders within 7.2 m of the site centre"),18000,2),Stay(TEXT("Keep your VIP in the ring for 11 seconds"),28000,11,H::Vip)}},
            {TEXT("Personal Touch"),{Stay(TEXT("Keep your VIP in the ring for 6 seconds"),18000,6,H::Vip),Take(TEXT("Only your VIP can lift the trophy. Carry it to your base"),31000,2,false,H::Vip)}}},
            {TEXT("Body Double"),TEXT("If your VIP falls, a teammate takes over, once"),3000},
            {TEXT("Suited up"),TEXT("Your VIP gets a vest, a helmet and a kit"),TEXT("My client is priceless. You are not. Stay in front.")}},
        {TEXT("The Landlord"),TEXT("Property"),{
            {TEXT("Not a Sound"),{Stay(TEXT("Hold the ring for 12 seconds"),17000,12),Stay(TEXT("Hold the ring for 10 seconds. A shot or a running step starts it over"),27000,10,H::Quiet)}},
            {TEXT("Clear the Floor"),{Stay(TEXT("Keep every defender off the whole site for 10 seconds in total"),18000,10,H::Clear),Kill(TEXT("Kill 3 opposing defenders within 7.2 m of the site centre"),25000,3)}},
            {TEXT("House Meeting"),{Stay(TEXT("Hold the ring for 8 seconds with three of you in it, or all who are left"),18000,8,H::Crew),Stay(TEXT("Keep every defender off the whole site for 16 seconds in total"),27000,16,H::Clear)}},
            {TEXT("Eviction"),{Kill(TEXT("Kill 2 opposing defenders within 7.2 m of the site centre"),18000,2),Stay(TEXT("Hold the ring for 15 seconds with three of you in it, or all who are left"),29000,15,H::Crew)}},
            {TEXT("Noise Complaint"),{Stay(TEXT("Hold the ring for 7 seconds. A shot or a running step starts it over"),18000,7,H::Quiet),Stay(TEXT("Hold the ring for 20 seconds"),30000,20)}},
            {TEXT("Live Wire"),{Stay(TEXT("Hold for 14s. Control both rings for double speed"),18000,14,H::Linked),Stay(TEXT("Hold for 20s. Control both rings for double speed"),28000,20,H::Linked)}}},
            {TEXT("Rush Job"),TEXT("Every hold fills a third faster"),3000},
            {TEXT("Open doors"),TEXT("A smoke and a flash for each of you"),TEXT("Get them off my property. Politely, or not.")}}};
    return All;
}
static const TArray<FOperatorBroker>& Defence(){
    // The weaker the weak site, the better the pay.
    auto Pair=[](const TCHAR* Name,int32 Pay,int8 Strong,const TCHAR* StrongBrief,int8 Weak,const TCHAR* WeakBrief){
        return FOperatorJob{Name,{{Setup,StrongBrief,Pay,0,0,false,Strong},{Setup,WeakBrief,Pay,0,0,false,Weak}}};};
    static const TArray<FOperatorBroker> All={
        {TEXT("Ines"),TEXT("Architect"),{
            Pair(TEXT("High Ground"),16500,Tower,TEXT("A tower with cover on top"),Stage,TEXT("The goal stands raised, in plain view")),
            Pair(TEXT("Gantry"),16500,Tower,TEXT("A tower with cover on top"),Catwalk,TEXT("High walkways with little cover")),
            Pair(TEXT("Top Heavy"),19000,Stacks,TEXT("Tall stacks all around the ring"),Stage,TEXT("The goal stands raised, in plain view")),
            Pair(TEXT("Scaffold"),16500,Stacks,TEXT("Tall stacks all around the ring"),Catwalk,TEXT("High walkways with little cover")),
            Pair(TEXT("Penthouse"),16500,Tower,TEXT("A tower with cover on top"),Crossfire,TEXT("Open ring, two covered pockets")),
            Pair(TEXT("Overlook"),16500,Keyhole,TEXT("A single way in from the attackers' side"),Catwalk,TEXT("High walkways with little cover"))},
            {TEXT("Floor Plates"),TEXT("Attackers who step onto a site show on your radar"),3000},
            {TEXT("Sentry gun"),TEXT("A sentry gun guards your strong site"),TEXT("The strong site will hold. See that you do too.")}},
        {TEXT("Brick"),TEXT("Mason"),{
            Pair(TEXT("One Way In"),16500,Keyhole,TEXT("A single way in from the attackers' side"),Trench,TEXT("Only low walls to crouch behind")),
            Pair(TEXT("Strongroom"),21500,Bunker,TEXT("Walls around the ring, four gaps"),Open,TEXT("Almost nothing to hide behind")),
            Pair(TEXT("Dig In"),16500,Bunker,TEXT("Walls around the ring, four gaps"),Trench,TEXT("Only low walls to crouch behind")),
            Pair(TEXT("Footings"),19000,Keyhole,TEXT("A single way in from the attackers' side"),Stage,TEXT("The goal stands raised, in plain view")),
            Pair(TEXT("Cellar"),16500,Bunker,TEXT("Walls around the ring, four gaps"),Crossfire,TEXT("Open ring, two covered pockets")),
            Pair(TEXT("Thick Walls"),21500,Keyhole,TEXT("A single way in from the attackers' side"),Open,TEXT("Almost nothing to hide behind"))},
            {TEXT("Reinforced"),TEXT("Holds, planting and lifting take them a third longer"),3000},
            {TEXT("Plated"),TEXT("A vest and helmet for each of you"),TEXT("Good walls, those. Now stand your ground.")}},
        {TEXT("Mirage"),TEXT("Stage magician"),{
            Pair(TEXT("Labyrinth"),16500,Maze,TEXT("A maze of tall screens"),Stage,TEXT("The goal stands raised, in plain view")),
            Pair(TEXT("Shell Game"),21500,Maze,TEXT("A maze of tall screens"),Open,TEXT("Almost nothing to hide behind")),
            Pair(TEXT("Freight Yard"),16500,Stacks,TEXT("Tall stacks all around the ring"),Crossfire,TEXT("Open ring, two covered pockets")),
            Pair(TEXT("Hall of Mirrors"),16500,Maze,TEXT("A maze of tall screens"),Crossfire,TEXT("Open ring, two covered pockets")),
            Pair(TEXT("Trapdoor"),16500,Maze,TEXT("A maze of tall screens"),Catwalk,TEXT("High walkways with little cover")),
            Pair(TEXT("Sleight"),16500,Maze,TEXT("A maze of tall screens"),Trench,TEXT("Only low walls to crouch behind"))},
            {TEXT("Tall Tales"),TEXT("The terminals tell attackers the wrong site"),2000},
            {TEXT("Smoke trap"),TEXT("The first attacker onto a site sets off smoke"),TEXT("Let them get lost in there. Watch closely.")}},
        {TEXT("Longshot"),TEXT("Retired marksman"),{
            Pair(TEXT("Crossfire"),16500,Keyhole,TEXT("A single way in from the attackers' side"),Crossfire,TEXT("Open ring, two covered pockets")),
            Pair(TEXT("Long Lines"),21500,Tower,TEXT("A tower with cover on top"),Open,TEXT("Almost nothing to hide behind")),
            Pair(TEXT("Sightlines"),16500,Stacks,TEXT("Tall stacks all around the ring"),Trench,TEXT("Only low walls to crouch behind")),
            Pair(TEXT("Watchtower"),16500,Tower,TEXT("A tower with cover on top"),Trench,TEXT("Only low walls to crouch behind")),
            Pair(TEXT("Rafters"),16500,Bunker,TEXT("Walls around the ring, four gaps"),Catwalk,TEXT("High walkways with little cover")),
            Pair(TEXT("No Man's Land"),21500,Stacks,TEXT("Tall stacks all around the ring"),Open,TEXT("Almost nothing to hide behind"))},
            {TEXT("Muzzle Watch"),TEXT("Attackers who fire a loud gun show on your radar"),3000},
            {TEXT("Spotter"),TEXT("Every 14 seconds, attackers show on your radar"),TEXT("Long lines today. Be patient, let them come to you.")}}};
    return All;
}

bool Extras(){static const bool On=[]{FString F;return FParse::Value(FCommandLine::Get(),TEXT("OperatorGifts="),F);}();return On;}
const FOperatorBroker& Broker(int32 Side,int32 I){return (Side?Defence():Attack())[FMath::Clamp(I,0,Brokers-1)];}
const FOperatorService& Service(int32 I){
    static const FOperatorService All[Services]={
        {TEXT("Wiretap"),TEXT("Learn the other team's contract 10 seconds into the round"),3000},
        {TEXT("Racket"),TEXT("Blasts go off around the other team and drown out sound"),4000},
        {TEXT("Jammer"),TEXT("The other team has no radar this round"),2500},
        {TEXT("Embargo"),TEXT("The other team can't buy the %s this round"),4000}};
    return All[FMath::Clamp(I,0,Services-1)];
}

// Ways in: the whole west side, a door at mid (X -490 to -230, Y -650), and the defenders' gap
// on the east side (Y -650 to -190). Keep the middle and those clear unless closing one is the point.
const TArray<FOperatorLayout>& Layouts(){
    using P=FOperatorPiece;
    auto W=[](float X0,float Y0,float X1,float Y1,float High=260){return P{P::Wall,X0,Y0,X1,Y1,0,High};};
    auto C=[](float X,float Y,float Size,float High,float From=0){return P{P::Crate,X-Size/2,Y-Size/2,X+Size/2,Y+Size/2,From,From+High};};
    auto K=[](float X0,float Y0,float X1,float Y1,float High=150){return P{P::Container,X0,Y0,X1,Y1,0,High};};
    auto D=[](float X0,float Y0,float X1,float Y1,float Low,float Top){return P{P::Deck,X0,Y0,X1,Y1,Low,Top};};
    auto R=[](float X0,float Y0,float X1,float Y1,float Z0,float Z1){return P{P::Ramp,X0,Y0,X1,Y1,Z0,Z1};};
    static const TArray<FOperatorLayout> All={
        {TEXT("Open ground"),330,0,
            {K(-150,130,150,250),C(-400,-320,140,120),C(390,430,160,120),C(480,-400,140,105),C(-470,420,140,105)},
            {{-400,-490,0,150},{400,590,0,195},{630,-240,0,180},{-200,560,0,190}}},
        {TEXT("Tower"),330,0,
            {D(-180,430,300,690,0,200),R(-640,520,-180,690,0,200),P{P::Wall,-180,430,60,442,200,262},P{P::Wall,150,430,300,442,200,262},
             C(-400,-250,140,120),C(330,-170,140,120),C(-20,-420,140,105)},
            {{200,560,200,210},{-60,560,200,200},{470,-170,0,180},{600,300,0,190}}},
        {TEXT("Walkways"),330,0,
            {D(-180,540,690,690,180,200),D(550,-90,690,540,180,200),R(-640,540,-180,690,0,200),P{P::Wall,-100,540,140,550,200,255},P{P::Wall,550,60,560,300,200,255},
             C(-380,-220,140,120),K(-100,-360,160,-240),C(330,250,140,120)},
            {{400,615,200,215},{620,400,200,190},{620,0,200,170},{340,-430,0,165}}},
        {TEXT("Single entrance"),330,0,
            {W(-660,-650,-620,-60,360),W(-660,190,-620,710,360),W(-520,-648,-200,-612,360),K(-440,-20,-330,170,120),C(130,-380,140,120),C(330,330,160,120),C(-90,450,140,105),C(560,-60,120,120)},
            {{460,330,0,190},{260,-380,0,165},{0,560,0,210},{640,-40,0,180}}},
        {TEXT("Bunker"),290,0,
            {W(-385,-385,-355,-80),W(-385,80,-355,385),W(355,-385,385,-80),W(355,80,385,385),W(-355,355,355,385),W(-355,-385,-80,-355),W(80,-385,355,-355),
             C(-60,230,120,105),C(230,-240,110,105),C(-560,320,130,120),C(-540,-420,130,120),C(560,460,140,120)},
            {{230,220,0,190},{-240,250,0,220},{560,0,0,180},{600,-300,0,180}}},
        {TEXT("Maze"),330,0,
            {W(-450,-430,-420,90),W(-450,270,-420,690),W(-240,-180,-210,430),W(-210,-210,60,-180),W(230,-480,260,60),W(230,250,260,690),W(430,-60,460,420),C(0,440,130,105),C(120,-420,130,120)},
            {{340,350,0,200},{120,560,0,210},{340,-260,0,180},{600,150,0,180}}},
        {TEXT("Crossfire"),330,0,
            {W(-460,-150,-430,230,105),W(430,-120,460,260,105),W(-230,420,-200,690),W(230,420,260,690),K(-70,-470,70,-350),W(560,-120,690,-90)},
            {{-60,600,0,250},{400,600,0,215},{580,60,0,180},{180,-470,0,150}}},
        {TEXT("Stage"),215,120,
            {D(-260,-240,260,240,0,120),R(-560,-100,-260,100,0,120),R(560,-100,260,100,0,120),C(-190,170,90,95,120),C(180,-170,90,95,120),
             C(-430,-380,140,120),C(-420,440,140,120),C(420,430,150,120),W(-120,470,160,500,200)},
            {{170,120,120,180},{560,400,0,195},{330,-430,0,160},{0,600,0,230}}},
        {TEXT("Stacks"),330,0,
            {K(-500,-400,-380,-60,250),K(-500,130,-380,470,250),K(-150,-500,190,-380,250),K(-170,390,170,510,250),K(390,-40,510,300,250),C(-150,60,120,105),C(200,-130,120,105)},
            {{250,560,0,200},{600,150,0,190},{320,-300,0,170},{-280,450,0,250}}},
        {TEXT("Trenches"),330,0,
            {W(-380,-210,-350,210,72),W(-210,-380,210,-350,72),W(-210,350,210,380,72),W(350,-60,380,300,72),W(-620,300,-420,330,72),K(-590,-440,-470,-320),C(560,480,140,120)},
            {{0,470,0,215},{460,120,0,180},{120,-460,0,165},{620,-300,0,180}}}};
    return All;
}
}

AOperatorSite::AOperatorSite(){SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));RootComponent->SetMobility(EComponentMobility::Static);}
void AOperatorSite::Box(const FVector& Low,const FVector& High,const TCHAR* Material,const TCHAR* Step,bool bSolid,const FRotator& Turn){
    static const TCHAR* Folders[]={TEXT("/Game/Operator/Scenery/Materials"),TEXT("/Game/Operator/Materials")};
    auto* Part=NewObject<UStaticMeshComponent>(this);
    Part->SetMobility(EComponentMobility::Static);
    Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    UMaterialInterface* Look=nullptr;
    for(const TCHAR* F:Folders)if(!Look)Look=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("%s/%s.%s"),F,Material,Material),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if(Look)Part->SetMaterial(0,Look);
    Part->SetWorldTransform(FTransform(Turn,(Low+High)/2,(High-Low)/100));
    Part->SetCollisionProfileName(bSolid?TEXT("BlockAll"):TEXT("NoCollision"));
    Part->ComponentTags.Add(FName(*(FString(TEXT("Step_"))+Step)));
    Part->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepWorldTransform);
    Part->RegisterComponent();Parts.Add(Part);
}
void AOperatorSite::Build(int32 InSite,int32 InLayout){
    for(auto& P:Parts)if(P)P->DestroyComponent();
    Parts.Reset();RingLook=nullptr;Site=InSite;Layout=InLayout;
    const auto& All=OperatorContracts::Layouts();if(!All.IsValidIndex(Layout))return;
    const auto& L=All[Layout];const FVector Middle=GetActorLocation();const bool Show=GetNetMode()!=NM_DedicatedServer;
    const TCHAR* Wall=Site?TEXT("M_WallB"):TEXT("M_WallA");
    auto At=[&](float X0,float Y0,float Z0,float X1,float Y1,float Z1,const TCHAR* M,const TCHAR* Step,bool Solid){
        if(!Solid&&!Show)return;
        const FVector A=OperatorContracts::Place(Site,Middle,X0,Y0,Z0),B=OperatorContracts::Place(Site,Middle,X1,Y1,Z1);
        Box(A.ComponentMin(B),A.ComponentMax(B),M,Step,Solid);
    };
    for(const auto& P:L.Pieces){
        const float X0=P.X0,X1=P.X1,Y0=P.Y0,Y1=P.Y1,Z0=P.Z0,Z1=P.Z1;
        switch(P.Kind){
        case FOperatorPiece::Wall:
            At(X0,Y0,Z0,X1,Y1,Z1,Wall,TEXT("stone"),true);
            At(X0-3,Y0-3,Z1-3,X1+3,Y1+3,Z1+5,TEXT("M_Trim"),TEXT("stone"),false);if(Z0<=0)At(X0-2,Y0-2,0,X1+2,Y1+2,12,TEXT("M_Trim"),TEXT("stone"),false);
            break;
        case FOperatorPiece::Crate:{
            At(X0,Y0,Z0,X1,Y1,Z1,TEXT("M_Crate"),TEXT("wood"),true);
            for(int32 I=0;I<4;++I){const float X=I&1?X1:X0,Y=I&2?Y1:Y0;At(FMath::Min(X,X-(I&1?11:-11))-(I&1?0:2),FMath::Min(Y,Y-(I&2?11:-11))-(I&2?0:2),Z0,FMath::Max(X,X-(I&1?11:-11))+(I&1?2:0),FMath::Max(Y,Y-(I&2?11:-11))+(I&2?2:0),Z1,TEXT("M_CrateEdge"),TEXT("wood"),false);}
            for(const float Z:{Z0,Z1-11}){At(X0,Y0-2,Z,X1,Y1+2,Z+11,TEXT("M_CrateEdge"),TEXT("wood"),false);At(X0-2,Y0,Z,X1+2,Y1,Z+11,TEXT("M_CrateEdge"),TEXT("wood"),false);}
            break;}
        case FOperatorPiece::Container:
            At(X0,Y0,Z0,X1,Y1,Z1,TEXT("M_Container"),TEXT("metal"),true);
            for(int32 I=0;I<4;++I){const float X=I&1?X1:X0,Y=I&2?Y1:Y0;At(X-6,Y-6,Z0,X+6,Y+6,Z1+2,TEXT("M_Trim"),TEXT("metal"),false);}
            for(const float Z:{Z0,Z1-9}){At(X0,Y0-3,Z,X1,Y1+3,Z+11,TEXT("M_Trim"),TEXT("metal"),false);At(X0-3,Y0,Z,X1+3,Y1,Z+11,TEXT("M_Trim"),TEXT("metal"),false);}
            break;
        case FOperatorPiece::Deck:
            At(X0,Y0,Z0,X1,Y1,Z1,Z0<=0?Wall:TEXT("M_Steel"),TEXT("metal"),true);
            At(X0-3,Y0-3,Z1-14,X1+3,Y1+3,Z1-1,TEXT("M_Trim"),TEXT("metal"),false);
            if(Z0>0)for(int32 I=0;I<4;++I){const float X=I&1?X1-14:X0+14,Y=I&2?Y1-14:Y0+14;At(X-6,Y-6,0,X+6,Y+6,Z0,TEXT("M_Trim"),TEXT("metal"),false);}
            break;
        case FOperatorPiece::Ramp:{
            // The top face runs exactly from one height to the other.
            const float Run=X1-X0,Rise=Z1-Z0,Long=FMath::Sqrt(Run*Run+Rise*Rise),Slope=FMath::RadiansToDegrees(FMath::Atan2(Rise,FMath::Abs(Run)));
            const FRotator Turn(Slope,Run<0?180:0,0);const FVector Mid=OperatorContracts::Place(Site,Middle,(X0+X1)/2,(Y0+Y1)/2,(Z0+Z1)/2)-Turn.RotateVector(FVector(0,0,6));
            const FVector Half(Long/2,(Y1-Y0)/2,6);
            Box(Mid-Half,Mid+Half,TEXT("M_Steel"),TEXT("metal"),true,Turn);
            break;}
        }
    }
    if(!Show)return;
    const int32 First=Parts.Num();
    for(int32 I=0;I<48;++I){
        const float A=I*2*PI/48;const FVector P=Middle+FVector(FMath::Cos(A)*L.Radius,FMath::Sin(A)*L.Radius,L.Height+1.8f),Half(5,L.Radius*.058f,.8f);
        Box(P-Half,P+Half,TEXT("M_Mark"),TEXT("stone"),false,FRotator(0,I*7.5f,0));
    }
    // Plinth for the trophy.
    Box(Middle+FVector(-22,-22,L.Height),Middle+FVector(22,22,L.Height+72),TEXT("M_Trim"),TEXT("stone"),false);
    Box(Middle+FVector(-27,-27,L.Height+72),Middle+FVector(27,27,L.Height+78),TEXT("M_Slab"),TEXT("stone"),false);
    if(auto* Base=Parts[First]->GetMaterial(0)){RingLook=UMaterialInstanceDynamic::Create(Base,this);for(int32 I=First;I<First+48;++I)Parts[I]->SetMaterial(0,RingLook);}
}
void AOperatorSite::Paint(const FLinearColor& Ring){if(RingLook)RingLook->SetVectorParameterValue(TEXT("Tint"),Ring);}
