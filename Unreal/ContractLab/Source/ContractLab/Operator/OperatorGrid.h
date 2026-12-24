#pragma once
#include "CoreMinimal.h"

/** Walkable map of a single-storey level, measured from its collision when a match starts. */
struct FOperatorGrid {
    static constexpr float Cell=50.f;
    bool Build(UWorld* World,const FBox& Area);
    bool Free(const FVector2D& P) const{const int32 I=At(P);return I>=0&&!Solid[I];}
    /** Straight walk without touching anything. */
    bool Clear(const FVector2D& A,const FVector2D& B) const;
    FVector2D Snap(const FVector2D& P) const;
    /** Taste shifts the route between equal choices, so a team doesn't walk in single file. */
    bool Route(const FVector2D& From,const FVector2D& To,uint32 Taste,TArray<FVector2D>& Out) const;
    int32 FreeCells() const{int32 N=0;for(uint8 S:Solid)N+=!S;return N;}
private:
    int32 W=0,H=0;
    FVector2D Low=FVector2D::ZeroVector;
    TArray<uint8> Solid,Tight;
    int32 At(const FVector2D& P) const{
        const int32 X=FMath::FloorToInt((P.X-Low.X)/Cell),Y=FMath::FloorToInt((P.Y-Low.Y)/Cell);
        return X<0||Y<0||X>=W||Y>=H?-1:Y*W+X;
    }
    FVector2D Middle(int32 I) const{return Low+FVector2D(I%W+.5f,I/W+.5f)*Cell;}
};
