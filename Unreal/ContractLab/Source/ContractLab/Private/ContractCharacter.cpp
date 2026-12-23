#include "ContractCharacter.h"
#include "ContractMovement.h"
#include "ContractGame.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "TimerManager.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/DamageType.h"
#include "DrawDebugHelpers.h"

namespace {
    const TCHAR* Names[]={TEXT("Pistol"),TEXT("SMG"),TEXT("Rifle")};
    ContractWeapon::Spec Spec(uint8 Id) {return ContractWeapon::Get(static_cast<ContractWeapon::Type>(FMath::Min<uint8>(Id,2)));}
    template<typename T> T* Art(const FString& Path){return LoadObject<T>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);}
}

AContractCharacter::AContractCharacter(const FObjectInitializer& O)
    :Super(O.SetDefaultSubobjectClass<UContractMovement>(ACharacter::CharacterMovementComponentName)) {
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=true;
    SetReplicatingMovement(true);
    SetNetUpdateFrequency(64.f);
    SetMinNetUpdateFrequency(30.f);
    GetCapsuleComponent()->InitCapsuleSize(34.f,88.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BaseEyeHeight=64.f;
    CrouchedEyeHeight=31.f;
    bUseControllerRotationYaw=true;
    bUseControllerRotationPitch=false;
    JumpMaxCount=1;
    JumpMaxHoldTime=0.f;
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    View->SetupAttachment(GetCapsuleComponent());
    View->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    View->bUsePawnControlRotation=true;
    View->FieldOfView=103.f;
    ViewWeapon=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViewWeapon"));
    ViewWeapon->SetupAttachment(View);
    ViewWeapon->SetRelativeLocation(ViewRest);
    ViewWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ViewWeapon->SetOnlyOwnerSee(true);
    ViewWeapon->SetCastShadow(false);
    WorldWeapon=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WorldWeapon"));
    WorldWeapon->SetupAttachment(GetCapsuleComponent());
    WorldWeapon->SetRelativeLocation(FVector(25,17,28));
    WorldWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WorldWeapon->SetOwnerNoSee(true);
    Flash=CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
    Flash->SetupAttachment(ViewWeapon);
    Flash->SetRelativeLocation(FVector(45,0,0));
    Flash->SetIntensity(0.f);
    Flash->SetAttenuationRadius(140.f);
    Flash->SetCastShadows(false);
    Flash->SetLightColor(FLinearColor(1.f,.62f,.24f));
    Part(TEXT("Torso"),FVector(0,0,13),FVector(31,44,59));
    Part(TEXT("Head"),FVector(0,0,61),FVector(29,29,29),true);
    Part(TEXT("LeftArm"),FVector(3,-29,12),FVector(17,16,52));
    Part(TEXT("RightArm"),FVector(3,29,12),FVector(17,16,52));
    Part(TEXT("LeftLeg"),FVector(0,-12,-51),FVector(19,19,65));
    Part(TEXT("RightLeg"),FVector(0,12,-51),FVector(19,19,65));
}
UStaticMeshComponent* AContractCharacter::Part(const FName Name,const FVector& Loc,const FVector& Dim,bool bHead) {
    UStaticMeshComponent* PartMesh=CreateDefaultSubobject<UStaticMeshComponent>(Name);
    PartMesh->SetupAttachment(GetCapsuleComponent());
    PartMesh->SetRelativeLocation(Loc);
    PartMesh->SetRelativeScale3D(Dim/100.f);
    PartMesh->SetOwnerNoSee(true);
    PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PartMesh->SetCollisionObjectType(ECC_Pawn);
    PartMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    PartMesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    PartMesh->SetGenerateOverlapEvents(false);
    if(bHead) PartMesh->ComponentTags.Add(TEXT("Head"));
    BodyParts.Add(PartMesh);
    BodyLocations.Add(Loc);BodyScales.Add(Dim/100.f);
    return PartMesh;
}
void AContractCharacter::BeginPlay() {
    Super::BeginPlay();
    UStaticMesh* Cube=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Sphere=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    for(UStaticMeshComponent* P:BodyParts)P->SetStaticMesh(P->ComponentHasTag(TEXT("Head"))&&Sphere?Sphere:Cube);
    SpatialAudio=NewObject<USoundAttenuation>(this);
    SpatialAudio->Attenuation.bAttenuate=true;
    SpatialAudio->Attenuation.bSpatialize=true;
    SpatialAudio->Attenuation.AttenuationShapeExtents=FVector(300,0,0);
    SpatialAudio->Attenuation.FalloffDistance=5500.f;
    for(int32 I=0;I<3;++I)ShotSounds.Add(Art<USoundBase>(FString::Printf(TEXT("/Game/ContractArt/Audio/S_%s.S_%s"),Names[I],Names[I])));
    for(int32 I=0;I<4;++I)StepSounds.Add(Art<USoundBase>(FString::Printf(TEXT("/Game/ContractArt/Audio/S_Step%d.S_Step%d"),I,I)));
    ReloadSound=Art<USoundBase>(TEXT("/Game/ContractArt/Audio/S_Reload.S_Reload"));
    HitSound=Art<USoundBase>(TEXT("/Game/ContractArt/Audio/S_Hit.S_Hit"));
    RefreshModels();
    OnRep_Team();
    LastObservedAmmo=Ammo;PredictedAmmo=Ammo;
}
void AContractCharacter::RefreshModels() {
    const int I=FMath::Clamp<int32>(WeaponIndex,0,2);
    UStaticMesh* GunMesh=Art<UStaticMesh>(FString::Printf(TEXT("/Game/ContractArt/Weapons/SM_%s.SM_%s"),Names[I],Names[I]));
    const bool bMesh=GunMesh!=nullptr;
    if(!GunMesh)GunMesh=Art<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* FP=bMesh?Art<UStaticMesh>(FString::Printf(TEXT("/Game/ContractArt/Weapons/SM_%sFP.SM_%sFP"),Names[I],Names[I])):nullptr;
    ViewWeapon->SetStaticMesh(FP?FP:GunMesh);
    WorldWeapon->SetStaticMesh(GunMesh);
    ViewWeapon->SetRelativeScale3D(bMesh?FVector(1):FVector(I==0?.26f:I==1?.46f:.68f,.055f,.082f));
    WorldWeapon->SetRelativeScale3D(ViewWeapon->GetRelativeScale3D());
    // Authored origin is the grip, +X is downrange, +Z up, in centimetres.
    ViewRest=FVector(I==0?31.f:24.f,I==0?10.f:15.f,I==0?-17.f:-19.f);
    ViewWeapon->SetRelativeLocation(ViewRest);
    Flash->SetRelativeLocation(FVector(I==0?21.f:I==1?40.f:60.f,0,5));
}
void AContractCharacter::OnRep_Team(){
    UMaterialInterface* M=Art<UMaterialInterface>(Team==0?TEXT("/Game/ContractArt/Materials/M_TeamBlue.M_TeamBlue"):TEXT("/Game/ContractArt/Materials/M_TeamOrange.M_TeamOrange"));
    if(M) for(UStaticMeshComponent* P:BodyParts)P->SetMaterial(0,M);
}
void AContractCharacter::SetTeam(int32 NewTeam){Team=FMath::Clamp(NewTeam,0,1);OnRep_Team();ForceNetUpdate();}
void AContractCharacter::RefreshBody(bool bCrouched){
    // Same visible components provide their query collision. Crouch compresses
    // the limb volumes at the same time as the rendered limbs.
    for(int32 I=0;I<BodyParts.Num();++I){
        FVector L=BodyLocations[I],S=BodyScales[I];
        if(bCrouched){L.Z*=.59f; S.Z*=I==1?1.f:.58f;}
        BodyParts[I]->SetRelativeLocation(L);
        BodyParts[I]->SetRelativeScale3D(S);
    }
}
void AContractCharacter::OnStartCrouch(float A,float B){Super::OnStartCrouch(A,B);RefreshBody(true);}
void AContractCharacter::OnEndCrouch(float A,float B){Super::OnEndCrouch(A,B);RefreshBody(false);}
void AContractCharacter::OnRep_Weapon(){RefreshModels();PredictedAmmo=Spec(WeaponIndex).magazine;LastObservedAmmo=-1;LocalBurst=0;NextLocalShot=GetWorld()->GetTimeSeconds()+.2f;}
void AContractCharacter::OnRep_Health(){
    if(!IsAlive()){
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        for(UStaticMeshComponent* P:BodyParts){P->SetCollisionEnabled(ECollisionEnabled::NoCollision);P->SetVisibility(false);}
        ViewWeapon->SetVisibility(false);WorldWeapon->SetVisibility(false);
        GetCharacterMovement()->DisableMovement();
        bTrigger=false;Flash->SetIntensity(0.f);
    }
}
void AContractCharacter::SetFrozen(bool bNew){
    bFrozen=bNew;
    if(bNew){GetCharacterMovement()->StopMovementImmediately();GetCharacterMovement()->DisableMovement();bTrigger=false;}
    else if(IsAlive()){GetCharacterMovement()->SetMovementMode(MOVE_Walking);}
    ForceNetUpdate();
}
bool AContractCharacter::CanAct() const {return IsAlive()&&!bFrozen;}
FString AContractCharacter::WeaponLabel() const{return Names[FMath::Min<uint8>(WeaponIndex,2)];}
float AContractCharacter::CurrentSpread() const{
    return ContractWeapon::Spread(Spec(WeaponIndex),GetVelocity().Size2D()/550.f,GetCharacterMovement()->IsFalling(),LocalBurst);
}
void AContractCharacter::SetupPlayerInputComponent(UInputComponent* I){
    Super::SetupPlayerInputComponent(I);
    I->BindAxis(TEXT("MoveForward"),this,&AContractCharacter::MoveForward);
    I->BindAxis(TEXT("MoveRight"),this,&AContractCharacter::MoveRight);
    I->BindAxis(TEXT("Turn"),this,&AContractCharacter::Turn);
    I->BindAxis(TEXT("LookUp"),this,&AContractCharacter::Look);
    I->BindAction(TEXT("Jump"),IE_Pressed,this,&AContractCharacter::JumpPress);
    I->BindAction(TEXT("Jump"),IE_Released,this,&AContractCharacter::JumpRelease);
    I->BindAction(TEXT("Walk"),IE_Pressed,this,&AContractCharacter::WalkPress);
    I->BindAction(TEXT("Walk"),IE_Released,this,&AContractCharacter::WalkRelease);
    I->BindAction(TEXT("Crouch"),IE_Pressed,this,&AContractCharacter::CrouchPress);
    I->BindAction(TEXT("Crouch"),IE_Released,this,&AContractCharacter::CrouchRelease);
    I->BindAction(TEXT("Fire"),IE_Pressed,this,&AContractCharacter::FirePress);
    I->BindAction(TEXT("Fire"),IE_Released,this,&AContractCharacter::FireRelease);
    I->BindAction(TEXT("Reload"),IE_Pressed,this,&AContractCharacter::ReloadPress);
    I->BindAction(TEXT("Pistol"),IE_Pressed,this,&AContractCharacter::SelectPistol);
    I->BindAction(TEXT("SMG"),IE_Pressed,this,&AContractCharacter::SelectSMG);
    I->BindAction(TEXT("Rifle"),IE_Pressed,this,&AContractCharacter::SelectRifle);
    I->BindAction(TEXT("PracticeReset"),IE_Pressed,this,&AContractCharacter::PracticeReset);
}
void AContractCharacter::MoveForward(float V){if(CanAct()&&Controller)AddMovementInput(FRotator(0,Controller->GetControlRotation().Yaw,0).Vector(),V);}
void AContractCharacter::MoveRight(float V){if(CanAct()&&Controller)AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),V);}
void AContractCharacter::Turn(float V){AddControllerYawInput(V*MouseSensitivity);}
void AContractCharacter::Look(float V){AddControllerPitchInput(V*MouseSensitivity);}
void AContractCharacter::JumpPress(){
    if(!CanAct())return;
    // One press or scroll detent queues only one jump; held space never auto-hops.
    bJumpHeld=true;JumpBufferedUntil=GetWorld()->GetTimeSeconds()+.09f;
    if(GetCharacterMovement()->IsMovingOnGround()){Jump();JumpBufferedUntil=-1.f;}
}
void AContractCharacter::JumpRelease(){bJumpHeld=false;/* Consume next physics tick even for a scroll detent. */}
void AContractCharacter::WalkPress(){CastChecked<UContractMovement>(GetCharacterMovement())->bWalkRequested=true;}
void AContractCharacter::WalkRelease(){CastChecked<UContractMovement>(GetCharacterMovement())->bWalkRequested=false;}
void AContractCharacter::CrouchPress(){if(CanAct())Crouch();}
void AContractCharacter::CrouchRelease(){UnCrouch();}
void AContractCharacter::Landed(const FHitResult& Hit){
    Super::Landed(Hit);
    // The local Tick consumes the buffered input after CMC enters walking.
}
void AContractCharacter::FirePress(){bTrigger=true;bLocalDry=false;LocalFire();if(!Spec(WeaponIndex).automatic)bTrigger=false;}
void AContractCharacter::FireRelease(){bTrigger=false;}
void AContractCharacter::SelectPistol(){Select(0);}
void AContractCharacter::SelectSMG(){Select(1);}
void AContractCharacter::SelectRifle(){Select(2);}
void AContractCharacter::Select(uint8 I){if(IsAlive()){bTrigger=false;ServerSelect(I);}}
void AContractCharacter::ReloadPress(){if(CanAct()){bTrigger=false;ServerReload();}}
void AContractCharacter::PracticeReset(){ServerPracticeReset();}
void AContractCharacter::ServerPracticeReset_Implementation(){
    if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>();GM&&GM->IsPractice())ResetForPractice();
}
void AContractCharacter::ResetForPractice(){
    GetCharacterMovement()->StopMovementImmediately();
    Health=100;const auto S=Spec(WeaponIndex);Ammo=S.magazine;Reserve=S.reserve;
    GetWorldTimerManager().ClearTimer(ReloadTimer);bReloading=false;
    if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>()){
        if(auto* Start=GM->ChoosePlayerStart(Controller)){
            SetActorLocationAndRotation(Start->GetActorLocation(),Start->GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
            if(Controller)Controller->SetControlRotation(Start->GetActorRotation());
        }
    }
    PeakSpeed=0;HopCount=0;ForceNetUpdate();
}
void AContractCharacter::Tick(float Dt){
    Super::Tick(Dt);
    if(!IsAlive())return;
    const float Now=GetWorld()->GetTimeSeconds();
    const float Speed=GetVelocity().Size2D();
    const bool Ground=GetCharacterMovement()->IsMovingOnGround();
    View->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    if(IsLocallyControlled()){
        PeakSpeed=FMath::Max(PeakSpeed,Speed);
        if(!Ground&&bLastGround)++HopCount;
        bLastGround=Ground;
        if(bPressedJump&&!Ground)StopJumping();
        if(JumpBufferedUntil>=0&&Ground&&Now<=JumpBufferedUntil){JumpBufferedUntil=-1;Jump();}
        if(Ammo!=LastObservedAmmo){PredictedAmmo=Ammo;LastObservedAmmo=Ammo;bLocalDry=false;}
        if(bTrigger&&Spec(WeaponIndex).automatic)LocalFire();
        if(Now-LastLocalShot>.23f)LocalBurst=0;
        LocalKick=FMath::FInterpTo(LocalKick,0.f,Dt,Spec(WeaponIndex).recovery);
        ShotFade=FMath::Max(0.f,ShotFade-Dt);
        Flash->SetIntensity(ShotFade>0?5500.f:0.f);
        ViewBob+=Dt*FMath::Clamp(Speed/550.f,0.f,1.f)*13.f;
        const float BobScale=Ground?FMath::Clamp(Speed/550.f,0.f,1.f):0.f;
        FVector Offset(-LocalKick*1.8f,FMath::Sin(ViewBob*.5f)*BobScale*.9f,FMath::Cos(ViewBob)*BobScale*.65f);
        if(bReloading)Offset+=FVector(-4,2,-16);
        ViewWeapon->SetRelativeLocation(FMath::VInterpTo(ViewWeapon->GetRelativeLocation(),ViewRest+Offset,Dt,25.f));
        ViewWeapon->SetRelativeRotation(FRotator(LocalKick*1.1f+(bReloading?-24.f:0.f),0,FMath::Sin(ViewBob*.5f)*BobScale*.6f));
    }
    // Both local and replicated pawns emit location-based footsteps. Quiet walk/crouch
    // trades speed for less audible information; no fake UI wall markers.
    if(Ground&&Speed>45.f&&CanAct()){
        StepDistance+=Speed*Dt;
        const float Stride=bIsCrouched?175.f:Speed<220?125.f:170.f;
        if(StepDistance>Stride){
            StepDistance=0;
            if(StepSounds.IsValidIndex(StepIndex%4)&&StepSounds[StepIndex%4]){
                const float Volume=bIsCrouched?.11f:Speed<225?.18f:.63f;
                UGameplayStatics::PlaySoundAtLocation(this,StepSounds[StepIndex%4],GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),Volume,.94f+(StepIndex%3)*.06f,0.f,SpatialAudio);
            }
            ++StepIndex;
        }
    }else StepDistance=0;
    // Limbs are debug stand-ins and share their actual visibility trace geometry.
    // A later skeletal asset must pass the hitbox audit before replacing them.
}
void AContractCharacter::LocalFire(){
    if(!CanAct()||bReloading||!Controller||bLocalDry)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto S=Spec(WeaponIndex);
    if(Now<NextLocalShot)return;
    if(PredictedAmmo<=0){bLocalDry=true;return;}
    NextLocalShot=Now+ContractWeapon::Interval(S);
    if(Now-LastLocalShot>.23f)LocalBurst=0;
    LastLocalShot=Now;++LocalBurst;
    --PredictedAmmo;
    const FVector Aim=Controller->GetControlRotation().Vector();
    ServerFire(FVector_NetQuantizeNormal(Aim));
    // Immediate local kick and audio; the server independently validates/damages.
    PlayShot(true);
    LocalKick=FMath::Min(3.f,LocalKick+.85f);ShotFade=.035f;
    if(auto* PC=Cast<APlayerController>(Controller)){
        FRotator R=PC->GetControlRotation();
        R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)+S.kickPitch*(1.f+FMath::Min(LocalBurst,12)*.037f),-85.f,85.f);
        R.Yaw+=ContractWeapon::Yaw(S,LocalBurst);
        PC->SetControlRotation(R);
    }
}
void AContractCharacter::PlayShot(bool bFirstPerson){
    if(ShotSounds.IsValidIndex(WeaponIndex)&&ShotSounds[WeaponIndex]){
        if(bFirstPerson)UGameplayStatics::PlaySound2D(this,ShotSounds[WeaponIndex],.75f,1.f);
        else UGameplayStatics::PlaySoundAtLocation(this,ShotSounds[WeaponIndex],GetActorLocation()+FVector(0,0,50),.9f,1.f,0.f,SpatialAudio);
    }
}
void AContractCharacter::ServerFire_Implementation(FVector_NetQuantizeNormal Aim){
    if(!CanAct()||!Controller||bReloading||Ammo<=0)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const auto S=Spec(WeaponIndex);
    if(Now+.003f<NextServerShot)return;
    const FVector Trusted=Controller->GetControlRotation().Vector();
    const FVector Direction=FVector(Aim).GetSafeNormal();
    if(Direction.IsNearlyZero()||FVector::DotProduct(Trusted,Direction)<.94f)return;
    NextServerShot=Now+ContractWeapon::Interval(S)*.93f;
    if(Now-LastServerShot>.23f)ServerBurst=0;
    LastServerShot=Now;
    --Ammo;
    const float Spread=ContractWeapon::Spread(S,GetVelocity().Size2D()/550.f,GetCharacterMovement()->IsFalling(),ServerBurst++);
    const FVector From=GetPawnViewLocation();
    const FVector To=From+FMath::VRandCone(Direction,FMath::DegreesToRadians(Spread))*15000.f;
    FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(ContractShot),false,this);
    const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Params);
    if(bHit&&Hit.GetActor()){
        bool bAllowed=true;bool bHead=Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
        if(auto* Victim=Cast<AContractCharacter>(Hit.GetActor())){
            if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())
                bAllowed=GM->CanDamage(Controller,Victim->GetController());
        }
        if(bAllowed){
            const float Amount=ContractWeapon::Damage(S,bHead,FVector::Distance(From,Hit.ImpactPoint));
            FPointDamageEvent Event(Amount,Hit,Direction,UDamageType::StaticClass());
            float Applied=Hit.GetActor()->TakeDamage(Amount,Event,Controller,this);
            if(Applied>0){
                ++ConfirmedHits;
                auto* Victim=Cast<AContractCharacter>(Hit.GetActor());
                const bool bKill=Victim&&!Victim->IsAlive();
                if(bKill)++ConfirmedKills;
                ClientHit(bKill,bHead);
            }
        }
    }
    MulticastShot(FVector_NetQuantize(bHit?FVector(Hit.ImpactPoint):To),bHit);
    ForceNetUpdate();
}
void AContractCharacter::MulticastShot_Implementation(FVector_NetQuantize End,bool bHit){
    if(GetNetMode()==NM_DedicatedServer)return;
    if(!IsLocallyControlled())PlayShot(false);
    // Short debug tracer and impact marker are deliberate first-pass feedback.
    const FVector Start=GetPawnViewLocation()+GetActorForwardVector()*45.f;
    DrawDebugLine(GetWorld(),Start,FVector(End),FColor(255,201,110),false,.045f,0,.7f);
    if(bHit)DrawDebugPoint(GetWorld(),FVector(End),5.f,FColor(255,221,150),false,.18f);
}
void AContractCharacter::ClientHit_Implementation(bool bKill,bool bHead){
    LastDamageFeedback=GetWorld()->GetTimeSeconds();
    if(HitSound)UGameplayStatics::PlaySound2D(this,HitSound,bKill?.65f:.32f,bHead?1.15f:1.f);
}
void AContractCharacter::ServerReload_Implementation(){
    if(!CanAct()||bReloading||Ammo>=Spec(WeaponIndex).magazine||Reserve<=0)return;
    bReloading=true;MulticastReload();
    GetWorldTimerManager().SetTimer(ReloadTimer,this,&AContractCharacter::FinishReload,Spec(WeaponIndex).reload,false);
    ForceNetUpdate();
}
void AContractCharacter::FinishReload(){
    if(!IsAlive()){bReloading=false;return;}
    const int32 Add=FMath::Min(Spec(WeaponIndex).magazine-Ammo,Reserve);
    Ammo+=Add;Reserve-=Add;bReloading=false;ForceNetUpdate();
}
void AContractCharacter::MulticastReload_Implementation(){
    if(ReloadSound&&GetNetMode()!=NM_DedicatedServer){
        if(IsLocallyControlled())UGameplayStatics::PlaySound2D(this,ReloadSound,.7f);
        else UGameplayStatics::PlaySoundAtLocation(this,ReloadSound,GetActorLocation(),.55f,1.f,0.f,SpatialAudio);
    }
}
void AContractCharacter::ServerSelect_Implementation(uint8 I){
    if(!IsAlive()||I>2||I==WeaponIndex)return;
    // Prototype loadout selector: only in the movement lab or before a live round.
    auto* GS=GetWorld()->GetGameState<AContractState>();
    if(GS&&GS->Phase==EContractPhase::Live)return;
    if(auto* PS=GetPlayerState<AContractPlayerState>())PS->PreferredWeapon=I;
    ApplyRoundWeapon(I);
}
void AContractCharacter::ApplyRoundWeapon(uint8 I){
    if(!HasAuthority()||I>2)return;
    GetWorldTimerManager().ClearTimer(ReloadTimer);
    WeaponIndex=I;const auto S=Spec(I);Ammo=S.magazine;Reserve=S.reserve;bReloading=false;ServerBurst=0;
    NextServerShot=GetWorld()->GetTimeSeconds()+.2f;
    OnRep_Weapon();ForceNetUpdate();
}
float AContractCharacter::TakeDamage(float Amount,const FDamageEvent& Event,AController* DamageInstigator,AActor* Causer){
    if(!HasAuthority()||!CanAct()||Amount<=0)return 0;
    const float Actual=FMath::Min(Health,Amount);
    Health-=Actual;
    if(!IsAlive()){
        OnRep_Health();
        if(auto* GM=GetWorld()->GetAuthGameMode<AContractGameMode>())GM->OnEliminated(this,DamageInstigator);
    }
    ForceNetUpdate();return Actual;
}
void AContractCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContractCharacter,Health);DOREPLIFETIME(AContractCharacter,WeaponIndex);
    DOREPLIFETIME(AContractCharacter,Ammo); DOREPLIFETIME(AContractCharacter,Reserve);
    DOREPLIFETIME(AContractCharacter,bReloading);DOREPLIFETIME(AContractCharacter,bFrozen);
    DOREPLIFETIME(AContractCharacter,Team);DOREPLIFETIME(AContractCharacter,ConfirmedHits);
    DOREPLIFETIME(AContractCharacter,ConfirmedKills);
}
