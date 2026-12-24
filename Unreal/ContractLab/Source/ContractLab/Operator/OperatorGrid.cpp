#include "OperatorGrid.h"
#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"

bool FOperatorGrid::Build(UWorld* World,const FBox& Area){
    Low=FVector2D(Area.Min);
    W=FMath::CeilToInt((Area.Max.X-Area.Min.X)/Cell);H=FMath::CeilToInt((Area.Max.Y-Area.Min.Y)/Cell);
    if(W<2||H<2||W*H>200000)return false;
    Solid.Init(1,W*H);Tight.Init(0,W*H);
    const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
    const auto Body=FCollisionShape::MakeCapsule(38,76);
    for(int32 I=0;I<W*H;++I){
        const FVector2D P=Middle(I);FHitResult Floor;
        if(!World->LineTraceSingleByObjectType(Floor,FVector(P,60),FVector(P,-60),Walls)||Floor.bStartPenetrating||Floor.ImpactPoint.Z>20)continue;
        Solid[I]=World->OverlapAnyTestByObjectType(FVector(P,Floor.ImpactPoint.Z+86),FQuat::Identity,Walls,Body);
    }
    for(int32 I=0;I<W*H;++I){
        const int32 X=I%W,Y=I/W;
        for(int32 DY=-1;DY<=1;++DY)for(int32 DX=-1;DX<=1;++DX)
            if(X+DX<0||Y+DY<0||X+DX>=W||Y+DY>=H||Solid[I+DY*W+DX])Tight[I]=1;
    }
    return FreeCells()>50;
}
bool FOperatorGrid::Clear(const FVector2D& A,const FVector2D& B) const{
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(A,B)/20));
    for(int32 S=0;S<=Steps;++S)if(!Free(FMath::Lerp(A,B,double(S)/Steps)))return false;
    return true;
}
FVector2D FOperatorGrid::Snap(const FVector2D& P) const{
    if(Free(P))return P;
    int32 Best=-1;double Near=1e18;
    for(int32 I=0;I<Solid.Num();++I)if(!Solid[I]){const double D=FVector2D::DistSquared(P,Middle(I));if(D<Near){Near=D;Best=I;}}
    return Best<0?P:Middle(Best);
}
bool FOperatorGrid::Route(const FVector2D& From,const FVector2D& To,uint32 Taste,TArray<FVector2D>& Out) const{
    Out.Reset();
    const int32 Start=At(Snap(From)),Goal=At(Snap(To));if(Start<0||Goal<0)return false;
    struct FOpen{float Score;int32 Cell;bool operator<(const FOpen& O) const{return Score<O.Score;}};
    TArray<float> Cost;Cost.Init(1e9f,W*H);TArray<int32> Came;Came.Init(-1,W*H);
    TArray<FOpen> Open;Cost[Start]=0;Open.HeapPush({0,Start});
    while(!Open.IsEmpty()){
        FOpen Now;Open.HeapPop(Now,EAllowShrinking::No);
        if(Now.Cell==Goal)break;
        const int32 X=Now.Cell%W,Y=Now.Cell/W;
        for(int32 DY=-1;DY<=1;++DY)for(int32 DX=-1;DX<=1;++DX){
            if((!DX&&!DY)||X+DX<0||Y+DY<0||X+DX>=W||Y+DY>=H)continue;
            const int32 N=Now.Cell+DY*W+DX;
            if(Solid[N]||Solid[Now.Cell+DX]||Solid[Now.Cell+DY*W])continue;
            const float Whim=(HashCombine(Taste,uint32((X/8)*73+(Y/8)*911))%100)*.007f;
            const float To_=Cost[Now.Cell]+(DX&&DY?1.414f:1.f)*(1+Tight[N]*.9f+Whim);
            if(To_>=Cost[N])continue;
            Cost[N]=To_;Came[N]=Now.Cell;
            Open.HeapPush({To_+FMath::Sqrt(FMath::Square(float(Goal%W-N%W))+FMath::Square(float(Goal/W-N/W))),N});
        }
    }
    if(Goal!=Start&&Came[Goal]<0)return false;
    TArray<FVector2D> Raw;for(int32 I=Goal;I>=0;I=Came[I])Raw.Add(Middle(I));
    Algo::Reverse(Raw);
    // Keep only the corners.
    for(int32 I=0;I<Raw.Num();){
        Out.Add(Raw[I]);if(I==Raw.Num()-1)break;
        int32 Far=I+1;for(int32 J=I+2;J<Raw.Num()&&J<I+30&&Clear(Raw[I],Raw[J]);++J)Far=J;
        I=Far;
    }
    return true;
}
