// Scripted self-test for the range. Uses the same calls as the keys, records real
// measurements, and saves screenshots for a person to review.
#include "OperatorRange.h"
#if !UE_BUILD_SHIPPING
#include "OperatorArmory.h"
#include "OperatorAudio.h"
#include "OperatorAnim.h"
#include "OperatorCharacter.h"
#include "OperatorFit.h"
#include "OperatorGrenade.h"
#include "OperatorGun.h"
#include "OperatorWeaponData.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

void AOperatorController::Expect(bool bOk,const FString& What){
    (bOk?CheckPass:CheckFail)++;
    if(bOk)UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK pass %s"),*What)
    else UE_LOG(LogTemp,Error,TEXT("OPERATOR_CHECK FAIL %s"),*What);
}
void AOperatorController::Shoot(const TCHAR* Name){
    // A minimised window has no picture to copy, and asking for one stops the game.
    const auto Window=GEngine&&GEngine->GameViewport?GEngine->GameViewport->GetWindow():nullptr;
    if(Window&&Window->IsWindowMinimized()){UE_LOG(LogTemp,Warning,TEXT("OPERATOR picture %s skipped, the window is minimised"),Name);return;}
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(CheckFolder,FString(Name)+TEXT(".png")),false,false);
}

/** Hit volumes against the drawn body, front and side, in the pose of the moment. The plain mannequin volumes are measured too, for comparison. */
static void CheckFit(TFunctionRef<void(bool,const FString&)> Say,AOperatorCharacter* Who,const TCHAR* Pose,const FString& Folder){
    if(!Who){Say(false,TEXT("someone to measure"));return;}
    auto* Plain=LoadObject<UPhysicsAsset>(nullptr,TEXT("/Game/Characters/Mannequins/Rigs/PA_Mannequin.PA_Mannequin"));
    for(int32 I=0;I<2;++I){
        const TCHAR* Way=I?TEXT("side"):TEXT("front");const FVector To=I?Who->GetActorRightVector():-Who->GetActorForwardVector();
        const auto Old=OperatorFit::Outline(*Who,To,Plain),New=OperatorFit::Outline(*Who,To,nullptr,FPaths::Combine(Folder,FString::Printf(TEXT("fit-%s-%s.bmp"),Pose,Way)));
        Say(New.Cells>1500&&New.Missed<.04f&&New.Extra<.10f,FString::Printf(TEXT("hit volumes, %s from the %s: %.1f%% of the body missed, %.1f%% extra (plain mannequin volumes %.1f%% and %.1f%%)"),Pose,Way,New.Missed*100,New.Extra*100,Old.Missed*100,Old.Extra*100));
    }
}

void AOperatorController::RunCheck(float Dt){
    const float Now=GetWorld()->GetTimeSeconds();
    // -OperatorGuns=<folder> photographs every gun in the shop, in your own hands and on someone else.
    if(static FString Guns;CheckStep==-1&&FParse::Value(FCommandLine::Get(),TEXT("OperatorGuns="),Guns)){
        static int32 Step=0;static float At=3;static TWeakObjectPtr<ACameraActor> Cam;auto* C=Cast<AOperatorCharacter>(GetPawn());auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>();
        if(!C||!R||Now<At)return;
        CheckFolder=Guns;C->DisableInput(this);bHelp=false;const int32 I=Step/4;if(I>=OperatorArmory::Guns+2){CheckStep=-2;ConsoleCommand(TEXT("quit"));return;}
        auto* D=R->Dummy(0);const FString Name=I<OperatorArmory::Guns?FString::Printf(TEXT("%02d-%s"),I,*OperatorArmory::Gun(uint8(I))->DisplayName.ToString()):FString(I==OperatorArmory::Guns?TEXT("98-knife"):TEXT("99-shop"));
        if(I==OperatorArmory::Guns+1){if(Step%4==0){SetViewTarget(C);bShopOpen=true;At=Now+.4f;}else if(Step%4==1){Shoot(*Name);At=Now+.4f;}++Step;return;}
        if(Step%4==0){SetViewTarget(C);C->TeleportTo(FVector(-1500,0,95),FRotator::ZeroRotator,false,true);SetControlRotation(FRotator::ZeroRotator);const bool Side=OperatorArmory::SlotOf(uint8(I))==1;
            for(auto* W:{C,D})W->Gun->Give(Side?OperatorArmory::None:uint8(I),Side?uint8(I):OperatorArmory::Glock);if(I==OperatorArmory::Guns)for(auto* W:{C,D})W->Gun->Give(OperatorArmory::Ak,OperatorArmory::Glock);if(I==OperatorArmory::Guns)for(auto* W:{C,D})W->Gun->Swap(2);At=Now+1.1f;}
        else if(Step%4==1){Shoot(*(Name+TEXT("-own")));At=Now+.15f;}
        else if(Step%4==2){if(!Cam.IsValid())Cam=GetWorld()->SpawnActor<ACameraActor>();const FVector P=D->GetActorLocation(),F=D->GetActorForwardVector(),S=D->GetActorRightVector();
            const FVector From=P+F*110+S*170+FVector(0,0,45);Cam->SetActorLocationAndRotation(From,(P+F*20+FVector(0,0,35)-From).Rotation());SetViewTarget(Cam.Get());At=Now+.25f;}
        else{Shoot(*(Name+TEXT("-other")));At=Now+.15f;}
        ++Step;return;
    }
    // -OperatorReloads=<folder> follows the reload of several guns, in your own hands and on someone else.
    if(static FString Film;CheckStep==-1&&FParse::Value(FCommandLine::Get(),TEXT("OperatorReloads="),Film)){
        static int32 Step=0;static float At=3,Began=0;static TWeakObjectPtr<ACameraActor> Cam;auto* C=Cast<AOperatorCharacter>(GetPawn());auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>();
        if(!C||!R||Now<At)return;
        using namespace OperatorArmory;static const uint8 Which[]={Glock,Usp,Deagle,Mac10,Ump,Mp5,P90,G36c,Ak,M4,Fal,M249,Scout,Revolver};constexpr int32 Shots=7;static const float Parts[]={.10f,.20f,.26f,.42f,.475f,.60f,.71f};
        const int32 Turn=Step/(Shots+1),K=Step%(Shots+1),I=Turn/2;const bool Other=Turn%2==1;if(I>=UE_ARRAY_COUNT(Which)){CheckStep=-2;ConsoleCommand(TEXT("quit"));return;}
        if(static FString Pick;(FParse::Value(FCommandLine::Get(),TEXT("OperatorPick="),Pick,false))&&!(TEXT(",")+Pick+TEXT(",")).Contains(FString::Printf(TEXT(",%d,"),I))){Step+=Shots+1;return;}
        CheckFolder=Film;C->DisableInput(this);bHelp=false;auto* D=R->Dummy(0);auto* W=Other?D:C;if(Other&&I!=9&&I!=0&&I!=13){Step+=Shots+1;return;}   // Two are enough from outside.
        if(K==0){
            if(GetHUD())GetHUD()->bShowHUD=false;C->TeleportTo(FVector(-1500,0,95),FRotator::ZeroRotator,false,true);SetControlRotation(FRotator::ZeroRotator);if(!Other)SetViewTarget(C);
            const bool Side=SlotOf(Which[I])==1;static bool Ready=false;if(!Ready){W->Gun->Give(Side?None:Which[I],Side?Which[I]:Glock);Ready=true;At=Now+1.f;return;}Ready=false;
            if(Other){if(!Cam.IsValid())Cam=GetWorld()->SpawnActor<ACameraActor>();const FVector P=D->GetActorLocation(),F=D->GetActorForwardVector(),S=D->GetActorRightVector();const FVector From=P+F*120-S*130+FVector(0,0,45);Cam->SetActorLocationAndRotation(From,(P+F*20+FVector(0,0,35)-From).Rotation());SetViewTarget(Cam.Get());}
            W->Gun->SpendForCheck();W->Gun->Reload();Began=Now;
        }else Shoot(*FString::Printf(TEXT("%02d-%s-%s-%d"),I,*Gun(Which[I])->DisplayName.ToString(),Other?TEXT("other"):TEXT("own"),K-1));
        ++Step;At=Step%(Shots+1)?Began+Gun(Which[I])->ReloadTime*Parts[K]:Now+.5f;return;
    }
    // -OperatorHands=<folder> measures every reload and change of guns as the player sees them: how near the left hand comes to the
    // crosshair, how long the magazine can be seen off the gun (a pistol's has to be), and whether one gun turns into another in plain view.
    if(static FString Hands;CheckStep==-1&&FParse::Value(FCommandLine::Get(),TEXT("OperatorHands="),Hands)){
        static int32 I=0,Stage=0,Frames=0,Again=0;static float At=3,Slow=0,Began=0,Gap=0,GapAt=0,Seen=0,Last=0,Edge=0;static const UStaticMesh* Was=nullptr;using namespace OperatorArmory;
        auto* C=Cast<AOperatorCharacter>(GetPawn());if(!C||!GetWorld()->GetAuthGameMode<AOperatorRange>()||Now<At)return;
        CheckFolder=Hands;C->DisableInput(this);bHelp=false;
        if(I>=Guns){CheckStep=-2;UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),CheckPass,CheckFail);ConsoleCommand(TEXT("quit"));return;}
        if(static FString Pick;Stage==0&&FParse::Value(FCommandLine::Get(),TEXT("OperatorPick="),Pick,false)&&!(TEXT(",")+Pick+TEXT(",")).Contains(FString::Printf(TEXT(",%d,"),I))){++I;return;}
        const auto* W=Gun(uint8(I));const bool Side=SlotOf(uint8(I))==1;const FTransform Eye=C->Camera->GetComponentTransform();
        const float Wide=FMath::Tan(FMath::DegreesToRadians(C->GunFov*.5f)),High=Wide*9/16;
        // How far below the picture the gun is, in picture heights. Its muzzle and its grip both count.
        auto Under=[&]{float Top=-9;for(const FVector& P:{C->ArmsGun->GetSocketLocation(TEXT("Muzzle")),C->ArmsGun->GetComponentLocation()}){const FVector L=Eye.InverseTransformPosition(P);if(L.X>1)Top=FMath::Max(Top,float(L.Z/L.X)/High);}return -1-Top;};
        if(Stage==0){SetViewTarget(C);C->TeleportTo(FVector(-1500,0,95),FRotator::ZeroRotator,false,true);SetControlRotation(FRotator::ZeroRotator);C->Gun->Give(Side?None:uint8(I),Side?uint8(I):Glock);Stage=1;At=Now+1.1f;return;}
        if(Stage==1){C->Gun->SpendForCheck();C->Gun->Reload();Began=Last=Now;Gap=99;Seen=0;Frames=0;Stage=2;return;}
        if(Stage==2){
            const float T=(Now-Began)/W->ReloadTime;++Frames;
            for(const TCHAR* Bone:{TEXT("hand_l"),TEXT("thumb_02_l"),TEXT("thumb_03_l"),TEXT("index_01_l"),TEXT("index_02_l"),TEXT("index_03_l"),TEXT("middle_01_l"),TEXT("middle_02_l"),TEXT("middle_03_l"),TEXT("ring_01_l"),TEXT("ring_02_l"),TEXT("pinky_01_l"),TEXT("pinky_02_l")}){
                const FVector L=Eye.InverseTransformPosition(C->Arms->GetBoneLocation(FName(Bone)));if(L.X<2)continue;
                const float Off=float(FVector2D(L.Y,L.Z).Size())-(FCString::Strstr(Bone,TEXT("0"))?1.6f:4.f);if(Off<Gap){Gap=Off;GapAt=T;}
            }
            bool Shown=false;const FVector Move=W->MagMove(T,Shown);
            if(W->MagazineModel&&Shown&&Move.Size()>2){const FVector L=Eye.InverseTransformPosition(C->ArmsGun->GetComponentTransform().TransformPosition(W->Seat+Move+W->MagazineModel->GetBoundingBox().GetCenter()+W->MagWay*W->MagazineModel->GetBoundingBox().GetExtent().Z*.5f));if(L.X>2&&FMath::Abs(L.Y/L.X)<Wide*.97f&&FMath::Abs(L.Z/L.X)<High*.95f)Seen+=Now-Last;}
            Last=Now;if(T<1.02f)return;
            Expect(Gap>1,FString::Printf(TEXT("%s reload: the left hand stays %.1f cm clear of the line of sight, nearest at %.0f %%"),*W->DisplayName.ToString(),Gap,GapAt*100));
            if(W->MagazineModel)Expect(Seen>.12f||!Side,FString::Printf(TEXT("%s reload: the magazine is in view off the gun for %.2f s (%d frames)"),*W->DisplayName.ToString(),Seen,Frames));
            Was=C->ShownModel();C->Gun->Swap(Side?2:1);Began=Last=Now;Slow=0;Edge=Under();Stage=3;return;
        }
        Slow=FMath::Max(Slow,Now-Last);Last=Now;
        if(C->ShownModel()!=Was&&Slow>.03f&&Again<8){++Again;C->Gun->Swap(Side?1:0);Stage=4;At=Now+1.2f;return;}   // The computer was busy and skipped the moment itself. Once more.
        if(Stage==4){Was=C->ShownModel();C->Gun->Swap(Side?2:1);Began=Last=Now;Slow=0;Edge=Under();Stage=3;return;}
        if(C->ShownModel()!=Was){   // The very frame in which the other one appears. Either side of it has to be out of sight.
            Expect(Edge>0&&Under()>0,FString::Printf(TEXT("%s put away: %.2f and the next one %.2f half pictures below the edge when they change places, after %.0f ms"),*W->DisplayName.ToString(),Edge,Under(),(Now-Began)*1000));
            Stage=Again=0;++I;At=Now+.1f;return;}
        Edge=Under();if(Now-Began>1.5f){Expect(false,FString::Printf(TEXT("%s was never put away"),*W->DisplayName.ToString()));Stage=0;++I;}
        return;
    }
    // -OperatorBolts=<folder> catches the moving parts: just after a shot, in slow motion, and with nothing left.
    if(static FString Film;CheckStep==-1&&FParse::Value(FCommandLine::Get(),TEXT("OperatorBolts="),Film)){
        static int32 Step=0;static float At=3,Fired=0;static TWeakObjectPtr<ACameraActor> Cam;auto* C=Cast<AOperatorCharacter>(GetPawn());auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>();
        if(!C||!R||Now<At)return;
        using namespace OperatorArmory;static const uint8 Which[]={Glock,Usp,P250,Deagle,Revolver,Mac10,G36c,Ak,M4,Fal,Scout};constexpr int32 Each=8;
        const int32 I=Step/Each,K=Step%Each;if(I>=UE_ARRAY_COUNT(Which)){CheckStep=-2;ConsoleCommand(TEXT("quit"));return;}
        CheckFolder=Film;C->DisableInput(this);bHelp=false;if(GetHUD())GetHUD()->bShowHUD=false;const auto* W=Gun(Which[I]);const bool Side=SlotOf(Which[I])==1,Turn=W->BoltKind==EOperatorBolt::Turn;
        auto Snap=[&](const TCHAR* What){Shoot(*FString::Printf(TEXT("%02d-%s-%s"),I,*W->DisplayName.ToString(),What));};auto Slow=[&](float Rate){UGameplayStatics::SetGlobalTimeDilation(this,Rate);};
        auto Beside=[&]{if(!Cam.IsValid())Cam=GetWorld()->SpawnActor<ACameraActor>();const FVector P=C->GetActorLocation(),F=C->GetActorForwardVector(),S=C->GetActorRightVector();const FVector From=P+F*62+S*62+FVector(0,0,66);Cam->SetActorLocationAndRotation(From,(P+F*42+S*8+FVector(0,0,52)-From).Rotation());SetViewTarget(Cam.Get());};
        switch(K){
        case 0:Slow(1);SetViewTarget(C);C->TeleportTo(FVector(-1500,0,95),FRotator::ZeroRotator,false,true);SetControlRotation(FRotator::ZeroRotator);C->Gun->Give(Side?None:Which[I],Side?Which[I]:Glock);At=Now+1.f;break;
        case 1:Slow(.04f);C->Gun->Press();C->Gun->Release();Fired=Now;At=Now+(Turn?.46f:.022f);break;
        case 2:Snap(TEXT("shot"));At=Now+.004f;break;
        case 3:Slow(1);At=Now+1.3f;break;
        case 4:C->Gun->SpendForCheck(0);At=Now+.25f;break;
        case 5:Snap(TEXT("empty"));At=Now+.1f;break;
        case 6:Beside();At=Now+.3f;break;
        case 7:Snap(TEXT("side"));At=Now+.1f;break;
        }
        ++Step;return;
    }
    // -OperatorNades=<folder> throws one of each at the range, checks what it does and photographs it.
    if(static FString Nades;CheckStep==-1&&FParse::Value(FCommandLine::Get(),TEXT("OperatorNades="),Nades)){
        static int32 Step=0;static float At=5;static TWeakObjectPtr<AOperatorGrenade> G;auto* C=Cast<AOperatorCharacter>(GetPawn());auto* R=GetWorld()->GetAuthGameMode<AOperatorRange>();using N=AOperatorGrenade;
        if(!C||!R||Now<At)return;
        CheckFolder=Nades;C->DisableInput(this);bHelp=false;auto* D=R->Dummy(0);
        auto Go=[&](const FVector& To,float Pitch,float Yaw=0){C->TeleportTo(To,FRotator(0,Yaw,0),false,true);SetControlRotation(FRotator(Pitch,Yaw,0));};
        const FVector Home(-1500,0,95);auto Newest=[&]{G=nullptr;for(TActorIterator<N> It(GetWorld());It;++It)if(!G.IsValid()||It->Born>G->Born)G=*It;};
        auto Put=[&](uint8 Kind,const FVector& Where){G=N::Throw(C,Kind,FVector::ForwardVector);G->From=Where;G->Speed=FVector(0,0,-1);};
        switch(Step++){
        case 0:Go(Home,4);C->ReadyNade(N::Smoke);At=Now+.4f;break;
        case 1:Expect(C->NadeAim==N::Smoke,TEXT("smoke held ready"));Shoot(TEXT("01-aim"));At=Now+.3f;break;
        case 2:C->ThrowNade();At=Now+.3f;break;
        case 3:Newest();Expect(G.IsValid()&&G->Gone==0,TEXT("smoke in the air"));At=Now+4;break;
        case 4:Expect(G.IsValid()&&G->Gone>0,TEXT("smoke went off"));if(G.IsValid())Expect(N::Blocks(GetWorld(),C->Eye(),FVector(G->At)+(FVector(G->At)-C->Eye()).GetSafeNormal2D()*900+FVector(0,0,100))&&!N::Blocks(GetWorld(),C->Eye(),C->Eye()+FVector(0,3000,0)),TEXT("smoke blocks sight, only through it"));Shoot(TEXT("02-smoke"));At=Now+.3f;break;
        case 5:if(G.IsValid())Go(FVector(G->At)+FVector(-420,0,95),0);At=Now+.4f;break;
        case 6:Shoot(TEXT("03-smoke-close"));At=Now+.3f;break;
        case 7:if(G.IsValid())Go(FVector(G->At)+FVector(0,0,95),0);At=Now+.4f;break;
        case 8:Shoot(TEXT("04-smoke-inside"));At=Now+.3f;break;
        case 9:Go(Home+FVector(0,-700,0),-4,-20);C->ReadyNade(N::Fire);C->ThrowNade();At=Now+3;break;
        case 10:Newest();Expect(G.IsValid()&&G->Kind==N::Fire&&G->Gone>0,TEXT("fire lit"));Shoot(TEXT("05-fire"));At=Now+.3f;break;
        case 11:C->Health=100;if(G.IsValid())Go(FVector(G->At)+FVector(0,0,95),0);At=Now+1;break;
        case 12:Expect(C->Health<85&&C->Health>40,FString::Printf(TEXT("standing in fire for a second leaves %.0f"),C->Health));C->Health=100;Go(D->GetActorLocation()+FVector(-900,200,0),0,-12);D->Health=100;Put(N::Frag,D->GetActorLocation()+FVector(-160,0,-60));At=Now+1.74f;break;
        case 13:Shoot(TEXT("06-frag"));Expect(D->Health<75&&D->Health>0,FString::Printf(TEXT("frag nearby leaves %.0f"),D->Health));Expect(C->Health>=100,TEXT("frag out of reach is harmless"));At=Now+1;break;
        case 14:Go(Home,0);Put(N::Flash,Home+FVector(700,0,60));At=Now+1.7f;break;
        case 15:Expect(C->DazzleNow()>.9f,TEXT("flash in view blinds"));Shoot(TEXT("07-flash"));At=Now+2.6f;break;
        case 16:Shoot(TEXT("08-flash-fading"));At=Now+2;break;
        case 17:Expect(C->DazzleNow()<=0,TEXT("sight returns"));Go(Home,0,180);Put(N::Flash,Home+FVector(700,0,60));At=Now+1.7f;break;
        case 18:Expect(C->DazzlePower<.3f,TEXT("looking away saves you"));UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),CheckPass,CheckFail);CheckStep=-2;ConsoleCommand(TEXT("quit"));break;
        }
        return;
    }
    if(CheckStep==-1){
        FString Folder;
        if(!FParse::Value(FCommandLine::Get(),TEXT("OperatorCheck="),Folder)){CheckStep=-2;return;}
        CheckFolder=Folder;CheckStep=0;CheckAt=Now+4;return;
    }
    if(CheckStep<0)return;
    auto* C=Cast<AOperatorCharacter>(GetPawn());auto* Range=GetWorld()->GetAuthGameMode<AOperatorRange>();
    if(!C)return;
    // Someone may be using this computer. Real mouse and key input must not reach the test.
    if(!Hopping)C->DisableInput(this);bShowMouseCursor=true;
    auto Next=[&](float Wait){++CheckStep;CheckAt=Now+Wait;};
    auto Face=[&](const FVector& At){SetControlRotation((At-C->Eye()).Rotation());};
    auto Stand=[&](FVector At,float Yaw){C->TeleportTo(At,FRotator(0,Yaw,0),false,true);C->GetCharacterMovement()->Velocity=FVector::ZeroVector;SetControlRotation(FRotator(0,Yaw,0));};
    static TWeakObjectPtr<ACameraActor> Side;
    auto Film=[&](const FVector& From,const FVector& At){
        if(!Side.IsValid())Side=GetWorld()->SpawnActor<ACameraActor>();
        Side->SetActorLocationAndRotation(From,(At-From).Rotation());SetViewTarget(Side.Get());
    };
    AOperatorCharacter* D=nullptr;
    if(Range)D=Range->Dummy(0);
    else for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(!It->IsPlayerControlled()&&!It->GetPlayerState()&&(!D||FVector::Dist(It->GetActorLocation(),C->GetActorLocation())<FVector::Dist(D->GetActorLocation(),C->GetActorLocation())))D=*It;

    if(!Range){   // Remote client: prove that prediction and the server agree.
        if(!D||Now<CheckAt)return;
        const FVector Head=D->GetMesh()->GetBoneLocation(TEXT("head"));
        switch(CheckStep){
        case 0:Face(D->GetMesh()->GetBoneLocation(TEXT("spine_03")));CheckValue=C->Gun->Loaded();Next(1);break;
        case 1:Face(D->GetMesh()->GetBoneLocation(TEXT("spine_03")));CheckMark=D->Health;C->Gun->Press();C->Gun->Release();Expect(C->Gun->Loaded()==int32(CheckValue)-1,TEXT("client ammo drops at once"));Next(1);break;
        case 2:Expect(D->Health<CheckMark,FString::Printf(TEXT("server applied client hit health=%.1f"),D->Health));Expect(Now-C->HitAt<1.2f,TEXT("client received hit marker"));Expect(C->Gun->Loaded()==int32(CheckValue)-1,TEXT("ammo agrees after reply"));C->Gun->Reload();Next(3);break;
        case 3:Expect(C->Gun->Loaded()==C->Gun->Weapon()->Magazine&&!C->Gun->IsReloading(),TEXT("client reload replicated"));C->Gun->Swap(1);Next(1.2f);break;
        case 4:Expect(C->Gun->Weapon()->Grip==EOperatorGrip::Pistol,TEXT("client swap replicated"));Face(Head);C->Gun->Press();C->Gun->Release();Next(.5f);break;
        case 5:C->Gun->Swap(0);Next(1.4f);break;
        case 6:SetControlRotation(FRotator(20,0,0));CheckValue=C->Gun->Loaded();CheckMark=C->Gun->ShotsFired();C->Gun->Press();Next(1.2f);break;
        case 7:C->Gun->Release();Next(1);break;
        case 8:{const int32 Shown=C->Gun->ShotsFired()-int32(CheckMark),Spent=int32(CheckValue)-C->Gun->Loaded();
            Expect(Shown>=9&&Shown==Spent,FString::Printf(TEXT("full-auto burst: client showed %d, server spent %d"),Shown,Spent));Next(.1f);break;}
        case 9:SetControlRotation(FRotator(5,0,0));Expect(C->Nades[AOperatorGrenade::Flash]>0,TEXT("client knows its grenades"));C->ReadyNade(AOperatorGrenade::Flash);C->ThrowNade();Next(1.f);break;
        case 10:{AOperatorGrenade* G=nullptr;for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)G=*It;
            Expect(G&&FVector::Dist(G->GetActorLocation(),G->From)>200,TEXT("client sees its throw fly"));Next(1.6f);break;}
        case 11:Expect(C->DazzleAt>0&&C->DazzlePower>.3f,FString::Printf(TEXT("server's flash reached the client, power %.2f"),C->DazzlePower));Next(.1f);break;
        case 12:{   // Shots at someone running sideways, aimed at exactly what this screen shows.
            static int32 Shots=0,Hits=0;static float Mark=-1;static double Began=Now;
            if(Mark>=0){Hits+=C->HitAt>Mark;Mark=-1;C->Gun->Release();CheckAt=Now+.05f;break;}
            if(Shots>=16||Now-Began>45){
                UE_LOG(LogTemp,Display,TEXT("OPERATOR_REWIND hits=%d shots=%d ping=%.0f"),Hits,Shots,PlayerState?PlayerState->GetPingInMilliseconds():0.f);
                Expect(Shots>=10&&Hits>=FMath::CeilToInt(Shots*.75f),FString::Printf(TEXT("hits a running target under lag, %d of %d"),Hits,Shots));Next(.1f);break;}
            if(C->Gun->Loaded()<4){C->Gun->Reload();CheckAt=Now+3;break;}
            for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=C&&It->IsAlive()&&FMath::Abs(It->GetVelocity().Y)>150){
                const FVector Aim=It->GetMesh()->GetBoneLocation(TEXT("spine_03"));FHitResult Seen;FCollisionQueryParams Mine(NAME_None,true,C);
                if(!GetWorld()->LineTraceSingleByChannel(Seen,C->Eye(),Aim+(Aim-C->Eye())*.02,ECC_Visibility,Mine)||Seen.GetActor()!=*It)continue;
                Face(Aim);C->Gun->Press();C->Gun->Release();++Shots;Mark=Now;CheckAt=Now+.5f;break;}
            break;}
        // Another gun after a slow one. The pistol must fire once it is drawn, and the Scout must still take its full time.
        case 13:C->Gun->Release();ServerShop(OperatorArmory::Scout);Next(1.8f);break;
        case 14:SetControlRotation(FRotator(20,0,0));CheckValue=C->Gun->Loaded();Expect(C->Gun->CarriedAt(0)==OperatorArmory::Scout&&C->Gun->InHand()==0,TEXT("client holds the Scout"));
            C->Gun->Press();C->Gun->Release();CheckMark=Now;C->Gun->Swap(1);Next(.62f);break;
        case 15:Expect(C->Gun->InHand()==1&&C->Gun->EquipAge()>=C->Gun->Weapon()->EquipTime,TEXT("client has drawn the pistol"));CheckValue=C->Gun->Loaded();C->Gun->Press();C->Gun->Release();
            Expect(C->Gun->Loaded()==int32(CheckValue)-1,FString::Printf(TEXT("client fires the pistol %.2f s after the Scout"),Now-CheckMark));Next(.35f);break;
        case 16:Expect(C->Gun->Loaded()==int32(CheckValue)-1,TEXT("server allowed that pistol shot"));C->Gun->Swap(0);Next(1.6f);break;
        case 17:CheckValue=C->Gun->Loaded();CheckMark=Now;C->Gun->Press();C->Gun->Release();C->Gun->Swap(1);Next(.12f);break;
        case 18:if(C->Gun->InHand()==1){C->Gun->Swap(0);CheckAt=Now+.12f;break;}
            if(C->Gun->Loaded()==int32(CheckValue)-1&&Now-CheckMark<4){C->Gun->Press();C->Gun->Release();break;}   // Clicking every frame.
            Expect(C->Gun->Loaded()==int32(CheckValue)-2&&Now-CheckMark>=C->Gun->Weapon()->Interval()-.005f,FString::Printf(TEXT("client: away and back doesn't hurry the Scout, %.3f s"),Now-CheckMark));Next(.5f);break;
        case 19:Expect(C->Gun->Loaded()==int32(CheckValue)-2,TEXT("server allowed the second Scout shot"));Next(.1f);break;
        default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK client done pass=%d fail=%d"),CheckPass,CheckFail);CheckStep=-2;ConsoleCommand(TEXT("quit"));
        }
        return;
    }
    if(CheckStep==22&&Hopping){
        // Running jumps with the real key: 0 held down, 1 pressed again just before landing, 2 again far too early, 3 turning in the air.
        static int32 Try=0,Ups=0,Sent=0;static float Start=0,Up=0,Down=0,From=0,Far=0,Wait=0,LastZ=0,Across=0,Top=0;static bool Held=false;
        const auto Key=[&](EInputEvent E){InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::SpaceBar,E,E==IE_Released?0.f:1.f));Held=E!=IE_Released;};
        auto* M=C->GetCharacterMovement();const FVector V=C->GetVelocity(),At=C->GetActorLocation();
        if(Start<=0){C->EnableInput(this);Stand(FVector(-2400,-900,95),0);Start=Now;Ups=Sent=0;Up=Down=Far=Wait=Across=Top=LastZ=0;return;}
        const bool Turning=Try==3&&Up>0&&Down<=0;
        if(Turning)SetControlRotation(FRotator(0,FMath::Min(1.f,(Now-Up)/.5f)*60,0));
        C->AddMovementInput(Turning?FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y):FVector::ForwardVector,1);
        if(!Sent&&Now-Start>1.2f&&M->IsMovingOnGround()){Key(IE_Pressed);Sent=1;if(Try!=0)Key(IE_Released);}
        else if(Held)Key(IE_Repeat);
        if(V.Z>300&&LastZ<=100){++Ups;if(Ups==1){Up=Now;From=At.X;}else if(Ups==2)Wait=Now-Down;}
        LastZ=V.Z;
        if(Up>0&&Down<=0){
            Across=FMath::Max(Across,float(V.Y));Top=FMath::Max(Top,float(V.Size2D()));
            if(Now-Up>.05f&&M->IsMovingOnGround()){Down=Now;Far=At.X-From;}
            else if(M->IsFalling()&&V.Z<0){
                const float Left=(C->GetActorLocation().Z-C->GetSimpleCollisionHalfHeight())/-V.Z;   // Close enough this near the floor.
                if((Try==1&&Left<.055f&&Sent<4)||(Try==2&&Sent==1)){Key(IE_Pressed);Key(IE_Released);++Sent;}
            }
        }
        if(Now-Start<2.9f)return;
        if(Held)Key(IE_Released);
        if(Try==0){
            Expect(Ups==1,FString::Printf(TEXT("holding the jump key jumps once (%d)"),Ups));
            Expect(FMath::Abs(Far-287)<20,FString::Printf(TEXT("running jump %.0f cm long, %.0f ms in the air"),Far,(Down-Up)*1000));
        }else if(Try==1)Expect(Ups==2&&Sent>2&&Wait<.05f,FString::Printf(TEXT("%d presses just before landing give one more jump, %.0f ms after the ground (%d jumps)"),Sent-1,Wait*1000,Ups));
        else if(Try==2)Expect(Ups==1&&Sent==2,TEXT("a press at the top of a jump is forgotten"));
        else Expect(Across>60&&Top<650,FString::Printf(TEXT("turning in the air moves sideways at %.0f cm/s, top speed %.0f"),Across,Top));
        Start=0;if(++Try<4)return;
        Hopping=false;C->DisableInput(this);Stand(FVector(D->GetActorLocation().X-900,D->GetActorLocation().Y,95),0);Next(.8f);return;
    }
    // Continuous input for the movement steps.
    if(CheckStep==5||CheckStep==6)C->AddMovementInput(FVector::ForwardVector,1);
    if(CheckStep==7&&C->GetVelocity().X>8)C->AddMovementInput(-FVector::ForwardVector,1);
    if(CheckStep==7&&C->GetVelocity().Size2D()<C->Gun->Weapon()->RunSpeed*.12f&&CheckMark<=0)CheckMark=Now-CheckValue;
    if(Now<CheckAt)return;
    switch(CheckStep){
    case 0:Stand(FVector(-1500,0,95),0);Expect(D!=nullptr&&C->Gun->Weapon()!=nullptr,TEXT("range, dummy and weapon exist"));
        {   // A new round hands back the same guns to someone who still holds the pistol.
            using namespace OperatorArmory;const uint8 A=C->Gun->CarriedAt(0),B=C->Gun->CarriedAt(1);
            C->Gun->Give(Ak,Glock);C->Gun->Swap(1);const bool Pistol=C->Gun->Weapon()==Gun(Glock);C->Gun->Give(Ak,Glock);
            Expect(Pistol&&C->Gun->Weapon()==Gun(Ak)&&C->ShownModel()==Gun(Ak)->Model,TEXT("the gun shown is the gun held after a new round"));C->Gun->Give(A,B);
        }
        Next(1.2f);break;
    case 1:{
        // Check the final skeleton after both IK passes, not just the requested transform. Every long gun with a fore-end, the range's own first. The UMP and MP5 have no fitted wrist to compare with.
        using namespace OperatorArmory;static int32 Turn=0;static uint8 Own[2];static const uint8 Long[]={RangeRifle,M4,Ak,G36c,Fal,M249,Scout,Ump,Mp5};constexpr int32 Count=UE_ARRAY_COUNT(Long);
        if(Turn==0){Own[0]=C->Gun->CarriedAt(0);Own[1]=C->Gun->CarriedAt(1);C->Gun->Give(Long[0],Glock);++Turn;CheckAt=Now+1.2f;break;}
        if(Turn>Count){Shoot(TEXT("01-rifle-idle"));Next(.4f);break;}
        const auto* Rifle=C->Gun->Weapon();
        const FTransform Holder=C->ArmsGun->GetComponentTransform();
        const double Bore=Rifle->MuzzleAt.IsZero()?Holder.InverseTransformPosition(C->ArmsGun->GetSocketLocation(TEXT("Muzzle"))).Z:Rifle->MuzzleAt.Z;
        auto Joint=[&](const TCHAR* Bone){
            return Holder.InverseTransformPosition(C->Arms->GetBoneLocation(FName(Bone)))-Rifle->Seat;
        };
        if(Rifle){
            FTransform Meant;float Under=0;const bool Fitted=UOperatorAnim::SupportHold(*Rifle,Meant,Under);   // Handguards differ in depth, so the knuckles are measured from the underside.
            const FVector Wrist=Joint(TEXT("hand_l")),Knuckle=Joint(TEXT("middle_01_l"));
            const FVector Across=Joint(TEXT("index_01_l"))-Joint(TEXT("pinky_01_l"));
            const FVector Palm=(Across^(Knuckle-Wrist)).GetSafeNormal();
            const double Below=(Fitted?Under:Bore)-Knuckle.Z;
            const double Thumb=Joint(TEXT("thumb_03_l")).Z-Bore;
            Expect(Wrist.X>Knuckle.X&&Wrist.Y<Knuckle.Y&&Across.Y>0&&Palm.Z>.5&&Below>1&&Below<(Fitted?4:8)&&Thumb<2.5,
                FString::Printf(TEXT("%s: support hand under the gun, palm up %.2f, index ahead %.1f cm, knuckles %.1f cm below the %s, thumb %.1f cm above the bore"),*Rifle->DisplayName.ToString(),Palm.Z,Across.Y,Below,Fitted?TEXT("handguard"):TEXT("bore"),Thumb));
        }
        FTransform Meant;float Under=0;
        if(Rifle&&UOperatorAnim::SupportHold(*Rifle,Meant,Under)){   // What was asked for against what both IK passes left on screen.
            const FTransform Is=C->Arms->GetSocketTransform(TEXT("hand_l")).GetRelativeTransform(FTransform(Rifle->Seat)*Holder);
            const FVector Palm=((Joint(TEXT("index_01_l"))-Joint(TEXT("pinky_01_l")))^(Joint(TEXT("middle_01_l"))-Joint(TEXT("hand_l")))).GetSafeNormal();
            const double Off=FMath::RadiansToDegrees(Is.GetRotation().AngularDistance(Meant.GetRotation())),Away=FVector::Dist(Is.GetLocation(),Meant.GetLocation());
            Expect(Off<2&&Away<.5,FString::Printf(TEXT("%s: palm up %.2f meant, %.2f on screen, wrist %.1f deg and %.2f cm off"),*Rifle->DisplayName.ToString(),(Meant.GetRotation()*Is.GetRotation().Inverse()).RotateVector(Palm).Z,Palm.Z,Off,Away));
        }
        if(Rifle){
            // Use perspective here. An elbow directly below the wrist in world
            // space can still read as a horizontal arm on a close viewmodel.
            const FTransform Eye=C->Camera->GetComponentTransform();
            const FVector Wrist=Eye.InverseTransformPosition(C->Arms->GetBoneLocation(TEXT("hand_l")));
            const FVector Elbow=Eye.InverseTransformPosition(C->Arms->GetBoneLocation(TEXT("lowerarm_l")));
            // Cross-multiply to keep a bad depth from causing division by zero.
            const double Left=Wrist.Y*Elbow.X-Elbow.Y*Wrist.X;
            const double Down=Wrist.Z*Elbow.X-Elbow.Z*Wrist.X;
            const double Tilt=FMath::RadiansToDegrees(FMath::Atan2(Left,Down));
            // A hand set the wrong way round on the gun breaks the wrist however well the elbow is placed.
            const FVector Hand=Eye.InverseTransformPosition(C->Arms->GetBoneLocation(TEXT("middle_01_l")))-Wrist;
            const double Bend=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Hand.GetSafeNormal()|(Wrist-Elbow).GetSafeNormal(),-1.,1.)));
            Expect(Wrist.X>Elbow.X&&Down>0&&Tilt>5&&Tilt<60&&Bend<60,
                FString::Printf(TEXT("%s: support forearm %.1f deg left of vertical on screen, wrist bent %.1f deg"),*Rifle->DisplayName.ToString(),Tilt,Bend));
        }
        if(Turn<Count)C->Gun->Give(Long[Turn],Glock);else C->Gun->Give(Own[0],Own[1]);
        ++Turn;CheckAt=Now+1.2f;break;
    }
    case 2:C->Gun->Press();Shoot(TEXT("02-rifle-firing"));Next(.018f);break;
    case 3:Next(.75f);break;
    case 4:C->Gun->Release();CheckValue=FRotator::NormalizeAxis(GetControlRotation().Pitch);
        Expect(CheckValue>1.5f,FString::Printf(TEXT("spray climbs %.2f deg after %d shots"),CheckValue,C->Gun->ShotsFired()));Shoot(TEXT("03-rifle-spray"));Next(1);break;
    case 5:if(CheckMark==0){Expect(FRotator::NormalizeAxis(GetControlRotation().Pitch)<CheckValue,FString::Printf(TEXT("recoil settles to %.2f deg"),FRotator::NormalizeAxis(GetControlRotation().Pitch)));
            Stand(FVector(-2400,-900,95),0);CheckMark=1;CheckAt=Now+1.6f;break;}
        Expect(FMath::Abs(C->GetVelocity().Size2D()-550)<12,FString::Printf(TEXT("rifle run speed %.0f cm/s"),C->GetVelocity().Size2D()));
        Expect(C->StepsTaken>=4,FString::Printf(TEXT("footsteps while running %d"),C->StepsTaken));Shoot(TEXT("04-rifle-running"));Next(.1f);break;
    case 6:CheckValue=Now;CheckMark=0;Next(.5f);break;
    case 7:Expect(CheckMark>0&&CheckMark<.2f,FString::Printf(TEXT("counter-strafe to accurate in %.3f s"),CheckMark));Stand(FVector(-1500,0,95),0);C->Gun->Reload();Next(.8f);break;
    case 8:Expect(C->Gun->IsReloading(),TEXT("reload started"));Shoot(TEXT("05-rifle-reload-out"));Next(.55f);break;
    case 9:Shoot(TEXT("06-rifle-reload-in"));Next(1.3f);break;
    case 10:Expect(C->Gun->Loaded()==C->Gun->Weapon()->Magazine,TEXT("reload filled the magazine"));C->Gun->Swap(1);Next(1.1f);break;
    case 11:Shoot(TEXT("07-pistol-idle"));Next(.3f);break;
    case 12:C->Gun->Press();C->Gun->Release();Shoot(TEXT("08-pistol-firing"));Next(.018f);break;
    case 13:Next(.5f);break;
    case 14:C->Gun->Reload();Next(.85f);break;
    case 15:Shoot(TEXT("09-pistol-reload"));Next(1.6f);break;
    case 16:C->Gun->Swap(0);CheckValue=C->Eye().Z;C->Crouch();Next(.07f);break;
    case 17:{const float Mid=CheckValue-C->Eye().Z;Expect(Mid>4&&Mid<42,FString::Printf(TEXT("crouch camera glides, %.0f cm at mid-point"),Mid));Next(.9f);break;}
    case 18:Expect(FMath::Abs(CheckValue-C->Eye().Z-46)<2,TEXT("crouch camera arrives"));Shoot(TEXT("10-crouched"));Next(.2f);break;
    case 19:C->UnCrouch();Next(.5f);break;
    case 20:CheckValue=C->GetActorLocation().Z;C->DoJump();Next(.29f);break;
    case 21:Expect(C->GetActorLocation().Z-CheckValue>70,FString::Printf(TEXT("jump height %.0f cm"),C->GetActorLocation().Z-CheckValue));Shoot(TEXT("11-airborne"));Next(.29f);break;
    case 22:
        Expect(FMath::Abs(C->GetActorLocation().Z-CheckValue)<4,TEXT("back on the ground after the shorter jump"));
        D->Revive(D->GetActorTransform());Hopping=true;break;
    case 23:{Face(D->GetMesh()->GetBoneLocation(TEXT("spine_03")));CheckMark=D->Health;C->Gun->Press();C->Gun->Release();
        Expect(D->Health<CheckMark&&D->IsAlive(),FString::Printf(TEXT("chest hit leaves %.1f"),D->Health));Next(.12f);break;}
    case 24:Shoot(TEXT("12-hit-dummy"));Next(.8f);break;
    case 25:D->Revive(D->GetActorTransform());Next(.4f);break;
    case 26:Face(D->GetMesh()->GetBoneLocation(TEXT("head"))+FVector(0,0,7));C->Gun->Press();C->Gun->Release();Expect(!D->IsAlive(),TEXT("rifle headshot kills"));Next(.35f);break;
    case 27:Shoot(TEXT("13-kill"));Next(1.4f);break;
    case 28:{const FVector Hip=D->GetMesh()->GetBoneLocation(TEXT("pelvis"));Expect(Hip.Z<60&&Hip.Z>-20,FString::Printf(TEXT("ragdoll rests on the floor, hips at %.0f cm"),Hip.Z));Film(Hip+FVector(-260,160,170),Hip);Next(.3f);break;}
    case 29:Shoot(TEXT("14-ragdoll"));Next(2.2f);break;
    case 30:Expect(D->IsAlive()&&!D->GetMesh()->IsSimulatingPhysics(),TEXT("dummy returns"));Film(D->GetMesh()->GetComponentLocation()+FVector(-190,-190,135),D->GetMesh()->GetComponentLocation()+FVector(0,0,95));Next(.5f);break;
    case 31:CheckFit([this](bool Ok,const FString& What){Expect(Ok,What);},D,TEXT("standing"),CheckFolder);Shoot(TEXT("15-body-idle"));Next(.2f);break;
    case 32:if(auto* S=Range->Dummy(1))Film(S->GetActorLocation()+FVector(-330,-60,20),S->GetActorLocation());Next(.03f);break;
    case 33:CheckFit([this](bool Ok,const FString& What){Expect(Ok,What);},Range->Dummy(1),TEXT("strafing"),CheckFolder);Shoot(TEXT("16-body-strafe"));Next(.2f);break;
    case 34:if(auto* S=Range->Dummy(2)){Film(S->GetMesh()->GetComponentLocation()+FVector(-190,-190,120),S->GetMesh()->GetComponentLocation()+FVector(0,0,62));
        const FVector Head=S->GetMesh()->GetBoneLocation(TEXT("head")),Feet=S->GetMesh()->GetComponentLocation();Expect(Head.Z-Feet.Z<132,FString::Printf(TEXT("crouched body is lower, head at %.0f cm"),Head.Z-Feet.Z));
        const float L=S->GetMesh()->GetBoneLocation(TEXT("foot_l")).Z-Feet.Z;Expect(L<16,FString::Printf(TEXT("crouched feet stay down, ankle at %.0f cm"),L));}Next(.3f);break;
    case 35:CheckFit([this](bool Ok,const FString& What){Expect(Ok,What);},Range->Dummy(2),TEXT("crouched"),CheckFolder);Shoot(TEXT("17-body-crouch"));Next(.2f);break;
    case 36:SetViewTarget(C);Expect(C->Audio->Enclosure()<.35f,FString::Printf(TEXT("open range enclosure %.2f"),C->Audio->Enclosure()));Stand(FVector(-1950,1500,95),0);Next(.6f);break;
    case 37:Expect(C->Audio->Enclosure()>.7f,FString::Printf(TEXT("indoor enclosure %.2f"),C->Audio->Enclosure()));C->Gun->Press();Next(.3f);break;
    case 38:C->Gun->Release();Shoot(TEXT("18-indoors"));Next(.6f);break;
    case 39:Range->bShooterActive=true;Stand(FVector(-1500,0,95),0);Next(1);break;
    case 40:Shoot(TEXT("19-incoming"));Next(.3f);break;
    case 41:Range->bShooterActive=false;CheckMark=C->Health;UGameplayStatics::ApplyDamage(C,200,this,C,nullptr);Expect(!C->IsAlive(),TEXT("player can die"));Next(3.4f);break;
    case 42:Expect(C->IsAlive(),TEXT("player respawns"));Shoot(TEXT("20-respawned"));Next(.5f);break;
    default:UE_LOG(LogTemp,Display,TEXT("OPERATOR_CHECK done pass=%d fail=%d"),CheckPass,CheckFail);CheckStep=-2;if(!FParse::Param(FCommandLine::Get(),TEXT("OperatorStay")))ConsoleCommand(TEXT("quit"));
    }
}
#endif
