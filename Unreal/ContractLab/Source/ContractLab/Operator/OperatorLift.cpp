#include "OperatorLift.h"
#include "ContractGame.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

using namespace OperatorLift;
namespace {
    // The same measures as Tools/lift_kit.py.
    constexpr int32 SlatCount=13;constexpr float SlatHigh=23,Head=300,Post=143,DoorAt=-168,LeafWide=75,RailHigh=620;
    template<class T> T* Asset(const TCHAR* Name){return LoadObject<T>(nullptr,*FString::Printf(TEXT("/Game/Operator/Lifts/%s.%s"),Name,Name));}
    FTransform Side(int32 I,float Z){const FRotator R(0,I*90.f,0);return FTransform(R,R.RotateVector(FVector(Post,0,0))+FVector(0,0,Z));}
    // Not the team colours, nor the orange and teal of the sites. Every state also differs in words, movement and sound.
    const FLinearColor White(.80f,.90f,1),Green(.10f,1,.28f),Yellow(1,.66f,.04f),Red(1,.06f,.03f);
}
TConstArrayView<FOperatorLiftPlace> AOperatorLift::Customs(){
    static const FOperatorLiftPlace P[]={
        {TEXT("L1"),TEXT("WEST SERVICE"),EOperatorLiftKind::Service,{-3315,495,0},-90},
        {TEXT("L2"),TEXT("MID FREIGHT"),EOperatorLiftKind::Freight,{445,785,0},180},
        {TEXT("L3"),TEXT("EAST PERSONNEL"),EOperatorLiftKind::Personnel,{2655,75,0},0}};
    return P;
}
AOperatorLift::AOperatorLift(){
    PrimaryActorTick.bCanEverTick=true;SetCanBeDamaged(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pad")));RootComponent->SetMobility(EComponentMobility::Movable);
}
bool AOperatorLift::Holds(const FTransform& Pad,const FVector& At){
    const FVector L=Pad.InverseTransformPosition(At);return FMath::Abs(L.X)<=HalfPad&&FMath::Abs(L.Y)<=HalfPad&&L.Z>-60&&L.Z<260;
}
double AOperatorLift::Clock() const{const auto* GS=GetWorld()->GetGameState();return GS?GS->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();}

static void Ghost(UPrimitiveComponent* C,bool bShadow){
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(bShadow);C->CanCharacterStepUpOn=ECB_No;
}
UStaticMeshComponent* AOperatorLift::Part(const TCHAR* Name,bool bShadow){
    auto* C=NewObject<UStaticMeshComponent>(this);C->SetStaticMesh(Asset<UStaticMesh>(*(FString(TEXT("SM_Lift_"))+Name)));Ghost(C,bShadow);C->SetupAttachment(RootComponent);C->RegisterComponent();
    const auto Names=C->GetMaterialSlotNames();
    for(int32 I=0;I<Names.Num();++I){
        const FString S=Names[I].ToString();
        if(S.StartsWith(TEXT("Signal")))C->SetMaterial(I,Signal);else if(S.StartsWith(TEXT("Glow")))C->SetMaterial(I,Car);else if(S.StartsWith(TEXT("Accent")))C->SetMaterial(I,Accent);
    }
    return C;
}
UTextRenderComponent* AOperatorLift::Words(const FVector& At,const FRotator& Turn,float Size,bool bLeft){
    auto* C=NewObject<UTextRenderComponent>(this);Ghost(C,false);C->SetupAttachment(RootComponent);C->SetRelativeLocationAndRotation(At,Turn);
    C->SetTextMaterial(Asset<UMaterialInterface>(TEXT("M_LiftText")));C->SetWorldSize(Size);C->SetHorizontalAlignment(bLeft?EHTA_Left:EHTA_Center);C->SetVerticalAlignment(EVRTA_TextCenter);C->RegisterComponent();return C;
}
void AOperatorLift::Build(int32 InId,const FOperatorLiftPlace& InPlace){
    Id=InId;Place=InPlace;SetActorLocationAndRotation(Place.At,FRotator(0,Place.Yaw,0));
    auto Own=[&](const TCHAR* Name){auto* M=Asset<UMaterialInterface>(Name);return M?UMaterialInstanceDynamic::Create(M,this):nullptr;};
    Signal=Own(TEXT("M_LiftSignal"));Car=Own(TEXT("M_LiftSignal"));Accent=Own(TEXT("M_LiftAccent"));Pulse=Own(TEXT("M_LiftBeam"));
    if(!Signal||!Car||!Accent||!Pulse){UE_LOG(LogTemp,Error,TEXT("OPERATOR lift art is missing. Run Tools/SetupLifts.ps1"));SetActorTickEnabled(false);return;}
    static const TCHAR* Frames[]={TEXT("FrameService"),TEXT("FrameFreight"),TEXT("FramePersonnel")};
    static const FLinearColor Trim[]={FLinearColor(.16f,.20f,.25f),FLinearColor(.60f,.40f,.05f),FLinearColor(.62f,.62f,.58f)};
    const int32 K=int32(Place.Kind);Accent->SetVectorParameterValue(TEXT("Tint"),Trim[K]);Car->SetVectorParameterValue(TEXT("Color"),FLinearColor(1,.95f,.86f));
    Part(Frames[K],true);Part(TEXT("Lights"));Part(TEXT("Car"));
    Leaves[0]=Part(TEXT("LeafL"));Leaves[1]=Part(TEXT("LeafR"));
    Slats=NewObject<UInstancedStaticMeshComponent>(this);Slats->SetStaticMesh(Asset<UStaticMesh>(TEXT("SM_Lift_Slat")));Ghost(Slats,false);Slats->SetupAttachment(RootComponent);Slats->RegisterComponent();
    for(int32 I=0;I<4*SlatCount;++I)Slats->AddInstance(Side(I/SlatCount,Head+SlatHigh/2));
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Block=[&](UMaterialInterface* M){auto* C=NewObject<UStaticMeshComponent>(this);C->SetStaticMesh(Cube);C->SetMaterial(0,M);Ghost(C,false);C->SetupAttachment(RootComponent);C->RegisterComponent();return C;};
    for(int32 I=0;I<4;++I){Edges[I]=Part(TEXT("Edge"));Bars[I]=Block(Signal);}
    for(int32 I=0;I<4;++I){   // Four guide rails of light and the outline of a car going up them.
        Rails[I]=Block(Pulse);Rails[I]->SetRelativeLocation(FVector(I&1?Post:-Post,I&2?Post:-Post,Head+22+RailHigh/2));Rails[I]->SetRelativeScale3D(FVector(.07,.07,RailHigh/100));Rails[I]->SetVisibility(false);
        Ring[I]=Block(Signal);Ring[I]->SetVisibility(false);
    }
    Lamp=NewObject<UPointLightComponent>(this);Lamp->SetMobility(EComponentMobility::Movable);Lamp->SetupAttachment(RootComponent);Lamp->SetRelativeLocation(FVector(10,0,235));
    Lamp->SetCastShadows(false);Lamp->SetAttenuationRadius(340);Lamp->SetSpecularScale(0);Lamp->RegisterComponent();
    Title=Words(FVector(149,96,365),FRotator::ZeroRotator,17);Board=Words(FVector(149,12,344),FRotator::ZeroRotator,27);Title->SetHorizontalAlignment(EHTA_Center);Title->SetRelativeLocation(FVector(149,12,367));
    Inside=Words(FVector(-150,0,243),FRotator::ZeroRotator,24);
    auto* Code=Words(FVector(156,-Post,93),FRotator::ZeroRotator,9);Code->SetText(FText::FromString(Place.Code));
    Hint=Words(FVector(159,-Post,106),FRotator::ZeroRotator,13);Hint->SetText(FText::FromString(TEXT("E")));Hint->SetTextRenderColor(FColor::Black);
    auto* Mark=Words(FVector(-20,0,3.6f),FRotator(90,0,0),88);Mark->SetText(FText::FromString(Place.Code));Mark->SetTextRenderColor(FColor(150,156,160));
    Title->SetText(FText::FromString(FString(Place.Code)+TEXT("  ")+Place.Name));
}
void AOperatorLift::Play(const TCHAR* Name,float Reach,float Level,float Pitch){
    auto* S=Asset<USoundBase>(Name);if(!S)return;
    const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));const float Gain=Level*(PC?PC->Volume:1.f);if(Gain<=.001f)return;
    auto& Space=Spaces.FindOrAdd(Name);
    if(!Space){Space=NewObject<USoundAttenuation>(this);auto& A=Space->Attenuation;A.bAttenuate=A.bSpatialize=true;A.AttenuationShapeExtents=FVector(250,0,0);A.FalloffDistance=Reach;}
    UGameplayStatics::PlaySoundAtLocation(this,S,GetActorLocation()+FVector(0,0,180),FRotator::ZeroRotator,Gain,Pitch,0,Space);
}
void AOperatorLift::Refuse(){RefusedAt=Clock();Play(TEXT("S_Lift_Refuse"),900,.4f);}
void AOperatorLift::Say(const FString& Big,const FString& Small){
    if(Big!=ShownBig){ShownBig=Big;Board->SetText(FText::FromString(Big));}
    if(Small!=ShownSmall){ShownSmall=Small;Inside->SetText(FText::FromString(Small));}
}
/** Late is how long ago it began. Someone who has just joined sees the state without hearing what they missed. */
void AOperatorLift::Enter(EState S,double Late){
    if(Late>.3)return;
    // A departure is meant to be noticed in the next street, a call only nearby.
    switch(S){
    case EState::Opening:Play(TEXT("S_Lift_Call"),3200,.55f);break;
    case EState::Closing:Play(TEXT("S_Lift_Close"),2200,.5f);break;
    case EState::Sealed:Play(TEXT("S_Lift_Seal"),3200,.6f);Play(TEXT("S_Lift_Depart"),4200,.5f);break;
    default:break;}
}
void AOperatorLift::Tick(float Dt){
    Super::Tick(Dt);if(!Rails[3])return;
    const double Now=Clock();const EState S=StateAt(Cue,Now);
    if(S!=Seen||Cue.Cycle!=SeenCycle){
        const double From=S==EState::Opening?Cue.CalledAt:S==EState::Closing?Cue.SealsAt-Close:S==EState::Sealed?Cue.SealsAt:Now;
        if(Cue.Cycle!=SeenCycle){Beeps=0;RefusedAt=-10;}
        Seen=S;SeenCycle=Cue.Cycle;Enter(S,Now-From);
    }
    const float Part01=Left(Cue,Now);const bool bMove=S==EState::Opening||S==EState::Boarding||S==EState::Closing;
    if(S==EState::Boarding){const int32 N=int32((Now-Cue.CalledAt)/.3);if(N>Beeps){Beeps=N;Play(TEXT("S_Lift_Board"),1600,.3f,1+.06f*N);}}

    const float Door=Doors(Cue,Now),Drop=Shutters(Cue,Now);
    if(Door!=ShownDoor){ShownDoor=Door;for(int32 I=0;I<2;++I)Leaves[I]->SetRelativeLocation(FVector(DoorAt,(I?1:-1)*Door*(LeafWide-3),0));}
    if(Drop!=ShownShutter){
        ShownShutter=Drop;const float Down=Drop*SlatCount*SlatHigh;
        for(int32 I=0;I<4*SlatCount;++I)Slats->UpdateInstanceTransform(I,Side(I/SlatCount,Head+SlatHigh/2-FMath::Min(Down,(I%SlatCount+1)*SlatHigh)),false,false,true);
        for(int32 I=0;I<4;++I)Edges[I]->SetRelativeTransform(Side(I,FMath::Max(7.f,Head+5-Down)));
    }
    // The bars on the floor shrink to nothing as the window runs out.
    for(int32 I=0;I<4;++I){
        const FRotator R(0,I*90.f,0);Bars[I]->SetVisibility(bMove);
        if(bMove)Bars[I]->SetRelativeTransform(FTransform(R,R.RotateVector(FVector(108,0,3.6f)),FVector(.13,2.2*FMath::Max(.01f,Part01),.012)));
    }
    FLinearColor Tone=White;float Level=1.1f,Glow=5;FString Big,Small;
    switch(S){
    case EState::Locked:Tone=Red;Level=.5f;Glow=1.2f;Big=TEXT("LOCKED");Small=TEXT("NO SERVICE");break;
    case EState::Ready:Level=.9f+.25f*FMath::Sin(Now*3);Big=TEXT("CALL LIFT   [ E ]");Small=TEXT("STAND BY");break;
    case EState::Opening:case EState::Boarding:Tone=Green;Level=1.15f;Glow=9;Big=FString::Printf(TEXT("BOARD   %.1f"),Cue.SealsAt-Now);Small=FString::Printf(TEXT("DEPARTS  %.1f"),Cue.SealsAt-Now);break;
    case EState::Closing:Tone=Yellow;Level=FMath::Fmod(Now-Cue.SealsAt+Close,.14)<.08?1.5f:.7f;Glow=8;Big=FString::Printf(TEXT("CLOSING   %.1f"),FMath::Max(0.,Cue.SealsAt-Now));Small=Big;break;
    case EState::Sealed:Level=1.9f;Glow=6;Big=TEXT("SEALED");Small=TEXT("ASCENDING");break;
    case EState::Resetting:Level=.8f;Glow=3;Big=TEXT("DEPARTED");Small=Big;break;}
    if(Now-RefusedAt<1){Tone=Red;Level=2.2f;Big=TEXT("TOO LATE");Small=Big;}
    Signal->SetVectorParameterValue(TEXT("Color"),Tone);Signal->SetScalarParameterValue(TEXT("Level"),Level);Car->SetScalarParameterValue(TEXT("Level"),.15f+2.6f*Door);
    Lamp->SetLightColor(Tone);Lamp->SetIntensity(Glow);Say(Big,Small);
    const FColor Ink=Tone.ToFColor(true);Board->SetTextRenderColor(Ink);Inside->SetTextRenderColor(Ink);
    const float Away=S==EState::Sealed?float((Now-Cue.SealsAt)/Hold):-1,Up=Head+30+(RailHigh-20)*FMath::Square(FMath::Max(0.f,Away)),Thick=.10f*FMath::Min(1.f,(1-Away)*4);
    for(int32 I=0;I<4;++I){
        Rails[I]->SetVisibility(Away>=0);Ring[I]->SetVisibility(Away>=0);
        if(Away>=0){const FRotator R(0,I*90.f,0);Ring[I]->SetRelativeTransform(FTransform(R,R.RotateVector(FVector(Post-10,0,Up)),FVector(Thick,2.7,Thick)));}
    }
    if(Away>=0)Pulse->SetScalarParameterValue(TEXT("Fade"),2.2f*FMath::Min(1.f,Away*8)*(1-Away));
}
