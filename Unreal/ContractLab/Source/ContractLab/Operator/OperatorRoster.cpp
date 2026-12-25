#include "OperatorRoster.h"
#include "Animation/Skeleton.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Serialization/JsonSerializer.h"

#if WITH_EDITOR
int32 UOperatorRoster::ShapeHits(UPhysicsAsset* Asset,USkeletalMesh* Body,const FString& File){
    FString Text;TSharedPtr<FJsonObject> Root;
    if(!Asset||!Body||!FFileHelper::LoadFileToString(Text,*File)||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root)||!Root)return 0;
    const auto& Ref=Body->GetRefSkeleton();
    auto Rest=[&](int32 I){FTransform T=Ref.GetRefBonePose()[I];for(I=Ref.GetParentIndex(I);I!=INDEX_NONE;I=Ref.GetParentIndex(I))T=T*Ref.GetRefBonePose()[I];return T;};
    Asset->Modify();
    for(auto& B:Asset->SkeletalBodySetups){B->Modify();B->AggGeom.EmptyElements();B->CollisionTraceFlag=CTF_UseSimpleAsComplex;}
    int32 Made=0;
    for(const auto& Volume:Root->Values){
        // A bone without a body of its own hands its shape to the nearest one above it.
        const FName Name{*FString(*Volume.Key)};int32 Bone=Ref.FindBoneIndex(Name),Index=INDEX_NONE;
        while(Bone!=INDEX_NONE&&(Index=Asset->FindBodyIndex(Ref.GetBoneName(Bone)))==INDEX_NONE)Bone=Ref.GetParentIndex(Bone);
        if(Bone==INDEX_NONE)return 0;
        const FTransform At=Rest(Bone);FKConvexElem Hull;Hull.SetName(Name);
        for(const auto& P:Volume.Value->AsObject()->GetArrayField(TEXT("world"))){
            const auto& V=P->AsArray();   // Metres with Y up, to centimetres with Z up.
            Hull.VertexData.Add(At.InverseTransformPosition(FVector(V[0]->AsNumber(),V[2]->AsNumber(),V[1]->AsNumber())*100));
        }
        Hull.UpdateElemBox();Asset->SkeletalBodySetups[Index]->AggGeom.ConvexElems.Add(Hull);++Made;
        UE_LOG(LogTemp,Display,TEXT("OPERATOR_HULL %s on %s, %d points"),*Name.ToString(),*Ref.GetBoneName(Bone).ToString(),Hull.VertexData.Num());
    }
    for(auto& B:Asset->SkeletalBodySetups){B->InvalidatePhysicsData();B->CreatePhysicsMeshes();}
    Asset->UpdateBoundsBodiesArray();Asset->UpdateBodySetupIndexMap();Asset->MarkPackageDirty();
    return Made;
}
#endif
