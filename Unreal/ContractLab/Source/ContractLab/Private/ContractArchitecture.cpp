#include "ContractArchitecture.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

AContractArchitecture::AContractArchitecture()
{
    Geometry = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Architecture"));
    SetRootComponent(Geometry);
    Geometry->SetMobility(EComponentMobility::Static);
    Geometry->bUseComplexAsSimpleCollision = true;
    Geometry->SetCanEverAffectNavigation(false);
}

bool AContractArchitecture::BakeSurface(UMaterialInterface* Finish, const TArray<FVector>& Points, bool Solid)
{
    if (!Finish || Points.IsEmpty() || Points.Num() % 3 != 0) return false;

    TArray<int32> Indices;
    TArray<FVector> Normals;
    TArray<FVector2D> UV;
    TArray<FProcMeshTangent> Tangents;
    Indices.Reserve(Points.Num());
    Normals.Reserve(Points.Num());
    UV.Reserve(Points.Num());
    Tangents.Reserve(Points.Num());
    for (int32 I = 0; I < Points.Num(); I += 3)
    {
        const FVector Normal = FVector::CrossProduct(Points[I+1] - Points[I], Points[I+2] - Points[I]).GetSafeNormal();
        if (Normal.IsNearlyZero() || Normal.ContainsNaN()) return false;
        // Use a consistent, level basis on every triangle of a vertical wall.
        const FVector Reference = FMath::Abs(Normal.Z) > 0.95 ? FVector::RightVector : FVector::UpVector;
        const FVector U = FVector::CrossProduct(Reference, Normal).GetSafeNormal();
        const FVector V = FVector::CrossProduct(U, Normal);
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const FVector& P = Points[I+Corner];
            Normals.Add(Normal);
            Tangents.Emplace(U, true);
            UV.Emplace(FVector::DotProduct(P, U) / 250., FVector::DotProduct(P, V) / 250.);
        }
        // Convert the source's right-handed face order for the Unreal rasterizer.
        Indices.Add(I);
        Indices.Add(I+2);
        Indices.Add(I+1);
    }
    const int32 Section = Geometry->GetNumSections();
    Geometry->SetCollisionProfileName(Solid ? TEXT("BlockAll") : TEXT("NoCollision"));
    Geometry->CreateMeshSection(Section, Points, Indices, Normals, UV, TArray<FColor>(), Tangents, Solid);
    Geometry->SetMaterial(Section, Finish);
    return true;
}
