#include "ContractSite.h"
#include "ContractGame.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
AContractSite::AContractSite(){
    PrimaryActorTick.bCanEverTick=true;
    auto* Root=CreateDefaultSubobject<USceneComponent>(TEXT("SiteOrigin"));SetRootComponent(Root);
    Ring=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CaptureArea"));Ring->SetupAttachment(Root);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);Ring->SetCastShadow(false);Ring->SetVisibility(false);
    Terminal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));Terminal->SetupAttachment(Root);
    Terminal->SetCollisionEnabled(ECollisionEnabled::NoCollision);Terminal->SetCastShadow(false);Terminal->SetVisibility(false);
    RingMarks=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BoundaryMarkings"));RingMarks->SetupAttachment(Root);
    RingMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);RingMarks->SetCastShadow(false);RingMarks->SetCanEverAffectNavigation(false);
    Sign=CreateDefaultSubobject<UTextRenderComponent>(TEXT("SiteLabel"));Sign->SetupAttachment(Root);
    Sign->SetHorizontalAlignment(EHTA_Center);Sign->SetVerticalAlignment(EVRTA_TextCenter);Sign->SetWorldSize(72.f);
    Sign->SetRelativeLocation(FVector(0,0,3));Sign->SetRelativeRotation(FRotator(90,0,0));
    Sign->SetTextRenderColor(FColor(231,191,99));Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AContractSite::OnConstruction(const FTransform& Transform){
    Super::OnConstruction(Transform);RefreshMarker();
}
void AContractSite::BeginPlay(){
    Super::BeginPlay();RefreshMarker();
    if(GetNetMode()==NM_DedicatedServer){SetActorTickEnabled(false);return;}
    Beep=LoadObject<USoundBase>(nullptr,TEXT("/Game/ContractArtV2/Audio/S_Notify.S_Notify"));
    Falloff=NewObject<USoundAttenuation>(this);
    Falloff->Attenuation.bAttenuate=true;Falloff->Attenuation.bSpatialize=true;
    Falloff->Attenuation.AttenuationShapeExtents=FVector(440,0,0);
    Falloff->Attenuation.FalloffDistance=2900;
    UStaticMesh* Unit=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Detail=[this,Unit](FVector Loc,FVector Dimensions,const TCHAR* Finish){
        auto* Piece=NewObject<UStaticMeshComponent>(this);
        Piece->SetupAttachment(GetRootComponent());Piece->SetStaticMesh(Unit);
        Piece->SetRelativeLocation(Loc);Piece->SetRelativeScale3D(Dimensions/100.);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);Piece->SetVisibility(false);
        FString Path=FString::Printf(TEXT("/Game/ContractArtV2/Materials/M_%s.M_%s"),Finish,Finish);
        if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path))Piece->SetMaterial(0,Mat);
        Piece->RegisterComponent();Casing.Add(Piece);return Piece;
    };
    Detail(FVector(0,0,5),FVector(54,39,11),TEXT("Dark"));
    Detail(FVector(0,0,11),FVector(50,35,3),TEXT("GunSteel"));
    for(int Side:{-1,1}){
        Detail(FVector(17*Side,0,7),FVector(4,41,14),TEXT("Ochre"));
        Detail(FVector(0,20*Side,6),FVector(13,3,5),TEXT("GunGrip"));
    }
    Detail(FVector(0,0,13),FVector(23,18,3),TEXT("Dark"));
    Led=Detail(FVector(0,0,15),FVector(18,5,1),TEXT("Muzzle"));
}
void AContractSite::RefreshMarker(){
    // An instanced, low-profile dashed capture perimeter rather than a huge
    // solid-colour disc. Preserve the old components for existing saved levels.
    Ring->SetVisibility(false);Terminal->SetVisibility(false);RingMarks->ClearInstances();
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(Cube){
        RingMarks->SetStaticMesh(Cube);
        const float Radius=FMath::Max(1.f,CaptureRadius),R=FMath::Max(1.f,Radius-2.f);
        constexpr int32 Segments=40;
        for(int32 I=0;I<Segments;++I){
            const float Angle=2.f*PI*I/Segments;
            const FVector Pos(FMath::Cos(Angle)*R,FMath::Sin(Angle)*R,1.f);
            const FRotator Rot(0,Angle*180.f/PI+90.f,0);
            const float Len=2.f*PI*R/Segments*.72f;
            RingMarks->AddInstance(FTransform(Rot,Pos,FVector(Len/100.f,.035f,.012f)),false);
        }
    }
    if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ContractArtV2/Materials/M_Target.M_Target"),nullptr,LOAD_NoWarn|LOAD_Quiet))RingMarks->SetMaterial(0,M);
    Sign->SetText(FText::FromString(SiteIndex==0?TEXT("A"):TEXT("B")));
    Sign->SetWorldSize(72.f);Sign->SetRelativeLocation(FVector(0,0,3));Sign->SetRelativeRotation(FRotator(90,0,0));
}

void AContractSite::Tick(float Dt){
    Super::Tick(Dt);
    const auto* State=GetWorld()->GetGameState<AContractState>();
    if(!State||!Led)return;
    const bool Show=State->bBreach&&(State->ArmedSite<0||State->ArmedSite==SiteIndex);
    if(bDeviceVisible!=Show){
        bDeviceVisible=Show;
        for(auto& Piece:Casing)Piece->SetVisibility(Show);
        Sign->SetRelativeLocation(FVector(0,0,Show?16:3));
    }
    if(!Show||State->Phase!=EContractPhase::Live||State->ArmedSite!=SiteIndex){
        NextPulse=0;Led->SetVisibility(false);return;
    }
    const float Time=State->GetServerWorldTimeSeconds();
    const float Left=State->Deadline-Time;
    if(Time>=NextPulse&&Left>0){
        const auto* PC=Cast<AContractController>(GetWorld()->GetFirstPlayerController());
        if(Beep&&PC)UGameplayStatics::PlaySoundAtLocation(this,Beep,GetActorLocation()+FVector(0,0,20),
            .54f*PC->Volume,Left<=5?1.38f:1.f,0.f,Falloff);
        NextPulse=Time+ContractBreach::PulseGap(Left);
    }
    Led->SetVisibility(NextPulse-Time>ContractBreach::PulseGap(Left)-.12f);
}
