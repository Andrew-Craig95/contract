#include "OperatorFit.h"
#if !UE_BUILD_SHIPPING
#include "OperatorCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Rendering/SkeletalMeshRenderData.h"

OperatorFit::FScore OperatorFit::Outline(AOperatorCharacter& Who,const FVector& Way,UPhysicsAsset* Instead,const FString& Name){
    constexpr int32 Wide=220,High=220;constexpr float Reach=400;
    FScore R;auto* Mesh=Who.GetMesh();const auto* Asset=Mesh->GetSkeletalMeshAsset();const auto* Data=Asset?Asset->GetResourceForRendering():nullptr;
    if(!Data||!Data->LODRenderData.Num())return R;
    const auto& Lod=Data->LODRenderData[0];const auto* Skin=Mesh->GetSkinWeightBuffer(0);
    if(!Skin||!Lod.StaticVertexBuffers.PositionVertexBuffer.GetVertexData())return R;
    TArray<FMatrix44f> Bones;Mesh->CacheRefToLocalMatrices(Bones);
    TArray<FVector3f> Points;USkinnedMeshComponent::ComputeSkinnedPositions(Mesh,Points,Bones,Lod,*Skin);
    TArray<uint32> Index;Lod.MultiSizeIndexContainer.GetIndexBuffer(Index);

    const FTransform At=Mesh->GetComponentTransform();const FVector Side=FVector::CrossProduct(FVector::UpVector,Way).GetSafeNormal(),Low=At.GetLocation()-Side*Wide/2-FVector(0,0,10);
    TArray<FVector2D> Flat;Flat.Reserve(Points.Num());
    for(const auto& P:Points){const FVector W=At.TransformPosition(FVector(P))-Low;Flat.Add(FVector2D(W|Side,W.Z));}
    TArray<uint8> Seen;Seen.SetNumZeroed(Wide*High);   // 1 body, 2 gear only.
    for(const auto& Part:Lod.RenderSections){
        const FString Slot=Asset->GetMaterials().IsValidIndex(Part.MaterialIndex)?Asset->GetMaterials()[Part.MaterialIndex].MaterialSlotName.ToString():FString();
        const bool Gear=Slot.Contains(TEXT("Pouch"))||Slot.Contains(TEXT("Goggles"))||Slot.Contains(TEXT("Lambert"));
        for(uint32 T=0;T<Part.NumTriangles;++T){
            const uint32 First=Part.BaseIndex+T*3;const FVector2D A=Flat[Index[First]],B=Flat[Index[First+1]],C=Flat[Index[First+2]];
            const double Area=FVector2D::CrossProduct(B-A,C-A);if(FMath::Abs(Area)<1e-6)continue;
            for(int32 Y=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.Y,B.Y,C.Y)));Y<=FMath::Min(double(High-1),FMath::Max3(A.Y,B.Y,C.Y));++Y)
                for(int32 X=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.X,B.X,C.X)));X<=FMath::Min(double(Wide-1),FMath::Max3(A.X,B.X,C.X));++X){
                    const FVector2D P(X+.5,Y+.5);const double U=FVector2D::CrossProduct(B-A,P-A)/Area,V=FVector2D::CrossProduct(P-A,C-A)/Area;
                    if(U<0||V<0||U+V>1)continue;
                    uint8& Cell=Seen[Y*Wide+X];if(!Gear)Cell=1;else if(!Cell)Cell=2;
                }
        }
    }
    auto* Was=Mesh->GetPhysicsAsset();if(Instead)Mesh->SetPhysicsAsset(Instead,true);
    int32 Body=0,Missed=0,Hits=0,Extra=0;TArray<FColor> Picture;Picture.SetNumUninitialized(Wide*High);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorFit),true);
    for(int32 Y=0;Y<High;++Y)for(int32 X=0;X<Wide;++X){
        const FVector Mid=Low+Side*(X+.5)+FVector(0,0,Y+.5);FHitResult Hit;const bool bHit=Mesh->LineTraceComponent(Hit,Mid-Way*Reach,Mid+Way*Reach,Query);
        const uint8 Cell=Seen[Y*Wide+X];
        Body+=Cell==1;Missed+=Cell==1&&!bHit;Hits+=bHit;Extra+=bHit&&!Cell;
        const bool Head=bHit&&Hit.BoneName==TEXT("head");
        Picture[(High-1-Y)*Wide+X]=Cell==1?bHit?Head?FColor(250,210,60):FColor(90,190,110):FColor(230,40,40):bHit?FColor(70,110,240):Cell?FColor(110,110,110):FColor(20,20,20);
    }
    if(Instead)Mesh->SetPhysicsAsset(Was,true);
    if(!Name.IsEmpty())FFileHelper::CreateBitmap(*Name,Wide,High,Picture.GetData());
    R.Cells=Body;if(Body)R.Missed=float(Missed)/Body;if(Hits)R.Extra=float(Extra)/Hits;
    return R;
}
#endif
