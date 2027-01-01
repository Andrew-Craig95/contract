#include "OperatorAudio.h"
#include "OperatorWeaponData.h"
#include "ContractGame.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Components/PrimitiveComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "TimerManager.h"

namespace {
constexpr float SpeedOfSound=34300.f;
USoundBase* Load(const FString& Name){
    const FString Path=FString::Printf(TEXT("/Game/Operator/Audio/%s.%s"),*Name,*Name);
    auto* S=LoadObject<USoundBase>(nullptr,*Path);
    if(!S)UE_LOG(LogTemp,Warning,TEXT("OPERATOR missing sound %s. Run Tools/SetupOperator.ps1"),*Name);
    return S;
}
USoundAttenuation* Space(UObject* Outer,float Inner,float Falloff,float Occluded,float MuffleHz){
    auto* A=NewObject<USoundAttenuation>(Outer);auto& S=A->Attenuation;
    S.bAttenuate=S.bSpatialize=true;
    S.DistanceAlgorithm=EAttenuationDistanceModel::NaturalSound;S.dBAttenuationAtMax=-48.f;
    S.AttenuationShapeExtents=FVector(Inner,0,0);S.FalloffDistance=Falloff;
    S.bAttenuateWithLPF=true;S.LPFRadiusMin=Falloff*.18f;S.LPFRadiusMax=Falloff;
    S.LPFFrequencyAtMin=20000.f;S.LPFFrequencyAtMax=2600.f;
    S.bEnableOcclusion=true;S.OcclusionTraceChannel=ECC_Visibility;
    S.OcclusionVolumeAttenuation=Occluded;S.OcclusionLowPassFilterFrequency=MuffleHz;S.OcclusionInterpolationTime=.08f;
    return A;
}
USoundConcurrency* Voices(UObject* Outer,int32 Count){
    auto* C=NewObject<USoundConcurrency>(Outer);
    C->Concurrency.MaxCount=Count;C->Concurrency.bLimitToOwner=false;
    C->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopOldest;
    C->Concurrency.VoiceStealReleaseTime=.14f;   // Fade a stolen voice. Cutting it clicks.
    return C;
}
float Vary(float Amount){return 1.f+FMath::FRandRange(-Amount,Amount);}
}

EOperatorSurface OperatorSurfaceOf(const FHitResult& Hit){
    const AActor* A=Hit.GetActor();
    if(!A)return EOperatorSurface::Stone;
    if(A->IsA<APawn>())return EOperatorSurface::Flesh;
    auto Is=[&](const TCHAR* Tag){return A->ActorHasTag(Tag)||(Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(Tag));};
    if(Is(TEXT("Step_metal")))return EOperatorSurface::Metal;
    if(Is(TEXT("Step_wood")))return EOperatorSurface::Wood;
    if(A->ActorHasTag(TEXT("Step_cobble")))return EOperatorSurface::Cobble;
    if(Is(TEXT("Step_stone")))return EOperatorSurface::Stone;
    // Untagged maps still get a sensible answer from their kit materials.
    if(const auto* C=Hit.GetComponent())if(const auto* M=C->GetMaterial(0)){
        const FString N=M->GetName();
        for(const TCHAR* Key:{TEXT("Steel"),TEXT("Metal"),TEXT("Corrugated"),TEXT("Container"),TEXT("Roof")})if(N.Contains(Key))return EOperatorSurface::Metal;
        if(N.Contains(TEXT("Wood")))return EOperatorSurface::Wood;
    }
    return EOperatorSurface::Stone;
}

UOperatorAudio::UOperatorAudio(){PrimaryComponentTick.bCanEverTick=false;}
void UOperatorAudio::BeginPlay(){
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer)return;
    auto Fill=[](FBank& Bank,const TCHAR* Format,int32 Count){for(int32 I=1;I<=Count;++I)Bank.Add(Load(FString::Printf(TEXT("S_%s_%d"),Format,I)));};
    for(const TCHAR* S:{TEXT("Step_Stone"),TEXT("Step_Metal"),TEXT("Step_Wood"),TEXT("Step_Cobble")})Fill(Steps,S,6);
    for(const TCHAR* S:{TEXT("Impact_Stone"),TEXT("Impact_Metal"),TEXT("Impact_Wood"),TEXT("Flesh")})Fill(Impacts,S,3);
    Fill(Mech,TEXT("Mech"),3);Fill(Cracks,TEXT("Crack"),3);Fill(Whizzes,TEXT("Whizz"),3);
    Fill(Shells,TEXT("Shell"),3);Fill(Cloth,TEXT("Cloth"),3);
    for(const TCHAR* S:{TEXT("S_MagOut"),TEXT("S_MagIn"),TEXT("S_Bolt")})Reloads.Add(Load(S));
    for(const TCHAR* S:{TEXT("S_HitTick"),TEXT("S_HeadTick"),TEXT("S_KillTick")})Ticks.Add(Load(S));
    TailIn=Load(TEXT("S_Tail_In"));TailOut=Load(TEXT("S_Tail_Out"));Dry=Load(TEXT("S_Dry"));Wound=Load(TEXT("S_Wound"));
    GunSpace=Space(this,350,7000,.35f,1500);   // Walls take most of a fight on the far side of the map.
    FarSpace=Space(this,1200,14000,.45f,1200);
    StepSpace=Space(this,140,2600,.55f,1300);   // Audible to about 26 m, muffled behind a wall.
    SmallSpace=Space(this,120,2400,.5f,1700);
    TailVoices=Voices(this,2);ShotVoices=Voices(this,4);ImpactVoices=Voices(this,4);
}
USoundBase* UOperatorAudio::Pick(const FBank& Bank,int32 First,int32 Count){
    if(Count<0)Count=Bank.Num();
    if(Count<=0||!Bank.IsValidIndex(First+Count-1))return nullptr;
    // Never the same variation twice in a row.
    int32& Last=LastPick.FindOrAdd(&Bank,-1);
    int32 I=First+FMath::RandRange(0,Count-1);
    if(I==Last)I=First+(I-First+1)%Count;
    Last=I;return Bank[I];
}
float UOperatorAudio::Master() const{
    const auto* PC=Cast<AContractController>(UGameplayStatics::GetPlayerController(this,0));
    return PC?PC->Volume:1.f;
}
bool UOperatorAudio::Listener(FVector& At) const{
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!PC||!PC->PlayerCameraManager)return false;
    At=PC->PlayerCameraManager->GetCameraLocation();return true;
}
void UOperatorAudio::Flat(USoundBase* S,float V,float P,USoundConcurrency* C) const{
    if(S&&V>.001f)UGameplayStatics::PlaySound2D(this,S,V*Master(),P,0,C);
}
void UOperatorAudio::Placed(USoundBase* S,const FVector& At,float V,float P,USoundAttenuation* A,USoundConcurrency* C) const{
    if(S&&V>.001f)UGameplayStatics::PlaySoundAtLocation(this,S,At,V*Master(),P,0,A,C);
}
void UOperatorAudio::Later(float Delay,TFunction<void()> Do) const{
    if(Delay<.004f){Do();return;}
    FTimerHandle H;
    GetWorld()->GetTimerManager().SetTimer(H,FTimerDelegate::CreateWeakLambda(const_cast<UOperatorAudio*>(this),MoveTemp(Do)),Delay,false);
}
float UOperatorAudio::Enclosure(){
    const float Now=GetWorld()->GetTimeSeconds();
    if(Now-EnclosedAt<.25f)return EnclosedValue;
    EnclosedAt=Now;
    const FVector From=GetOwner()->GetActorLocation()+FVector(0,0,40);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorEnclosure),false,GetOwner());
    auto Hits=[&](const FVector& Way,float Reach){FHitResult H;return GetWorld()->LineTraceSingleByObjectType(H,From,From+Way*Reach,FCollisionObjectQueryParams(ECC_WorldStatic),Query);};
    int32 Roof=0,Walls=0;
    for(const FVector& V:{FVector(0,0,1),FVector(.5,0,.86),FVector(-.5,0,.86),FVector(0,.5,.86),FVector(0,-.5,.86)})Roof+=Hits(V,1200);
    for(int32 I=0;I<6;++I)Walls+=Hits(FRotator(0,I*60.f,0).Vector(),1500);
    // Without a ceiling the sound escapes, however many walls there are.
    return EnclosedValue=(Roof/5.f)*(.4f+.6f*Walls/6.f);
}
void UOperatorAudio::Shot(const UOperatorWeaponData& W,const FVector& Muzzle,bool bOwn){
    if(GetNetMode()==NM_DedicatedServer)return;
    USoundBase* Report=Pick(W.Close);
    if(W.Melee>0){if(bOwn)Flat(Report,OwnShot*W.Loudness,Vary(.05f),ShotVoices);else Placed(Report,Muzzle,OtherShot*W.Loudness,Vary(.05f),SmallSpace,ImpactVoices);return;}
    const float Room=Enclosure(),Loud=W.Loudness,Pitch=Vary(.018f);
    if(bOwn){
        Flat(Report,OwnShot*Loud,Pitch,ShotVoices);
        static const FName M4(TEXT("DA_M4"));
        if(W.GetFName()==M4){
            // Let the action cut through after the report at full extension.
            const float Cycle=FMath::Clamp(W.Interval()*.85f,.05f,.09f);
            Later(.28f*Cycle,[this,Loud]{Flat(Pick(Mech),.24f*Loud,Vary(.035f));});
        }else Flat(Pick(Mech),.24f*Loud,Vary(.05f));
        Flat(TailOut,Tail*Loud*(1-Room),Vary(.03f),TailVoices);
        Flat(TailIn,Tail*1.25f*Loud*Room,Vary(.03f),TailVoices);
        const FVector Feet=GetOwner()->GetActorLocation()+GetOwner()->GetActorRightVector()*70-FVector(0,0,80);
        Later(FMath::FRandRange(.42f,.55f),[this,Feet]{Placed(Pick(Shells),Feet,.3f,Vary(.06f),SmallSpace,ImpactVoices);});
        return;
    }
    FVector Ear;if(!Listener(Ear))return;
    const float Distance=FVector::Distance(Ear,Muzzle);
    const float Away=FMath::SmoothStep(1400.f,5200.f,Distance);
    TWeakObjectPtr<const UOperatorWeaponData> Data(&W);
    Later(Distance/SpeedOfSound,[this,Report,Muzzle,Pitch,Loud,Away,Room,Data]{
        Placed(Report,Muzzle,OtherShot*Loud*(1-.8f*Away),Pitch,GunSpace,ShotVoices);
        if(Data.IsValid()&&!Data->bQuiet)Placed(Data->Far,Muzzle,OtherShot*Loud*(.25f+.75f*Away),Vary(.02f),FarSpace,TailVoices);
        Placed(Room>.5f?TailIn:TailOut,Muzzle,Tail*.8f*Loud,Vary(.03f),FarSpace,TailVoices);
    });
}
void UOperatorAudio::PassBy(const FVector& From,const FVector& To){
    FVector Ear;if(!Listener(Ear))return;
    const FVector Near=FMath::ClosestPointOnSegment(Ear,From,To);
    const float Miss=FVector::Distance(Near,Ear);
    // Skip rounds that stopped short of the listener or were fired from beside them.
    if(Miss>320||FVector::Distance(From,Near)<500||FVector::Distance(To,Near)<20)return;
    const float Close=1-Miss/320;
    Placed(Pick(Cracks),Near,.22f+.35f*Close,Vary(.05f),SmallSpace);
    if(Miss>90)Later(.02f,[this,Near,Close]{Placed(Pick(Whizzes),Near,.18f+.25f*Close,Vary(.08f),SmallSpace);});
}
void UOperatorAudio::Impact(EOperatorSurface S,const FVector& At){
    const int32 Row=S==EOperatorSurface::Metal?1:S==EOperatorSurface::Wood?2:S==EOperatorSurface::Flesh?3:0;
    Placed(Pick(Impacts,Row*3,3),At,Row==3?.55f:.38f,Vary(.07f),SmallSpace,ImpactVoices);
}
void UOperatorAudio::Step(EOperatorSurface S,const FVector& Feet,float Speed01,bool bQuiet,bool bOwn){
    const int32 Row=FMath::Min(int32(S),3);
    const float V=(bOwn?OwnStep:OtherStep)*(bQuiet?.16f:FMath::Lerp(.55f,1.f,Speed01));
    USoundBase* Foot=Pick(Steps,Row*6,6);
    if(bOwn){Flat(Foot,V,Vary(.05f));if(!bQuiet)Flat(Pick(Cloth),.10f,Vary(.1f));}
    else Placed(Foot,Feet,V,Vary(.05f),StepSpace);
}
void UOperatorAudio::Land(EOperatorSurface S,const FVector& Feet,float Force,bool bOwn){
    const int32 Row=FMath::Min(int32(S),3);
    const float V=(bOwn?OwnStep:OtherStep)*FMath::Lerp(.9f,1.7f,Force);
    for(int32 I=0;I<2;++I){
        USoundBase* Foot=Pick(Steps,Row*6,6);const float P=(I?.78f:.9f)*Vary(.03f);
        Later(I*.028f,[this,Foot,V,P,Feet,bOwn]{if(bOwn)Flat(Foot,V,P);else Placed(Foot,Feet,V,P,StepSpace);});
    }
    if(bOwn)Flat(Pick(Cloth),.22f,.85f);
}
void UOperatorAudio::ReloadCue(int32 Stage,bool bOwn){
    if(!Reloads.IsValidIndex(Stage))return;
    if(bOwn){Flat(Reloads[Stage],.5f,Vary(.025f));Flat(Pick(Cloth),.2f,Vary(.1f));}
    else Placed(Reloads[Stage],GetOwner()->GetActorLocation()+FVector(0,0,40),.55f,Vary(.025f),SmallSpace);
}
void UOperatorAudio::DryFire(){Flat(Dry,.55f,Vary(.02f));}
void UOperatorAudio::Swap(bool bOwn){
    if(bOwn){Flat(Pick(Cloth),.42f,Vary(.08f));Later(.2f,[this]{Flat(Pick(Mech),.2f,.8f);});}
    else Placed(Pick(Cloth),GetOwner()->GetActorLocation(),.4f,Vary(.08f),SmallSpace);
}
void UOperatorAudio::Confirm(bool bHead,bool bKill){
    if(!Ticks.IsValidIndex(2))return;
    if(bKill&&bHead){
        Flat(Ticks[1].Get(),.26f,1.06f);
        Later(.046f,[this]{Flat(Ticks[2].Get(),.29f,.96f);});
    }else Flat(Ticks[bKill?2:bHead?1:0].Get(),bKill?.36f:bHead?.32f:.24f);
}
void UOperatorAudio::Hurt(){Flat(Wound,.5f,Vary(.04f));}
