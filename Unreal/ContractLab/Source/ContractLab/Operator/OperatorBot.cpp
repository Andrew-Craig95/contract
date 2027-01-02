#include "OperatorBot.h"
#include "OperatorAudio.h"
#include "OperatorArmory.h"
#include "OperatorItem.h"
#include "OperatorCharacter.h"
#include "OperatorGrenade.h"
#include "OperatorGun.h"
#include "OperatorMatch.h"
#include "OperatorRules.h"
#include "OperatorSentry.h"
#include "OperatorWeaponData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace {constexpr float SenseStep=.08f,Memory=7.f;}

FOperatorSkill FOperatorSkill::For(int32 Level){
    if(Level<=1)return{.52f,8.f,5.5f,.85f,.05f,.55f,.35f};
    if(Level>=3)return{.21f,15.f,2.2f,.34f,.45f,.24f,.85f};
    return{.34f,11.f,3.6f,.55f,.2f,.36f,.62f};
}
AOperatorBot::AOperatorBot(){bWantsPlayerState=true;PrimaryActorTick.bCanEverTick=true;bSetControlRotationFromPawnOrientation=false;}
AOperatorCharacter* AOperatorBot::Me() const{return Cast<AOperatorCharacter>(GetPawn());}
AOperatorMatch* AOperatorBot::Match() const{return GetWorld()->GetAuthGameMode<AOperatorMatch>();}
void AOperatorBot::UpdateControlRotation(float Dt,bool bUpdatePawn){if(bUpdatePawn&&GetPawn())GetPawn()->FaceRotation(GetControlRotation(),Dt);}

void AOperatorBot::NewRound(bool bInAttack,int32 InSite,int32 InLane,float InPatience,int32 Level){
    LiftGoal=INDEX_NONE;LiftReview=CoverUntil=0;bCovered=bSalvaged=false;
    bAttack=bInAttack;Site=InSite;bHome=bGathered=false;Answered=-1;AnswerAt=0;
    Skill=FOperatorSkill::For(Level);Lane=InLane;Patience=InPatience;Depth=-1;Taste=FMath::Rand();
    Target.Reset();Candidate.Reset();Path.Reset();StopPassing(true);
    bVisible=bThreat=bPosted=bErrand=bUse=false;ErrandAt=0;Awareness=0;BurstLeft=0;HoldUntil=FireAt=StrafeUntil=RouteAt=LookAt=CrouchUntil=0;
    AimSpeed=Slip=FVector2D::ZeroVector;StuckAt=GetWorld()->GetTimeSeconds()+1;
    SenseAt=GetWorld()->GetTimeSeconds()+FMath::FRand()*SenseStep;
    Goal=FVector::ZeroVector;LastPlace=GetPawn()?GetPawn()->GetActorLocation():FVector::ZeroVector;
    NextPost();
}
void AOperatorBot::StopPassing(bool bAll){
    for(int32 I=Passing.Num()-1;I>=0;--I){
        auto* P=Passing[I].Get();if(P&&P->IsAlive()&&Me()&&!bAll&&FVector::Dist2D(P->GetActorLocation(),Me()->GetActorLocation())<=78)continue;
        if(P&&Me()){Me()->MoveIgnoreActorRemove(P);P->MoveIgnoreActorRemove(Me());}
        Passing.RemoveAt(I);
    }
}
void AOperatorBot::NextPost(){
    bPosted=false;++Depth;
    if(!Match()||!Me())return;
    if(bAttack&&Match()->Hunting()){bHome=false;Goal=Match()->HuntSpot();PostYaw=GetControlRotation().Yaw;Path.Reset();return;}
    if(bAttack&&(Depth>1||Match()->MayGo(Me()))){
        if(Match()->MayGo(Me())){GoHome(Site);return;}
        Depth=1;   // Not yet. Try another angle in the same lane.
    }
    FTransform Post;if(!Match()->Post(bAttack,Lane,bAttack?Depth:0,Post))return;
    Goal=Post.GetLocation();PostYaw=Post.Rotator().Yaw;Path.Reset();
}
void AOperatorBot::GoHome(int32 To){
    Site=To;bHome=true;bPosted=false;Path.Reset();RouteAt=0;
    Goal=Match()->RingSpot(To);
    PostYaw=FMath::RadiansToDegrees(FMath::Atan2(Goal.Y-Match()->Site(To).Y,Goal.X-Match()->Site(To).X));   // Watch outwards.
}
void AOperatorBot::Answer(){
    // A takeover is announced to everyone, as it is on a player's screen. Each bot reacts in its own time.
    // The first partner to reach a ring should not pull the other pair off theirs.
    if(bAttack&&Match()->SplitPush()){Answered=-1;AnswerAt=0;return;}
    const int32 Hot=Match()->Alarm(bAttack);const float Now=GetWorld()->GetTimeSeconds();
    if(Hot<0){
        Answered=-1;
        // Defenders move early when the others report several attackers at one site. Some stay put, in case it's a trick.
        const bool Far=Match()->FarApart();   // The longer the walk, the sooner they have to go.
        int32 Push=-1;if(!bAttack&&!bVisible&&Taste%(Far?8:4))for(int32 I=0;I<2;++I)if(Match()->Pressed(I)&&!Match()->Pressed(1-I)&&!(bHome&&Site==I))Push=I;
        if(Push<0)AnswerAt=0;
        else if(AnswerAt<=0)AnswerAt=Now+(Far?FMath::FRandRange(.3f,1.1f):FMath::FRandRange(.6f,2.2f));
        else if(Now>=AnswerAt){AnswerAt=0;GoHome(Push);HoldUntil=0;if(ThreatAge>1.5f)bThreat=false;}
        return;
    }
    if(Hot==Answered)return;
    if(AnswerAt<=0){AnswerAt=Now+FMath::FRandRange(.35f,1.8f);return;}
    if(Now<AnswerAt)return;
    Answered=Hot;AnswerAt=0;
    if(!bHome||Site!=Hot)GoHome(Hot);
    if(ThreatAge>1.5f)bThreat=false;HoldUntil=0;
}

// --- Senses ----------------------------------------------------------------------------
bool AOperatorBot::Sees(const AOperatorCharacter* Other,FVector& Where) const{
    const auto* C=Me();const FVector Eye=C->Eye();
    const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorBotSight),false,C);
    const FName Head(TEXT("head")),Chest(TEXT("spine_03"));
    for(const FName Bone:{bHead?Head:Chest,bHead?Chest:Head,FName(TEXT("calf_l")),FName(TEXT("calf_r"))}){
        const FVector P=Other->GetMesh()->GetBoneLocation(Bone)+(Bone==Head?FVector(0,0,6):FVector::ZeroVector);
        if(!GetWorld()->LineTraceTestByObjectType(Eye,P,Walls,Query)){Where=P;return !AOperatorGrenade::Blocks(GetWorld(),Eye,P);}
    }
    return false;
}
void AOperatorBot::Sense(float Step){
    auto* C=Me();const float Now=GetWorld()->GetTimeSeconds();
    const FVector Look=GetControlRotation().Vector(),Eye=C->Eye();
    if(Now<BlindUntil){bVisible=false;Target.Reset();Candidate.Reset();Awareness=0;return;}
    const bool Dim=Match()&&Match()->IsDark();
    AOperatorCharacter* Best=nullptr;FVector BestAt=FVector::ZeroVector;float BestScore=1e9f,BestRate=0;
    for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
        auto* O=*It;if(O==C||!O->IsAlive()||C->IsFriend(O))continue;
        const FVector Way=O->GetActorLocation()-Eye;const float D=Way.Size();if(Dim&&D>1500)continue;
        const float Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Way/FMath::Max(D,1.f),Look),-1.,1.)));
        if(Angle>(O==Target?85.f:62.f)&&D>220)continue;
        FVector At;if(!Sees(O,At))continue;
        const float Score=D*(1+Angle/60)*(O==Target?.6f:1.f);
        if(Score>=BestScore)continue;
        Best=O;BestAt=At;BestScore=Score;
        // Centre of view, close and moving is noticed first.
        BestRate=(Angle<18?1.25f:.7f)*FMath::Clamp(1.35f-D/5500,.55f,1.35f)*(O->GetVelocity().Size2D()>200?1.15f:.9f)*(bThreat?1.4f:1.f)*(Dim?.6f:1.f);
    }
    if(Best!=Candidate.Get()){Candidate=Best;Awareness=0;}
    if(Best){
        Awareness+=Step*BestRate;Spot=BestAt;
        if(Target.Get()!=Best&&Awareness>=Skill.Notice){
            const float Flick=FMath::Abs(FRotator::NormalizeAxis((BestAt-Eye).Rotation().Yaw-GetControlRotation().Yaw));
            const float A=FMath::FRandRange(0.f,2*PI),Off=Skill.Miss*FMath::FRandRange(.55f,1.25f)*(.7f+Flick/50);
            Slip=FVector2D(FMath::Cos(A),FMath::Sin(A)*.6f)*Off;
            Target=Best;bHead=C->Gun->Weapon()&&C->Gun->Weapon()->Zoom>0?FMath::FRand()<.6f:FMath::FRand()<Skill.HeadShare;BurstLeft=0;FireAt=Now+FMath::FRandRange(.02f,.09f);StrafeUntil=0;
            if(Match()&&Match()->IsLive()){Match()->OnContact();Match()->Callout(this,Best->GetActorLocation());}
        }
    }
    const bool Was=bVisible;bVisible=Best&&Target.Get()==Best;
    if(bVisible&&!bAttack&&Match()&&Match()->IsLive())Match()->Report(Best);
    if(bVisible){
        bThreat=true;Threat=Target->GetActorLocation();ThreatAge=0;
        if(Now>HeardCall){   // Call it out to anyone close.
            HeardCall=Now+1.2f;
            for(TActorIterator<AOperatorBot> It(GetWorld());It;++It)if(*It!=this&&It->Me()&&C->IsFriend(It->Me())&&FVector::Dist(It->Me()->GetActorLocation(),C->GetActorLocation())<1900)It->Hear(Threat,220);
        }
    }else if(Was){
        Target.Reset();
        // Hold the angle or go after them. Doing one every time would be easy to read.
        HoldUntil=Now+(FMath::FRand()<(bAttack?.65f:.9f)||C->Health<45?FMath::FRandRange(1.5f,5.f)*Patience:FMath::FRandRange(.1f,.4f));
        Path.Reset();RouteAt=LookAt=0;
    }
}
void AOperatorBot::Hear(const FVector& At,float Doubt){
    if(bVisible||!Me()||!Me()->IsAlive()||(bThreat&&ThreatAge<.8f&&Doubt>100))return;
    const bool Fresh=!bThreat||ThreatAge>3;
    Threat=At+FVector(FMath::FRandRange(-Doubt,Doubt),FMath::FRandRange(-Doubt,Doubt),0);
    bThreat=true;ThreatAge=0;
    if(Fresh){
        LookAt=GetWorld()->GetTimeSeconds()+FMath::FRandRange(.12f,.3f);
        // A defender on the way to save a site keeps running.
        HoldUntil=!bAttack&&Answered>=0?0:GetWorld()->GetTimeSeconds()+(FMath::FRand()<(bAttack?.6f:.92f)?FMath::FRandRange(1.5f,5.f)*Patience:0.f);Path.Reset();
    }
}
void AOperatorBot::Hurt(AOperatorCharacter* By){if(By&&!bVisible){ThreatAge=99;Hear(By->GetActorLocation(),60);HoldUntil=0;}}
void AOperatorBot::Noise(const AOperatorCharacter* Who,float Radius){
    if(auto* Match=Who->GetWorld()->GetAuthGameMode<AOperatorMatch>()){Match->OnNoise(Who,Radius);if(Match->IsLoud(Who->GetActorLocation()))Radius*=.35f;}
    for(TActorIterator<AOperatorBot> It(Who->GetWorld());It;++It){
        const auto* C=It->Me();if(!C||C==Who||!C->IsAlive()||C->IsFriend(Who))continue;
        const float D=FVector::Dist(C->GetActorLocation(),Who->GetActorLocation());if(D>Radius)continue;
        const bool Wall=Who->GetWorld()->LineTraceTestByObjectType(C->Eye(),Who->GetActorLocation(),FCollisionObjectQueryParams(ECC_WorldStatic));
        if(D<Radius*(Wall?.62f:1.f))It->Hear(Who->GetActorLocation(),40+D*.09f);
    }
}

void AOperatorBot::Blind(float For){BlindUntil=GetWorld()->GetTimeSeconds()+For;bVisible=false;Target.Reset();}
void AOperatorBot::Bang(const AOperatorCharacter* By,const FVector& At,float Radius){
    for(TActorIterator<AOperatorBot> It(By->GetWorld());It;++It)if(const auto* C=It->Me();C&&C->IsAlive()&&!C->IsFriend(By)&&FVector::Dist(C->GetActorLocation(),At)<Radius*.4f)It->Hear(By->GetActorLocation(),420);
}
bool AOperatorBot::Lob(const FVector& To,FVector& Aim) const{
    const auto* C=Me();const float Yaw=(To-C->Eye()).Rotation().Yaw;float Best=260;
    for(float Pitch=-8;Pitch<=48;Pitch+=7){
        const FVector Way=FRotator(Pitch,Yaw,0).Vector();FVector P,V;AOperatorGrenade::Launch(C,Way,P,V);bool Ground=false,Hit=false;
        for(int32 I=0;I<100&&!Ground;++I)AOperatorGrenade::Step(GetWorld(),P,V,Ground,Hit);
        if(const float Off=FVector::Dist(P,To+FVector(0,0,10));Off<Best){Best=Off;Aim=Way;}
    }
    return Best<260;
}
void AOperatorBot::ThinkThrow(){
    auto* C=Me();const float Now=GetWorld()->GetTimeSeconds();using G=AOperatorGrenade;
    if(bVisible||Now<BlindUntil||C->bUnarmed||!(C->Nades[0]|C->Nades[1]|C->Nades[2]|C->Nades[3]))return;
    FVector To;int32 Kind=-1;const FVector Here=C->GetActorLocation();
    auto First=[&](std::initializer_list<int32> List){for(const int32 K:List)if(C->Nades[K])return K;return -1;};
    const int32 Hot=Match()->Alarm(bAttack);
    if(!bAttack&&Hot>=0&&FVector::Dist2D(Here,Match()->Site(Hot))<2100&&FMath::FRand()<.5f){To=Match()->Site(Hot);Kind=First({G::Fire,G::Frag,G::Flash});}   // Push them off the ring.
    else if(bThreat&&ThreatAge<4&&FVector::Dist2D(Here,Threat)>600&&FVector::Dist2D(Here,Threat)<2100&&FMath::FRand()<.35f){To=Threat-FVector(0,0,85);Kind=First({G::Frag,G::Flash,G::Fire});}
    else if(const FVector Mid=Match()->Site(Site);bAttack&&(bHome||(bGathered&&Match()->UntilGo()<4))&&FVector::Dist2D(Here,Mid)>800&&FVector::Dist2D(Here,Mid)<2700&&FMath::FRand()<.4f){
        // Cover the way in: smoke between the ring and where defenders like to stand, each in a place of its own.
        To=Match()->Grid.Snap(FMath::Lerp(Mid,Match()->AttackUtility(Site),.6f));Kind=First({G::Smoke,G::Flash});
        if(Kind==G::Smoke)for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)if(It->Kind==G::Smoke&&FVector::Dist2D(It->GetActorLocation(),To)<380)return;
    }else if(!bAttack&&Match()->Pressed(Site)&&FVector::Dist2D(Here,Mid)<1500&&FMath::FRand()<.25f){
        // Two or more at the door: close it for a while.
        FTransform Door;if(Match()->Post(true,Site*2,1,Door)){To=Door.GetLocation();Kind=First({G::Smoke,G::Fire});}
    }
    if(Kind<0)return;
    ThrowAt=Now+.6f;FVector Aim;if(!Lob(To,Aim))return;
    if(Kind==G::Frag||Kind==G::Fire)for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(It->IsAlive()&&C->IsFriend(*It)&&FVector::Dist(It->GetActorLocation(),To)<380)return;
    ThrowAt=Now+FMath::FRandRange(2.5f,5.f);C->ReadyNade(Kind);if(C->NadeAim==Kind)C->ServerThrow(uint8(Kind),Aim);
}

// --- Acting ----------------------------------------------------------------------------
void AOperatorBot::Tick(float Dt){
    Super::Tick(Dt);
    auto* C=Me();if(!C||!C->CanAct()||!Match())return;
    const float Now=GetWorld()->GetTimeSeconds();
    ThreatAge+=Dt;if(ThreatAge>Memory)bThreat=false;
    if(Now>=SenseAt){SenseAt=Now+SenseStep;Sense(SenseStep);}
    if(Target.IsValid()&&!Target->IsAlive()){Target.Reset();bVisible=bThreat=false;HoldUntil=Now+FMath::FRandRange(.3f,1.1f);}
    FVector Travel=FVector::ZeroVector;
    const bool Leaving=Match()->Extracting();
    if(Leaving)Evacuate(Dt,Travel);
    else if(bVisible&&Target.IsValid()&&!C->bUnarmed){C->SetUsing(false);Engage(Dt,Travel);}
    else{
        Roam(Dt,Travel);C->SetUsing(bErrand&&bUse);
        if(bAttack&&Match()->IsQuiet(Site)&&FVector::Dist2D(C->GetActorLocation(),Match()->Site(Site))<Match()->Radius(Site)+260)C->DoWalk(true);
    }
    if(!Leaving&&Now>=ThrowAt){ThrowAt=Now+.4f;ThinkThrow();}
    for(TActorIterator<AOperatorGrenade> It(GetWorld());It;++It)if(It->IsBurning(AOperatorMatch::Feet(C))){
        Escape=(C->GetActorLocation()-FVector(It->At)).GetSafeNormal2D();if(Escape.IsNearlyZero())Escape=C->GetActorForwardVector();
        const FVector Here=AOperatorMatch::Feet(C);if(!Match()->Grid.Clear(Here,Here+Escape*150))Escape=FRotator(0,80,0).RotateVector(Escape);
        EscapeUntil=Now+.5f;Travel=Escape;
    }
    if(Now<EscapeUntil&&!Travel.IsNearlyZero())Travel=Escape;
    StopPassing(false);
    // Never come to rest inside a teammate.
    if(Travel.IsNearlyZero())for(const auto& P:Passing)if(P.IsValid()){
        const FVector Gap=C->GetActorLocation()-P->GetActorLocation(),Feet=AOperatorMatch::Feet(C);if(Gap.Size2D()>70)continue;
        const FVector Off=Gap.Size2D()<2?C->GetActorRightVector():Gap.GetSafeNormal2D();
        for(const float Turn:{0.f,70.f,-70.f,140.f,-140.f}){const FVector Way=FRotator(0,Turn,0).RotateVector(Off);if(Match()->Grid.Clear(Feet,Feet+Way*70)){Travel=Way;break;}}
        break;
    }
    if(!Travel.IsNearlyZero()){
        const FVector Way=Travel.GetSafeNormal2D(),Feet=AOperatorMatch::Feet(C);
        for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)if(*It!=C&&!Passing.Contains(*It)&&It->IsAlive()){
            const FVector Gap=C->GetActorLocation()-It->GetActorLocation(),Off=Gap.GetSafeNormal2D();
            if(Gap.Size2D()>=110||FMath::Abs(Gap.Z)>150)continue;
            if(C->IsFriend(*It)&&FVector::DotProduct(Way,-Off)>.35){
                // In the way. Everyone keeps right, so two who meet don't mirror each other.
                FVector Side(-Way.Y,Way.X,0);if(!Match()->Grid.Clear(Feet,Feet+Side*70))Side=-Side;
                if(Match()->Grid.Clear(Feet,Feet+Side*70))Travel+=Side*1.2f;
            }else Travel+=Off*.55f;
        }
        C->AddMovementInput(Travel.GetSafeNormal2D());
        // Two computer players in a narrow gap may squeeze past each other. Never past a person, who would feel it.
        if(bVisible||C->GetVelocity().Size2D()>60)FreeAt=Now;
        else if(Now-FreeAt>.25f){
            FreeAt=Now;
            for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It)
                if(*It!=C&&It->IsAlive()&&C->IsFriend(*It)&&Cast<AOperatorBot>(It->GetController())&&FVector::Dist(It->GetActorLocation(),C->GetActorLocation())<85){Passing.AddUnique(*It);C->MoveIgnoreActorAdd(*It);It->MoveIgnoreActorAdd(C);}
        }
    }else FreeAt=Now;
    const bool Low=Now<CrouchUntil;if(Low!=C->bIsCrouched){if(Low)C->Crouch();else C->UnCrouch();}
    // Wanted to move but didn't: throw the route away and step aside.
    if(Travel.IsNearlyZero()){StuckAt=Now+.7f;LastPlace=C->GetActorLocation();}
    else if(Now>=StuckAt){
        if(FVector::Dist2D(LastPlace,C->GetActorLocation())<35){
            StuckSeconds+=.7f;UE_LOG(LogTemp,Verbose,TEXT("OPERATOR stuck at %s %s attack=%d errand=%d use=%d to=%s"),*LastPlace.ToCompactString(),*GetPlayerState<AOperatorPlayer>()->GetPlayerName(),bAttack,bErrand,bUse,Path.IsEmpty()?TEXT("none"):*Path.Last().ToCompactString());
            Path.Reset();Taste=FMath::Rand();RouteAt=0;StrafeWay=-StrafeWay;
            CarefulUntil=Now+2.5f;   // Caught on an edge, most likely. Cut no corners for a moment.
            if(++StuckRow>1){EscapeUntil=Now+.6f;
                for(int32 K=0;K<6;++K){Escape=FRotator(0,GetControlRotation().Yaw+70*(StuckRow+K)+FMath::FRandRange(-30.f,30.f),0).Vector();if(Match()->Grid.Clear(AOperatorMatch::Feet(C),AOperatorMatch::Feet(C)+Escape*90))break;}
            }
        }else StuckRow=0;
        StuckAt=Now+.7f;LastPlace=C->GetActorLocation();
    }
}
void AOperatorBot::Steer(const FVector& At,float Quick,float Dt){
    const auto* C=Me();const FRotator Now=GetControlRotation(),Want=(At-C->Eye()).Rotation();
    const FVector2D Off(FRotator::NormalizeAxis(Want.Yaw+Slip.X-Now.Yaw),FRotator::NormalizeAxis(Want.Pitch+Slip.Y-Now.Pitch));
    // A critically damped hand: quick over a large angle, no snapping, no overshoot past what Slip adds.
    AimSpeed+=(Off*Quick*Quick-AimSpeed*2*Quick)*FMath::Min(Dt,.033f);
    AimSpeed=AimSpeed.ClampAxes(-620.f,620.f);
    SetControlRotation(FRotator(FMath::Clamp(FRotator::NormalizeAxis(Now.Pitch)+AimSpeed.Y*Dt,-80.,80.),Now.Yaw+AimSpeed.X*Dt,0));
}
void AOperatorBot::Halt(FVector& Travel) const{
    const FVector V=Me()->GetVelocity();Travel=V.Size2D()>90?-V.GetSafeNormal2D():FVector::ZeroVector;
}
void AOperatorBot::Engage(float Dt,FVector& Travel){
    auto* C=Me();auto* G=C->Gun.Get();const auto* W=G->Weapon();if(!W)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const FVector Eye=C->Eye();const float D=FVector::Dist(Eye,Spot);
    Slip*=FMath::Exp(-Dt/Skill.Settle);
    // Spot is refreshed a few times a second. Carry it along with the target in between.
    Spot+=Target->GetVelocity()*Dt;
    Steer(Spot+(Target->GetVelocity()-C->GetVelocity())*(1.5f/Skill.Hand),Skill.Hand,Dt);
    C->DoWalk(false);
    if(G->Loaded()<=0&&!G->IsReloading()){
        if(G->InHand()==0)G->Swap(1);else G->Reload();
    }
    const FVector Side=FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y);
    const bool Busy=G->IsReloading()||G->EquipAge()<W->EquipTime;
    if(Busy||Now<StrafeUntil){
        const FVector Here=AOperatorMatch::Feet(C);
        if(!Match()->Grid.Clear(Here,Here+Side*StrafeWay*95))StrafeWay=-StrafeWay;
        Travel=Side*StrafeWay;
    }else Halt(Travel);
    // From the moment they are seen, so that turning to them and raising the scope overlap.
    const bool Settled=!OperatorRules::WaitsForScope(W->Zoom>0,D)||G->RaiseScope();
    if(Busy||!Settled||Now<FireAt)return;
    const bool Steady=C->GetVelocity().Size2D()<(D<650?360.f:85.f);
    const FVector Aim=GetControlRotation().Vector();
    const float Miss=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Aim,(Spot-Eye).GetSafeNormal()),-1.,1.)));
    if(!Steady||Miss>FMath::Max(.5f,FMath::RadiansToDegrees(FMath::Atan(26/D))*1.5f))return;
    FHitResult Hit;const FCollisionQueryParams Query(SCENE_QUERY_STAT(OperatorBotFire),true,C);
    if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Aim*D,ECC_Visibility,Query)&&C->IsFriend(Cast<AOperatorCharacter>(Hit.GetActor()))){StrafeUntil=Now+.3f;return;}
    if(BurstLeft<=0)BurstLeft=!W->bAutomatic?FMath::RandRange(2,4):D<900?FMath::RandRange(5,10):D<2200?FMath::RandRange(3,5):FMath::RandRange(1,3);
    FVector2D Kick;
    if(!G->BotShoot(Aim,Kick))return;
    FRotator R=GetControlRotation();R.Yaw+=Kick.X*(1-Skill.Recoil);R.Pitch+=Kick.Y*(1-Skill.Recoil);SetControlRotation(R);
    if(--BurstLeft>0)FireAt=FMath::Max(FireAt,Now-Dt)+W->Interval()+(W->bAutomatic?0:FMath::FRandRange(.03f,.12f));
    else{
        const float Rest=Skill.Pause*FMath::FRandRange(.7f,1.4f);FireAt=Now+Rest;
        if(FMath::FRand()<.75f){StrafeUntil=FireAt-.13f;StrafeWay=FMath::RandBool()?1:-1;}
        else if(D>1300&&FMath::FRand()<.4f)CrouchUntil=Now+FMath::FRandRange(.8f,1.6f);
    }
}
FVector AOperatorBot::Corner(const FVector& Toward) const{
    // Look where they would first come into view, not at the wall in front of them.
    const auto* C=Me();const FVector Here=AOperatorMatch::Feet(C),Up(0,0,C->Eye().Z-Here.Z-12);
    TArray<FVector> Line;auto& Grid=Match()->Grid;const FVector To=Grid.Snap(Toward);
    if(Grid.Clear(Here,To)||!Grid.Route(Here,To,Taste,Line))return To+Up;
    int32 Last=0;while(Last+1<Line.Num()&&Grid.Clear(Line[0],Line[Last+1]))++Last;
    if(Last+1>=Line.Num())return To+Up;
    return Line[Last]+(Line[Last+1]-Line[Last]).GetSafeNormal2D()*120+Up;
}
bool AOperatorBot::Follow(const FVector& To,FVector& Travel){
    const FVector Here=AOperatorMatch::Feet(Me());const float Now=GetWorld()->GetTimeSeconds();
    if(FVector::Dist(To,PathTo)>160){Path.Reset();RouteAt=FMath::Min(RouteAt,Now+.1f);}
    if(Path.IsEmpty()&&Now>=RouteAt){RouteAt=Now+.4f;PathAt=0;PathTo=To;OnLineAt=Now;Match()->Grid.Route(Here,To,Taste,Path);}
    auto& Grid=Match()->Grid;
    // A corner is only done with once the next one is open from here, not just from the corner. Otherwise a bot
    // touching a wall skips the step away from it and walks into the wall.
    auto Reached=[&]{
        const FVector& P=Path[PathAt];const float Off=FVector::Dist2D(Here,P),Rise=FMath::Abs(P.Z-Here.Z);
        if(Rise>=90)return false;
        if(Rise>40)return Off<30;
        return Off<18||(Off<55&&Now>=CarefulUntil&&(PathAt+1>=Path.Num()||Grid.Clear(Here,Path[PathAt+1])));
    };
    while(PathAt<Path.Num()&&Reached())++PathAt;
    if(PathAt>=Path.Num()){const bool Done=!Path.IsEmpty();Path.Reset();return Done;}
    // Cut to a later corner as soon as the way is open.
    if(PathAt+1<Path.Num()&&Now>=CarefulUntil&&Grid.Clear(Here,Path[PathAt+1]))++PathAt;
    // Pushed off the line, by a teammate or a fight: find a new way from here. Ways down are never clear, so leave those.
    if(FMath::Abs(Path[PathAt].Z-Here.Z)>40||Grid.Clear(Here,Path[PathAt]))OnLineAt=Now;
    else if(Now-OnLineAt>.35f&&Now>=RouteAt){OnLineAt=Now;RouteAt=Now+.4f;PathAt=0;PathTo=To;if(!Grid.Route(Here,To,Taste,Path)){Path.Reset();return false;}}
    Travel=(Path[PathAt]-Here).GetSafeNormal2D();
    return false;
}
void AOperatorBot::Roam(float Dt,FVector& Travel){
    auto* C=Me();auto* G=C->Gun.Get();const auto* W=G->Weapon();if(!W)return;
    const float Now=GetWorld()->GetTimeSeconds();
    Slip*=FMath::Exp(-Dt*3);
    // A sentry gun in view gets shot to pieces, unless there is someone more urgent.
    if(const auto* Post=bAttack&&!C->bUnarmed?Match()->TheSentry():nullptr;Post&&Post->Works()&&W->Melee<=0&&(!bThreat||ThreatAge>.6f)&&FVector::Dist(C->Eye(),Post->Core())<AOperatorSentry::Reach+150
        &&!GetWorld()->LineTraceTestByObjectType(C->Eye(),Post->Core(),FCollisionObjectQueryParams(ECC_WorldStatic))&&!AOperatorGrenade::Blocks(GetWorld(),C->Eye(),Post->Core())){
        Steer(Post->Core(),Skill.Hand,Dt);Halt(Travel);C->DoWalk(false);
        if(G->Loaded()<=0&&!G->IsReloading()){if(!G->InHand()&&G->Loaded()<=0&&G->Spare()<=0)G->Swap(1);else G->Reload();}
        const FVector Aim=GetControlRotation().Vector();FVector2D Kick;
        const bool Settled=!OperatorRules::WaitsForScope(W->Zoom>0,FVector::Dist(C->Eye(),Post->Core()))||G->RaiseScope();
        if(Settled&&!G->IsReloading()&&Now>=FireAt&&C->GetVelocity().Size2D()<90&&FVector::DotProduct(Aim,(Post->Core()-C->Eye()).GetSafeNormal())>.9998f&&G->BotShoot(Aim,Kick)){
            FRotator R=GetControlRotation();R.Yaw+=Kick.X*(1-Skill.Recoil);R.Pitch+=Kick.Y*(1-Skill.Recoil);SetControlRotation(R);FireAt=Now+W->Interval()*1.4f;}
        if(G->Loaded()>0||G->Spare()>0)return;
        Travel=FVector::ZeroVector;
    }
    if(!G->IsReloading()&&(ThreatAge>1.1f||G->Loaded()<=0)){
        const FIntPoint Main=G->AmmoIn(0);const int32 Want=OperatorRules::CarriedSlot(G->InHand(),G->HasMain(),Main.X+Main.Y);
        if(G->InHand()!=Want)G->Swap(Want);
        else if(G->Loaded()<W->Magazine*.4f)G->Reload();
    }
    Answer();
    if(Now>=ErrandAt){ErrandAt=Now+.25f;const bool Was=bErrand;bErrand=Match()->Errand(this,Chore,bUse);if(Was&&!bErrand){bPosted=false;Path.Reset();}}
    // The first of two sites is done.
    if(bAttack&&bHome&&Match()->Hunting())NextPost();
    if(bAttack&&bHome&&Answered<0&&Site!=Match()->GoalSite(C->Seat))GoHome(Match()->GoalSite(C->Seat));
    const float Rush=bAttack?Match()->Rush():1;   // Only attackers are hurried by the clock.
    // Someone standing on the site has a reason to stay there. Everyone else may give chase.
    const bool OnSite=bHome&&FVector::Dist2D(C->GetActorLocation(),Match()->Site(Site))<Match()->Radius(Site)*.95f;
    if(bThreat&&!OnSite&&ThreatAge>1.2f&&(Answered>=0||(bAttack&&(Match()->MayGo(C)||Match()->Probing()))))bThreat=false;   // Nor do they give chase while they are still looking around.
    // Defenders guard ground. A sound far from their post isn't worth leaving it for.
    if(bThreat&&!bAttack&&Now>=HoldUntil&&FVector::Dist2D(Threat,C->GetActorLocation())>900){bThreat=false;bPosted=false;Path.Reset();RouteAt=0;}
    // Time to go: stop holding ground, wherever this one is.
    if(bAttack&&!bHome&&!bThreat&&!Match()->Hunting()&&Match()->MayGo(C))GoHome(Match()->GoalSite(C->Seat));
    // Just before that they close up outside the site they picked. One in five stays out on another side.
    if(bAttack&&!bHome&&!bGathered&&!bThreat&&!Match()->Hunting()&&Match()->Gathering()){bGathered=true;Site=Match()->GoalSite(C->Seat);if(Taste%5)Lane=Site*2;Depth=0;HoldUntil=0;NextPost();}
    const bool Waiting=OnSite||(Now<HoldUntil&&(Rush>.05f||bThreat));
    // With nobody around, run for it without the gun.
    if(C->IsBurdened()&&!bThreat)Match()->DropKey(C);
    if(bErrand&&(C->bUnarmed||!(bThreat&&ThreatAge<1.f))){
        C->DoWalk(false);
        if(bUse)Halt(Travel);else Follow(Chore,Travel);
        if(Now>=LookAt){LookAt=Now+.2f;LookPoint=Ahead(Chore);}
        Steer(LookPoint,Skill.Hand*.5f,Dt);return;
    }
    if(bThreat){
        C->DoWalk(!Waiting&&Rush>.2f&&Patience>1.05f&&FVector::Dist2D(Threat,C->GetActorLocation())<1300);
        if(Waiting)Halt(Travel);
        else if(Follow(Match()->Grid.Snap(Threat-FVector(0,0,85)),Travel)||FVector::Dist2D(Threat,C->GetActorLocation())<170){bThreat=false;Path.Reset();}
        if(Now>=LookAt){LookAt=Now+.25f;
            // Finding the corner is a search of the whole map. From the same spot to the same spot it can only come out the same.
            const FVector From=C->Eye();if(From!=CornerFrom||Threat!=CornerTo){CornerFrom=From;CornerTo=Threat;CornerIs=Corner(Threat-FVector(0,0,85));}
            LookPoint=CornerIs;
        }
        Steer(LookPoint,Skill.Hand*.75f,Dt);
        return;
    }
    C->DoWalk(false);
    if(bPosted){
        if(!Waiting){NextPost();return;}
        Halt(Travel);
        const float Sweep=FMath::Sin(Now*.7f+Taste%7)*11;
        Steer(C->Eye()+FRotator(0,PostYaw+Sweep,0).Vector()*1000,Skill.Hand*.45f,Dt);
        return;
    }
    if(const FVector Off=Goal-AOperatorMatch::Feet(C);Follow(Goal,Travel)||(Off.Size2D()<70&&FMath::Abs(Off.Z)<90)){
        bPosted=true;Path.Reset();
        HoldUntil=Now+(bAttack?(Match()->Probing()?FMath::FRandRange(6.f,Depth==0?20.f:13.f):FMath::FRandRange(.4f,4.5f)*(Depth==0?.25f:1.f))*Rush:FMath::FRandRange(9.f,22.f))*Patience;
        if(FMath::FRand()<.25f)CrouchUntil=FMath::Min(HoldUntil,Now+5);
    }
    if(Now>=LookAt){LookAt=Now+.2f;LookPoint=Ahead(Goal);}
    Steer(LookPoint,Skill.Hand*.5f,Dt);
}

FVector AOperatorBot::Ahead(const FVector& End) const{
    const FVector Here=AOperatorMatch::Feet(Me());FVector At=PathAt<Path.Num()?Path[PathAt]:End;
    // Close to a corner, look along the next stretch so the gun is already up when it opens.
    if(PathAt+1<Path.Num()&&FVector::Dist2D(Here,At)<420)At+=(Path[PathAt+1]-At).GetSafeNormal()*260;
    FVector Way=At-Here;Way.Z*=.8f;
    return Me()->Eye()+Way.GetSafeNormal()*900-FVector(0,0,14);
}

// Neither policy uses enemy occupancy, hidden loot or the next objective.
void AOperatorBot::Evacuate(float Dt,FVector& Travel){
    auto* C=Me();auto* M=Match();const auto* S=GetWorld()->GetGameState<AOperatorState>();
    if(!S||S->Lifts.IsEmpty())return;
    const double Now=S->GetServerWorldTimeSeconds(),Left=S->ExtractEnds-Now;
    const FVector Here=AOperatorMatch::Feet(C);
    const double Speed=FMath::Max(1.f,CastChecked<UOperatorMovement>(C->GetCharacterMovement())->LoadoutSpeed());
    const bool Fighting=bVisible&&Target.IsValid();
    C->DoWalk(false);CrouchUntil=0;
    if(Fighting){FVector Ignore;Engage(Dt,Ignore);}
    if(!C->CanAct()||!M->Extracting())return;
    for(int32 I=0;I<S->Lifts.Num();++I){
        const auto& Lift=S->Lifts[I];const FVector Off=C->GetActorLocation()-Lift.Center;
        if(!OperatorTower::Inside(Off.X,Off.Y,Off.Z))continue;
        const double Ready=OperatorTower::ReadyAt(Lift.LastSealAt);
        if(!Lift.SealAt&&Now>=Ready&&Left>=OperatorTower::Boarding)M->LiftAction(C,S->TowerRound,I);
        if(Lift.SealAt>0||(Now<Ready&&Ready+OperatorTower::Boarding<=S->ExtractEnds)){
            if(Off.Size2D()>92)Travel=-Off.GetSafeNormal2D();else Halt(Travel);
            if(!Fighting&&bThreat)Steer(Threat,Skill.Hand,Dt);
            return;
        }
    }
    if(Now>=LiftReview){
        // Walk the actual paths once. Review if stuck, threatened or near the deadline.
        LiftReview=Now+(M->bTowerCover?1.5:3.0)+.07*C->Seat;
        const auto* Main=C->Gun->HasMain()?OperatorArmory::Gun(C->Gun->Held(0)):nullptr;
        double Best=1.e9;int32 Choice=INDEX_NONE;
        for(int32 I=0;I<S->Lifts.Num();++I){
            const auto& L=S->Lifts[I];TArray<FVector> Line;
            if(!M->Grid.Route(Here,L.Center,Taste,Line))continue;
            FVector From=Here;double Dist=0;
            for(const FVector& To:Line){Dist+=FVector::Dist(From,To);From=To;}
            Dist+=FVector::Dist(From,L.Center);
            const bool Unsafe=bThreat&&ThreatAge<3&&FVector::Dist2D(Threat,L.Center)<850;
            const double Score=OperatorTower::EscapeCost(Dist/Speed,L.SealAt-Now,Left,M->bTowerCover,Unsafe,Main?Main->Price:0,OperatorTower::ReadyAt(L.LastSealAt)-Now);
            if(Score<Best){Best=Score;Choice=I;}
        }
        if(Choice!=LiftGoal){Path.Reset();RouteAt=0;LookAt=0;LiftGoal=Choice;}
    }
    if(!S->Lifts.IsValidIndex(LiftGoal))return;
    const FVector To=S->Lifts[LiftGoal].Center;
    Follow(To,Travel);
    if(M->bTowerCover&&Path.IsValidIndex(PathAt)){
        double Distance=FVector::Dist(Here,Path[PathAt]);
        for(int32 K=PathAt+1;K<Path.Num();++K)Distance+=FVector::Dist(Path[K-1],Path[K]);
        const double Run=Distance/Speed;
        if(!Fighting&&!bSalvaged&&!C->Gun->HasMain()&&Now>=BlindUntil&&OperatorTower::CanPause(Left,Run,.4)){
            if(const auto* G=M->GunFor(C);G&&OperatorArmory::SlotOf(G->Site)==0&&
                FVector::DotProduct(C->GetActorForwardVector(),FVector(G->At)-Here)>=0){
                M->LiftAction(C,S->TowerRound,INDEX_NONE);bSalvaged=C->Gun->HasMain();
            }
        }
        // Hold one short burst for a nearby teammate crossing ahead.
        if(Fighting&&!bCovered&&OperatorTower::CanPause(Left,Run,.65)){
            for(TActorIterator<AOperatorCharacter> It(GetWorld());It;++It){
                if(*It==C||!C->IsFriend(*It)||!It->IsAlive())continue;
                const FVector Gap=AOperatorMatch::Feet(*It)-Here;
                if(Gap.Size()<460&&FVector::DotProduct(Gap,Travel)>0&&M->Grid.Clear(Here,Here+Gap)){
                    bCovered=true;CoverUntil=Now+.65;break;
                }
            }
        }
        if(Fighting&&Now<CoverUntil&&OperatorTower::CanPause(Left,Run,CoverUntil-Now))Halt(Travel);
    }
    if(!Fighting){
        if(Now>=LookAt){LookAt=float(Now)+.2f;LookPoint=Ahead(To);}
        Steer(LookPoint,Skill.Hand*.5f,Dt);
    }
}
