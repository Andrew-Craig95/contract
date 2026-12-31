#include "OperatorGrid.h"
#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"

template<class T> void FOperatorGrid::Around(int32 N,T&& Do) const{
    const int32 C=N/Layers,X=C%W,Y=C/W;const float Z=Floor[N];
    for(int32 DY=-1;DY<=1;++DY)for(int32 DX=-1;DX<=1;++DX){
        if((!DX&&!DY)||X+DX<0||Y+DY<0||X+DX>=W||Y+DY>=H)continue;
        const int32 To=Near(C+DY*W+DX,Z,Step);
        if(To<0||(DX&&DY&&(Near(C+DX,Z,Step)<0||Near(C+DY*W,Z,Step)<0)))continue;
        Do(To,DX&&DY?1.414f:1.f);
    }
    for(auto It=Drops.CreateConstKeyIterator(N);It;++It)Do(It.Value(),7.f);
}
bool FOperatorGrid::Build(UWorld* World,const FBox& Area,const FVector& Start){
    Low=FVector2D(Area.Min);
    W=FMath::CeilToInt((Area.Max.X-Area.Min.X)/Cell);H=FMath::CeilToInt((Area.Max.Y-Area.Min.Y)/Cell);
    if(W<2||H<2||W*H>200000)return false;
    Floor.Init(None,W*H*Layers);Tight.Init(0,W*H*Layers);Drops.Reset();
    const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
    constexpr float Tall=90;
    const auto Body=FCollisionShape::MakeCapsule(37,Tall);   // Standing: bots don't crouch to pass under a walkway.
    TArray<FHitResult> Hits;
    for(int32 C=0;C<W*H;++C){
        const double X=Low.X+(C%W+.5)*Cell,Y=Low.Y+(C/W+.5)*Cell;
        Hits.Reset();World->LineTraceMultiByObjectType(Hits,FVector(X,Y,560),FVector(X,Y,-60),Walls);
        int32 L=0;
        for(const auto& Hit:Hits){
            const float Z=Hit.ImpactPoint.Z;
            if(L>=Layers||Hit.bStartPenetrating||Hit.ImpactNormal.Z<.72f||Z>260)continue;
            // Slopes lift a capsule slightly, so the test starts a little above the floor.
            // On stairs the next tread is in the way too, so a second try starts above one.
            auto Fits=[&](float Lift){return !World->OverlapAnyTestByObjectType(FVector(X,Y,Z+Tall+Lift),FQuat::Identity,Walls,Body);};
            if(Fits(Hit.ImpactNormal.Z>.99f?6.f:16.f)||Fits(24.f))Floor[C*Layers+L++]=Z;
        }
    }
    for(int32 N=0;N<Floor.Num();++N)if(Floor[N]>60){
        const int32 C=N/Layers;const FVector From=Middle(N)+FVector(0,0,80);   // Low enough that a railing stops it.
        for(const FIntPoint D:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)}){
            if(C%W+D.X*3<0||C%W+D.X*3>=W||C/W+D.Y*3<0||C/W+D.Y*3>=H||Near(C+D.X+D.Y*W,Floor[N],Step)>=0)continue;
            for(int32 K=2;K<=3;++K){
                const int32 Column=C+(D.X+D.Y*W)*K;int32 To=-1;
                for(int32 L=0;L<Layers;++L){const int32 M=Column*Layers+L;if(Floor[M]>None&&Floor[M]<Floor[N]-Step&&Floor[M]>Floor[N]-Fall&&(To<0||Floor[M]>Floor[To]))To=M;}
                if(To<0)continue;
                const FVector Over=FVector(FVector2D(Middle(To)),From.Z);
                if(!World->SweepTestByObjectType(From,Over,FQuat::Identity,Walls,FCollisionShape::MakeSphere(34)))Drops.Add(N,To);
                break;
            }
        }
    }
    // Tops of crates and roofs can't be reached. Forget them.
    TArray<uint8> Seen;Seen.Init(0,Floor.Num());TArray<int32> Todo;
    const int32 First=Node(Snap(Start),1);if(First<0)return false;
    Todo.Add(First);Seen[First]=1;
    while(!Todo.IsEmpty()){const int32 N=Todo.Pop(EAllowShrinking::No);Around(N,[&](int32 To,float){if(!Seen[To]){Seen[To]=1;Todo.Add(To);}});}
    for(int32 N=0;N<Floor.Num();++N)if(!Seen[N])Floor[N]=None;
    for(int32 N=0;N<Floor.Num();++N)if(Floor[N]>None){int32 Open=0;Around(N,[&](int32,float Far){Open+=Far<2;});Tight[N]=Open<8;}
    Links.Reset();LinksFrom.SetNumUninitialized(Floor.Num()+1);
    for(int32 N=0;N<Floor.Num();++N){LinksFrom[N]=Links.Num();if(Floor[N]>None)Around(N,[&](int32 To,float Far){Links.Add({To,Far,1+Tight[To]*.9f,To/Layers/W/8*(W/8+1)+To/Layers%W/8});});}
    LinksFrom.Last()=Links.Num();Found.Reset();Found.SetNum(Floor.Num());Round=0;
    return FreeCells()>50;
}
bool FOperatorGrid::Clear(const FVector& A,const FVector& B) const{
    int32 N=Node(A,70);if(N<0)return false;
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/20));
    const FVector Way=(B-A).GetSafeNormal2D(),Side(-Way.Y*18,Way.X*18,0);   // Shoulders need room too.
   float Z=Floor[N];
    for(int32 S=1;S<=Steps;++S){
        const FVector P=FMath::Lerp(A,B,double(S)/Steps);const int32 C=Column(P.X,P.Y);
        N=C<0?-1:Near(C,Z,Step);if(N<0)return false;Z=Floor[N];
        for(const FVector& E:{P+Side,P-Side})if(const int32 D=Column(E.X,E.Y);D<0||Near(D,Z,Step)<0)return false;
    }
    return FMath::Abs(Z-B.Z)<80;
}
FVector FOperatorGrid::Snap(const FVector& P) const{
    const int32 Here=Node(P,70);if(Here>=0)return FVector(P.X,P.Y,Floor[Here]);
    int32 Best=-1;double Close=1e18;
    for(int32 N=0;N<Floor.Num();++N)if(Floor[N]>None){const FVector M=Middle(N);const double D=FVector::DistSquared2D(P,M)+FMath::Square((P.Z-M.Z)*2);if(D<Close){Close=D;Best=N;}}
    return Best<0?P:Middle(Best);
}
bool FOperatorGrid::Route(const FVector& From,const FVector& To,uint32 Taste,TArray<FVector>& Out) const{
    TRACE_CPUPROFILER_EVENT_SCOPE(OperatorRoute);
    Out.Reset();
    const int32 Start=Node(Snap(From),5),Goal=Node(Snap(To),5);if(Start<0||Goal<0)return false;
    struct FOpen{float Score;int32 N;float Spent;bool operator<(const FOpen& O) const{return Score<O.Score;}};
    if(!++Round){for(auto& R:Found)R.Round=0;Round=1;}
    TArray<float,TInlineAllocator<512>> Whim;for(int32 Y=0;Y<=H/8;++Y)for(int32 X=0;X<=W/8;++X)Whim.Add((HashCombine(Taste,uint32(X*73+Y*911))%100)*.007f);
    TArray<FOpen,TInlineAllocator<1024>> Open;Found[Start]={Round,0,-1};Open.HeapPush({0,Start,0});const FVector End=Middle(Goal);
    while(!Open.IsEmpty()){
        FOpen Now;Open.HeapPop(Now,EAllowShrinking::No);if(Now.N==Goal)break;
        if(Now.Spent>Found[Now.N].Cost)continue;   // Reached more cheaply since, and already searched from.
        for(int32 I=LinksFrom[Now.N];I<LinksFrom[Now.N+1];++I){
            const FStep& L=Links[I];const int32 N=L.To;FReach& R=Found[N];
            const float Sum=Now.Spent+L.Far*(L.Weight+Whim[L.Block]);
            if(R.Round==Round&&Sum>=R.Cost)continue;
            R={Round,Sum,Now.N};Open.HeapPush({float(Sum+FVector::Dist2D(Middle(N),End)/Cell),N,Sum});
        }
    }
    if(Goal!=Start&&Found[Goal].Round!=Round)return false;
    TArray<FVector> Raw;for(int32 N=Goal;N>=0;N=Found[N].Came)Raw.Add(Middle(N));
    Algo::Reverse(Raw);
    for(int32 I=0;I<Raw.Num();){   // Keep only the corners.
        Out.Add(Raw[I]);if(I==Raw.Num()-1)break;
        int32 Far=I+1;for(int32 J=I+2;J<Raw.Num()&&J<I+30&&Clear(Raw[I],Raw[J]);++J)Far=J;
        I=Far;
    }
    return true;
}
