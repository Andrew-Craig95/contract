#pragma once
#include "CoreMinimal.h"

/**
 * Walkable map of a level, measured from its collision before each round. Every cell can hold
 * several floors, so ramps, platforms and the space under them all work. Points are at foot height.
 */
struct FOperatorGrid {
    static constexpr float Cell=50.f,Step=45.f,Fall=240.f;
    static constexpr int32 Layers=3;
    /** Only ground that can be walked to from Start counts. */
    bool Build(UWorld* World,const FBox& Area,const FVector& Start);
    bool Free(const FVector& P) const{return Node(P,70)>=0;}
    /** Straight walk without touching anything or dropping off an edge. */
    bool Clear(const FVector& A,const FVector& B) const;
    FVector Snap(const FVector& P) const;
    /** Taste shifts the route between equal choices, so a team doesn't walk in single file. */
    bool Route(const FVector& From,const FVector& To,uint32 Taste,TArray<FVector>& Out) const;
    int32 FreeCells() const{int32 N=0;for(float F:Floor)N+=F>None;return N;}
private:
    static constexpr float None=-1000.f;
    int32 W=0,H=0;
    FVector2D Low=FVector2D::ZeroVector;
    TArray<float> Floor;           // W*H*Layers heights.
    TArray<uint8> Tight;
    TMultiMap<int32,int32> Drops;  // Ways to jump down.
    struct FStep{int32 To;float Far,Weight;int32 Block;};   // Block: the patch of ground a taste applies to.
    TArray<FStep> Links;           // Every step from every cell, so a search doesn't work them out again.
    TArray<int32> LinksFrom;       // Where each cell's steps begin. One longer than Floor.
    // Kept between searches. A cell's cost only counts if its round is the current one, so nothing needs clearing.
    struct FReach{uint32 Round=0;float Cost=0;int32 Came=-1;};
    mutable TArray<FReach> Found;
    mutable uint32 Round=0;
    int32 Column(double X,double Y) const{
        const int32 I=FMath::FloorToInt((X-Low.X)/Cell),J=FMath::FloorToInt((Y-Low.Y)/Cell);
        return I<0||J<0||I>=W||J>=H?-1:J*W+I;
    }
    int32 Near(int32 Column,float Z,float Reach) const{
        int32 Best=-1;float Gap=Reach;
        for(int32 L=0;L<Layers;++L){const float F=Floor[Column*Layers+L];if(F>None&&FMath::Abs(F-Z)<=Gap){Gap=FMath::Abs(F-Z);Best=Column*Layers+L;}}
        return Best;
    }
    int32 Node(const FVector& P,float Reach) const{const int32 C=Column(P.X,P.Y);return C<0?-1:Near(C,P.Z,Reach);}
    FVector Middle(int32 N) const{const int32 C=N/Layers;return FVector(Low.X+(C%W+.5)*Cell,Low.Y+(C/W+.5)*Cell,Floor[N]);}
    template<class T> void Around(int32 N,T&& Do) const;
};
