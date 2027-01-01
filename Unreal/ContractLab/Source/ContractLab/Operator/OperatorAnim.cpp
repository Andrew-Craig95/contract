#include "OperatorAnim.h"
#include "OperatorWeaponData.h"
#include "ContractHandling.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"

namespace {
constexpr float CrouchDrop=43.f;        // How far the hips sink, cm.
constexpr float WalkReference=300.f;    // Speeds the source clips were captured at, cm/s.
constexpr float JogReference=560.f;

float Ease(float X){X=FMath::Clamp(X,0.f,1.f);return X*X*(3-2*X);}

/** How the left hand holds a long gun in first person, by weapon asset. Tools/fit_support.py closes it on the model. */
struct FSupportHold{const TCHAR* Gun;float Under;float Wrist[7];float Fingers[15][4];};
static const FSupportHold SupportHolds[]={
#include "OperatorSupport.inl"
};
static const FSupportHold* SupportOf(const UOperatorWeaponData& W){
    static const TArray<FName> Names=[]{TArray<FName> N;for(const auto& H:SupportHolds)N.Add(H.Gun);return N;}();
    const int32 I=Names.Find(W.GetFName());return I==INDEX_NONE?nullptr:&SupportHolds[I];
}

static FTransform WristOf(const FSupportHold& Hold){const float* H=Hold.Wrist;return FTransform(FQuat(H[3],H[4],H[5],H[6]).GetNormalized(),FVector(H[0],H[1],H[2]));}

struct FOperatorAnimProxy : FAnimInstanceProxy {
    FOperatorPose In;
    explicit FOperatorAnimProxy(UAnimInstance* I):FAnimInstanceProxy(I){}

    virtual void PreUpdate(UAnimInstance* I,float Dt) override{
        FAnimInstanceProxy::PreUpdate(I,Dt);
        In=CastChecked<UOperatorAnim>(I)->Pose;
    }
    static void Sample(const UAnimSequence* Clip,float Time,FPoseContext& Out){
        if(!Clip){Out.ResetToRefPose();return;}
        FAnimationPoseData Data(Out);
        Clip->GetAnimationPose(Data,FAnimExtractContext(double(FMath::Clamp(Time,0.f,Clip->GetPlayLength())),Clip->bEnableRootMotion));
    }
    static void BlendIn(FPoseContext& Base,const UAnimSequence* Clip,float Time,float Weight){
        if(!Clip||Weight<.001f)return;
        FPoseContext Next(Base);
        Sample(Clip,Time,Next);
        if(Weight>.999f){Base=Next;return;}
        BlendPose(Base,Next,Weight);
    }
    static void BlendPose(FPoseContext& Base,FPoseContext& Next,float Weight){
        FPoseContext Mixed(Base);
        FAnimationPoseData A(Base),B(Next),Result(Mixed);
        FAnimationRuntime::BlendTwoPosesTogether(A,B,1-Weight,Result);
        Base=Mixed;
    }
    static void Add(FPoseContext& Base,const UAnimSequence* Clip,float Time,float Weight){
        if(!Clip||Weight<.001f||Time<0||Time>=Clip->GetPlayLength()||!Clip->IsValidAdditive())return;
        FPoseContext Offset(Base,true);
        Sample(Clip,Time,Offset);
        FAnimationPoseData To(Base),From(Offset);
        FAnimationRuntime::AccumulateAdditivePose(To,From,Weight,Clip->GetAdditiveAnimType());
    }
    static FCompactPoseBoneIndex Find(const FCompactPose& P,const TCHAR* Name){
        const FBoneContainer& Bones=P.GetBoneContainer();
        const int32 Mesh=Bones.GetPoseBoneIndexForBoneName(FName(Name));
        return Mesh==INDEX_NONE?FCompactPoseBoneIndex(INDEX_NONE):Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
    }
    static FTransform Component(const FCompactPose& P,FCompactPoseBoneIndex I){
        FTransform T=P[I];
        for(auto Up=P.GetParentBoneIndex(I);Up.GetInt()!=INDEX_NONE;Up=P.GetParentBoneIndex(Up))T=T*P[Up];
        return T;
    }
    static FTransform ParentOf(const FCompactPose& P,FCompactPoseBoneIndex I){
        const auto Up=P.GetParentBoneIndex(I);
        return Up.GetInt()==INDEX_NONE?FTransform::Identity:Component(P,Up);
    }
    static void Place(FCompactPose& P,FCompactPoseBoneIndex I,const FTransform& Wanted){
        FTransform Local=Wanted.GetRelativeTransform(ParentOf(P,I));
        Local.NormalizeRotation();P[I]=Local;
    }

    FTransform GunIn(const FCompactPose& P) const{
        const auto Hand=Find(P,TEXT("hand_r"));
        return Hand.GetInt()==INDEX_NONE?FTransform::Identity:FTransform(In.Weapon->Seat)*In.Grip*Component(P,Hand);
    }
    /** Rotate a bone, and everything below it, in component space. */
    static void Turn(FCompactPose& P,FCompactPoseBoneIndex I,const FQuat& By){
        if(I.GetInt()==INDEX_NONE)return;
        const FQuat Parent=ParentOf(P,I).GetRotation();
        P[I].SetRotation((Parent.Inverse()*By*Parent*P[I].GetRotation()).GetNormalized());
    }
    /** Close the fingers of one hand the way they were fitted to this gun. */
    static void Close(FCompactPose& P,const UOperatorWeaponData& W,bool Right,float Weight,const FSupportHold* Hold=nullptr){
        if((W.Fingers.Num()!=30&&(!Hold||Right))||Weight<.01f)return;
        static const TCHAR* Names[]={TEXT("thumb"),TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")};
        for(int32 F=0;F<5;++F)for(int32 K=0;K<3;++K){
            const auto I=Find(P,*FString::Printf(TEXT("%s_0%d_%s"),Names[F],K+1,Right?TEXT("r"):TEXT("l")));if(I.GetInt()==INDEX_NONE)continue;
            const float* Q=Hold&&!Right?Hold->Fingers[F*3+K]:nullptr;
            P[I].SetRotation(FQuat::Slerp(P[I].GetRotation(),Q?FQuat(Q[0],Q[1],Q[2],Q[3]).GetNormalized():W.Fingers[(Right?15:0)+F*3+K],Weight).GetNormalized());
        }
    }
    bool Reloading() const{return In.ReloadAge>=0&&In.ReloadAge<In.Weapon->ReloadTime;}
    // Build the first-person support pose from the actual knuckles. Some rigs
    // have metacarpals between hand_l and *_01_l, so parent-local offsets are
    // not comparable. Work in wrist space, then place the hand in gun space.
    FTransform ForeEnd(const FCompactPose& P,FCompactPoseBoneIndex Wrist) const{
        const auto& W=*In.Weapon;
        if(const auto* Hold=In.bFirstPerson?SupportOf(W):nullptr){
            return WristOf(*Hold);
        }
        // A gun that has not been through the fitter yet.
        const FVector Fit=W.LeftHand.GetLocation();
        // Short receiver grips (MAC10, P90) have no separate fore-end here.
        if(!In.bFirstPerson||W.Grip!=EOperatorGrip::Rifle||W.Melee>0||Fit.Y<10||W.MuzzleAt.Y<=Fit.Y+10)return W.LeftHand;
        const auto Middle=Find(P,TEXT("middle_01_l"));
        const auto Index=Find(P,TEXT("index_01_l"));
        const auto Little=Find(P,TEXT("pinky_01_l"));
        if(Middle.GetInt()==INDEX_NONE||Index.GetInt()==INDEX_NONE||Little.GetInt()==INDEX_NONE)return W.LeftHand;
        const FTransform Hand=Component(P,Wrist);
        auto Joint=[&](FCompactPoseBoneIndex Bone){
            return Hand.InverseTransformPosition(Component(P,Bone).GetLocation());
        };
        const FVector Center=Joint(Middle),Across=Joint(Index)-Joint(Little);
        if(Center.IsNearlyZero()||(Center^Across).IsNearlyZero())return W.LeftHand;
        const FQuat Local=FRotationMatrix::MakeFromXY(Center,Across).ToQuat();
        // +X is shooter left, +Y downrange. Reach under from the left, palm
        // up, with the index ahead of the little finger and thumb on the left.
        const FQuat Target=FRotationMatrix::MakeFromXY(FVector(-.80,.60,-.14),FVector(.60,.80,0)).ToQuat();
        const FQuat TurnToGrip=(Target*Local.Inverse()).GetNormalized();
        // Keep the fitted longitudinal station. Offset the middle knuckle by
        // the handguard radius plus glove thickness, then solve back to wrist.
        const FVector Contact(-1.7,Fit.Y+8.,W.MuzzleAt.Z-4.25);
        return FTransform(TurnToGrip,Contact-TurnToGrip.RotateVector(Center));
    }
    /** The left hand through a reload, on the gun: from its hold to the magazine, away and back with it, a slap on the bolt, home. */
    FTransform Reach(const FCompactPose& P,const FTransform& Home) const{
        const auto& W=*In.Weapon;const float T=In.ReloadAge/W.ReloadTime;const FVector Cue=W.ReloadCues;const bool Pistol=W.Grip==EOperatorGrip::Pistol,Above=W.MagWay.Z<0;
        const auto Tip=Find(P,TEXT("middle_01_l")),A=Find(P,TEXT("index_01_l")),B=Find(P,TEXT("pinky_01_l"));if(Tip.GetInt()==INDEX_NONE||A.GetInt()==INDEX_NONE||B.GetInt()==INDEX_NONE)return Home;
        // The hand's own directions: along the fingers, and across towards the thumb.
        const FVector Along=P[Tip].GetTranslation().GetSafeNormal(),Raw=P[A].GetTranslation()-P[B].GetTranslation(),Across=(Raw-Along*(Raw|Along)).GetSafeNormal();
        const FQuat Own=FRotationMatrix::MakeFromXY(Along,Across).ToQuat();
        auto Palm=[&](const FVector& At,const FVector& Fingers,const FVector& Thumb,const FVector& Face,float Off,float Length=8.5f){   // Palm on a point, facing along Face.
            const FVector F=Fingers.GetSafeNormal(),S=(Thumb-F*(Thumb|F)).GetSafeNormal();
            return FTransform(FRotationMatrix::MakeFromXY(F,S).ToQuat()*Own.Inverse(),At-F*Length-Face*(Off+2.4f));
        };
        bool Shown;const FVector Move=W.MagMove(T,Shown)+W.Seat;
        // Left is +X here. From the left side, thumb towards the shooter. From above, over the top. Loose rounds sit on the fingertips of an open hand, so they can be seen.
        const FTransform Mag=W.BoltKind==EOperatorBolt::Cylinder?Palm(W.MagAt+Move,FVector(-.7f,.6f,.35f),FVector(.66f,.72f,.09f),FVector(.2f,-.3f,.93f),-.4f,15):Above?Palm(W.MagAt+Move,FVector(-1,.35f,-.1f),FVector(0,-1,0),FVector(0,0,-1),0):Palm(W.MagAt+Move,FVector(-.12f,.80f,.55f),FVector(0,-.55f,.8f),FVector(-1,0,0),W.MagHalf);
        const bool Pulls=W.BoltAt.X>0;   // A handle on the left is pulled. Otherwise the receiver gets a slap.
        // The slap lands low on the receiver, with the forearm under it. Any higher and the fist covers the crosshair.
        const FTransform Bolt=Pulls?Palm(W.Seat+W.BoltAt-FVector(0,W.BoltTravel*W.BoltPull(T,In.bEmpty),0),FVector(-.45f,.75f,.45f),FVector(0,-.5f,.8f),FVector(-1,0,-.25f),.2f):Palm(W.Seat+FVector(2.2f,4,3.2f),FVector(-.1f,.75f,.45f),FVector(0,-.45f,.75f),FVector(-1,0,0),1.f+3*FMath::Clamp(FMath::Abs(T-Cue.Z)/.05f,0.f,1.f));
        FTransform Now;Now.Blend(Home,Mag,Ease(T/FMath::Max(.05f,Cue.X-.02f)));
        if(Pistol){FTransform To;To.Blend(Now,Home,Ease((T-Cue.Y-.05f)/.2f));return To;}
        FTransform Slap,To;Slap.Blend(Now,Bolt,Ease((T-Cue.Y-.03f)/FMath::Max(.05f,Cue.Z-Cue.Y-.05f)));const float Back=Ease((T-Cue.Z-.02f)/.2f);To.Blend(Slap,Home,Back);
        if(In.bFirstPerson)To.AddToTranslation(FVector(5,-1,-7)*(4*Back*(1-Back)));   // Round the gun and up from below. Straight back would take the fingertips through the handguard.
        return To;
    }
    /** Put the left hand on the gun. Without a fitted grip, the reload clip's first frame holds the contact pose. */
    void Support(FPoseContext& Out) const{
        const auto& W=*In.Weapon;Close(Out.Pose,W,true,1);if(!W.ReloadClip)return;
        const bool Fitted=W.Fingers.Num()==30;float Weight=1;
        const bool Works=Fitted&&W.MagazineModel&&Reloading();
        if(!Works&&Reloading()){const float T=In.ReloadAge/W.ReloadTime;Weight=FMath::Max(1-Ease(T/.09f),Ease((T-.9f)/.1f));}
        if(!In.bFirstPerson&&In.EquipAge<W.EquipTime)Weight*=Ease((In.EquipAge/W.EquipTime-.7f)/.3f);
        if(Weight<.01f)return;
        FPoseContext Touch(Out);Sample(W.ReloadClip,0,Touch);
        FCompactPose& P=Out.Pose;
        const auto U=Find(P,TEXT("upperarm_l")),L=Find(P,TEXT("lowerarm_l")),H=Find(P,TEXT("hand_l"));
        if(U.GetInt()==INDEX_NONE||L.GetInt()==INDEX_NONE||H.GetInt()==INDEX_NONE)return;
        FTransform Upper=Component(P,U),Lower=Component(P,L),Hand=Component(P,H);
        const FTransform Home=Fitted||(In.bFirstPerson&&SupportOf(W))?ForeEnd(Touch.Pose,H):Component(Touch.Pose,H).GetRelativeTransform(GunIn(Touch.Pose));
        const FTransform Contact=(Works?Reach(P,Home):Home)*GunIn(P);
        FTransform Goal;Goal.Blend(Hand,Contact,Weight);
        const FVector Elbow=Lower.GetLocation();
        AnimationCore::SolveTwoBoneIK(Upper,Lower,Hand,Elbow,Goal.GetLocation(),false,1,1);
        Hand.SetRotation(Goal.GetRotation());
        Place(P,U,Upper);Place(P,L,Lower);Place(P,H,Hand);
        TArray<bool,TInlineAllocator<128>> Below;Below.SetNumZeroed(P.GetNumBones());
        for(const auto I:P.ForEachBoneIndex()){
            const auto Up=P.GetParentBoneIndex(I);
            if(Up.GetInt()==INDEX_NONE||(Up!=H&&!Below[Up.GetInt()]))continue;
            Below[I.GetInt()]=true;FTransform Finger;Finger.Blend(P[I],Touch.Pose[I],Weight);P[I]=Finger;
        }
        if(Works){const float T=In.ReloadAge/W.ReloadTime;Weight=FMath::Max(1-Ease(T/.1f),Ease((T-.76f)/.16f));}   // The fitted fingers are for the hold only.
        Close(P,W,false,Weight,In.bFirstPerson?SupportOf(W):nullptr);
    }
    // The view arms have no visible torso. Bring the virtual left shoulder along
    // with the elbow instead of stretching the sleeve or sliding the palm.
    static void TuckSupportArm(const FCompactPose& P,FCompactPoseBoneIndex H,
                               FTransform& Upper,FTransform& Lower,const FTransform& Hand,float Weight){
        const FTransform& Rest=P.GetBoneContainer().GetRefPoseTransform(H);
        const FVector Axis=Rest.GetTranslation()*Lower.GetScale3D();
        const double Length=Axis.Size();
        if(Length<1.)return;

        // The fitted glove says where its own forearm would lie with a straight wrist.
        const FQuat Neutral=Hand.GetRotation()*Rest.GetRotation().Inverse();
        const FVector Straight=-Neutral.RotateVector(Axis/Length);
        // View-rig axes are left, forward, up. A forearm runs back to the shoulder, so the
        // elbow is mostly behind the hand, out to the left and below it. Straight under the
        // hand it looks like a post with a fist on top.
        // Each grip turns the hand a little differently, so go only as far as its wrist can bend.
        static const FVector Wish=FVector(.60,-.65,-.45).GetSafeNormal();   // Tools/fit_support.py turns the hands for the same direction.
        constexpr double Most=UE_DOUBLE_PI*30/180;
        const double Bend=FMath::Acos(FMath::Clamp(Straight|Wish,-1.,1.));
        const FVector Away=Bend>Most?FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenNormals(Straight,Wish),Most/Bend).RotateVector(Straight):Wish;
        const FVector Wrist=Hand.GetLocation();
        const FVector Tucked=Wrist+Away*Length;
        const FVector Elbow=FMath::Lerp(Lower.GetLocation(),Tucked,double(Weight));
        const FVector Forward=(Wrist-Elbow).GetSafeNormal();
        if(Forward.IsNearlyZero())return;

        // The old animation's forearm roll belongs to a different hand pose.
        // Start at the fitted glove's neutral wrist, then swing onto the new
        // forearm axis. Through a reload as well, or the wrist is wrung like a cloth.
        Lower.SetRotation((FQuat::FindBetweenNormals(-Straight,Forward)*Neutral).GetNormalized());
        Upper.AddToTranslation(Elbow-Lower.GetLocation());
        Lower.SetLocation(Elbow);
    }
    /**
     * First person is framed by the gun, not the head: at rest it sits on the component origin
     * with the barrel exactly along the view. Clips move it by a share of their own motion,
     * so a reload can't carry it off the screen. Sideways drift is reversed: the source
     * clips pull the magazine well away from the centre, and here it should come into view.
     */
    void Frame(FCompactPose& P,const FTransform& Held) const{
        const FTransform Gun=GunIn(P);
        const FQuat Swing=FQuat::Slerp(FQuat::Identity,(Gun.GetRotation()*Held.GetRotation().Inverse()).GetNormalized(),.62f);
        const FVector Drift=(Gun.GetLocation()-Held.GetLocation())*FVector(-.35f,.4f,.7f);
        const float Up=ContractHandling::Lowered(In.EquipAge,In.Weapon->EquipTime,In.RaiseFrom,In.Lower);   // Down and up again on a swap: just out of sight, so that most of the way can be seen.
        const FQuat Low(FVector::XAxisVector,FMath::DegreesToRadians(-24*Up));
        float Busy=0;
        FTransform Wanted(Low*Swing,Drift+FVector(0,-2.5f*Up,-15*Up));
        if(In.Weapon->MagazineModel&&Reloading()){
            // Lifted and rolled, so the work on the magazine can be seen: a pistol further, since the other hand hides its short grip. A long gun sinks again for the bolt. It jolts as the magazine seats and as the bolt goes home.
            const float T=In.ReloadAge/In.Weapon->ReloadTime,Show=Ease(T/.13f)*(1-Ease((T-.76f)/.2f));const bool Above=In.Weapon->MagWay.Z<0,Pistol=In.Weapon->Grip==EOperatorGrip::Pistol,Drum=In.Weapon->BoltKind==EOperatorBolt::Cylinder,Mag=Pistol&&!Drum;
            // How far a long gun sinks for the bolt. A handle on the left goes up with the muzzle, the more the further forward it sits.
            const float Sink=(In.Weapon->BoltAt.X>0?3+.46f*float(In.Weapon->BoltAt.Y):4)*Ease((T-In.Weapon->ReloadCues.Y)/FMath::Max(.05f,In.Weapon->ReloadCues.Z-In.Weapon->ReloadCues.Y-.03f));
            Busy=Show;
            auto Jolt=[&](float At,float Size){const float S=(T-At)*In.Weapon->ReloadTime;return S<0?0:Size*FMath::Exp(-S*16)*FMath::Cos(S*30);};
            const float Seat=Jolt(In.Weapon->ReloadCues.Y,1),Home=Jolt(In.Weapon->ReloadCues.Z,1);
            const FQuat Tilt=FQuat(FVector::XAxisVector,FMath::DegreesToRadians((Above?-6:Mag?30:Drum?24:15)*Show+2.2f*Seat))*FQuat(FVector::YAxisVector,FMath::DegreesToRadians((Above?14:Mag?-62:-32)*Show+3.f*Home));
            Wanted=FTransform(Tilt)*Wanted*FTransform(FVector((Pistol?3:5)*Show,(Mag?3:Drum?-2:0)*Show,(Above?-4.8f:Mag?3.6f:Drum?2.5f:9-Sink)*Show+1.1f*Seat));
        }
        const FTransform Shift=Gun.Inverse()*Wanted;
        const TCHAR* Arm[2][3]={{TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l")},{TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r")}};
        FTransform Hands[2];FVector Elbows[2];
        for(int32 S=0;S<2;++S){
            const auto L=Find(P,Arm[S][1]),H=Find(P,Arm[S][2]);if(L.GetInt()==INDEX_NONE||H.GetInt()==INDEX_NONE)return;
            Hands[S]=Component(P,H)*Shift;Elbows[S]=(Component(P,L)*Shift).GetLocation()-FVector(0,0,14);
        }
        // The torso stays upright and below the eye. Turning it with the gun would swing a shoulder into view.
        const FCompactPoseBoneIndex Root(0);
        P[Root].AddToTranslation(FVector(0,0,-17)-Held.GetLocation());
        for(int32 S=0;S<2;++S){
            const auto U=Find(P,Arm[S][0]),L=Find(P,Arm[S][1]),H=Find(P,Arm[S][2]);
            FTransform Upper=Component(P,U),Lower=Component(P,L),Hand=Component(P,H);
            // Busy with a magazine, the left arm comes from lower down, or the open end of its sleeve would show.
            if(!S&&Busy>0){const FVector Drop=FVector(2,-12,-20)*Busy;for(auto* B:{&Upper,&Lower,&Hand})B->AddToTranslation(Drop);Elbows[S]=FMath::Lerp(Elbows[S],Upper.GetLocation()+FVector(12,10,-45),Busy);}
            AnimationCore::SolveTwoBoneIK(Upper,Lower,Hand,Elbows[S],Hands[S].GetLocation(),true,.97,1.35);
            Hand.SetRotation(Hands[S].GetRotation());Hand.SetLocation(Hands[S].GetLocation());
            if(S==0&&In.Weapon->Grip==EOperatorGrip::Rifle&&In.Weapon->Melee<=0&&P.GetParentBoneIndex(H)==L){
                TuckSupportArm(P,H,Upper,Lower,Hand,1.f-Busy);
            }
            Place(P,U,Upper);Place(P,L,Lower);Place(P,H,Hand);
        }
    }

    /** Eight-way locomotion. All clips are read at the same point in the stride. */
    void Travel(FPoseContext& Out) const{
        const auto& W=*In.Weapon;
        const float Speed=In.Velocity.Size();
        if(Speed<4||W.Walk.Num()!=8||W.Jog.Num()!=8||W.WalkStride.Num()!=8||W.JogStride.Num()!=8)return;
        const float Slot=FMath::Fmod(FMath::Atan2(In.Velocity.Y,In.Velocity.X)/(2*PI)*8+8,8.f);
        const int32 First=int32(Slot)%8,Second=(First+1)%8;
        auto Clip=[&](bool Jog,int32 I,FPoseContext& Pose){
            const auto& S=(Jog?W.JogStride:W.WalkStride)[I];
            const UAnimSequence* Seq=(Jog?W.Jog:W.Walk)[I];
            if(!Seq){Pose.ResetToRefPose();return;}
            Sample(Seq,FMath::Frac((S.Y+In.Gait)/FMath::Max(1.,S.X))*Seq->GetPlayLength(),Pose);
        };
        auto Direction=[&](bool Jog,FPoseContext& Pose){
            Clip(Jog,First,Pose);
            const float Mix=Slot-FMath::FloorToFloat(Slot);
            if(Mix>.01f){FPoseContext Other(Pose);Clip(Jog,Second,Other);BlendPose(Pose,Other,Mix);}
        };
        FPoseContext Moving(Out);
        const float Run=Ease((Speed-WalkReference)/(JogReference*.8f-WalkReference));
        Direction(Run>.99f,Moving);
        if(Run>.01f&&Run<=.99f){FPoseContext Fast(Out);Direction(true,Fast);BlendPose(Moving,Fast,Run);}
        BlendPose(Out,Moving,Ease(Speed/150.f));
    }
    /** Blend one-shot arm actions onto a held pose. */
    void Act(FPoseContext& Pose) const{
        const auto& W=*In.Weapon;
        if(!In.bFirstPerson&&W.Equip&&In.EquipAge<W.EquipTime){
            // The source clip starts slung. Only its last part, where the gun arrives, is used.
            const float T=In.EquipAge/W.EquipTime,Length=W.Equip->GetPlayLength();
            BlendIn(Pose,W.Equip,Length*FMath::Lerp(.35f,.95f,T),1-Ease((T-.65f)/.35f));
        }
        if(W.ReloadClip&&Reloading()&&!(In.bFirstPerson&&W.MagazineModel)){
            const float T=In.ReloadAge/W.ReloadTime;   // With a magazine to handle, the shared clip only moves the body a little.
            BlendIn(Pose,W.ReloadClip,T*W.ReloadClip->GetPlayLength(),Ease(T/.09f)*(1-Ease((T-.88f)/.12f))*(W.MagazineModel?.4f:1.f));
        }
    }
    virtual bool Evaluate(FPoseContext& Out) override{
        if(!In.Weapon||!In.Weapon->Idle){Out.ResetToRefPose();return true;}
        const auto& W=*In.Weapon;
        Sample(W.Idle,FMath::Fmod(In.Clock,W.Idle->GetPlayLength()),Out);
        const FTransform Held=GunIn(Out.Pose);
        if(In.bFirstPerson){
            Act(Out);
            Add(Out,W.Fire,In.ShotAge,.3f);
            Support(Out);
            Frame(Out.Pose,Held);
            return true;
        }
        FPoseContext Upper(Out);
        Upper=Out;
        Act(Upper);
        Travel(Out);
        BlendIn(Out,W.Air,W.Air?FMath::Fmod(In.Clock,W.Air->GetPlayLength()):0,In.Air);

        FCompactPose& P=Out.Pose;
        const auto Spine=Find(P,TEXT("spine_01"));
        if(Spine.GetInt()!=INDEX_NONE){
            // Keep the chest and gun on target while the hips follow the legs.
            const FQuat Chest=Component(Upper.Pose,Spine).GetRotation();
            TArray<bool,TInlineAllocator<128>> Mask;Mask.SetNumZeroed(P.GetNumBones());
            for(const auto I:P.ForEachBoneIndex()){
                const auto Up=P.GetParentBoneIndex(I);
                Mask[I.GetInt()]=I==Spine||(Up.GetInt()!=INDEX_NONE&&Mask[Up.GetInt()]);
                if(Mask[I.GetInt()])P[I]=Upper.Pose[I];
            }
            P[Spine].SetRotation((ParentOf(P,Spine).GetRotation().Inverse()*Chest).GetNormalized());
        }
        Add(Out,W.Fire,In.ShotAge,1);
        Add(Out,In.Flinch,In.FlinchAge,.85f);
        // The source pose holds the gun several degrees off the line of sight. Bring the barrel
        // onto it, add the player's pitch, and share the bend between the spine bones.
        const TCHAR* Column[]={TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),TEXT("spine_05")};
        const float Part=1.f/UE_ARRAY_COUNT(Column);
        const FQuat Level=FQuat::FindBetweenNormals(Held.GetUnitAxis(EAxis::Y),FVector::YAxisVector);
        const FQuat Bend=FQuat(FVector::XAxisVector,FMath::DegreesToRadians(In.Pitch*Part))*FQuat::Slerp(FQuat::Identity,Level,Part);
        for(const TCHAR* Name:Column)Turn(P,Find(P,Name),Bend);
        Turn(P,Find(P,TEXT("head")),FQuat::Slerp(FQuat::Identity,Level.Inverse(),.75f));
        Support(Out);
        if(In.Crouch>.001f)Sink(P,Ease(In.Crouch)*CrouchDrop);
        return true;
    }
    /** Lower the hips and bend both knees so the feet stay where the clip put them. */
    static void Sink(FCompactPose& P,float Drop){
        const auto Pelvis=Find(P,TEXT("pelvis"));if(Pelvis.GetInt()==INDEX_NONE)return;
        FTransform Feet[2];
        const TCHAR* Legs[2][3]={{TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l")},{TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r")}};
        for(int32 S=0;S<2;++S){const auto F=Find(P,Legs[S][2]);if(F.GetInt()==INDEX_NONE)return;Feet[S]=Component(P,F);}
        FTransform Hip=Component(P,Pelvis);
        Hip.AddToTranslation(FVector(0,-Drop*.22f,-Drop));Place(P,Pelvis,Hip);
        for(int32 S=0;S<2;++S){
            const auto T=Find(P,Legs[S][0]),C=Find(P,Legs[S][1]),F=Find(P,Legs[S][2]);
            FTransform Thigh=Component(P,T),Calf=Component(P,C),Foot=Component(P,F);
            const FVector Knee=(Thigh.GetLocation()+Feet[S].GetLocation())*.5f+FVector(S?-14:14,90,0);
            AnimationCore::SolveTwoBoneIK(Thigh,Calf,Foot,Knee,Feet[S].GetLocation(),false,1,1);
            Foot.SetRotation(Feet[S].GetRotation());
            Place(P,T,Thigh);Place(P,C,Calf);Place(P,F,Foot);
        }
    }
};
}
bool UOperatorAnim::SupportHold(const UOperatorWeaponData& W,FTransform& Wrist,float& Under){const auto* Hold=SupportOf(W);if(Hold){Wrist=WristOf(*Hold);Under=Hold->Under;}return Hold!=nullptr;}
FAnimInstanceProxy* UOperatorAnim::CreateAnimInstanceProxy(){return new FOperatorAnimProxy(this);}
