#include "OperatorAnim.h"
#include "OperatorWeaponData.h"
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
    static void Close(FCompactPose& P,const UOperatorWeaponData& W,bool Right,float Weight){
        if(W.Fingers.Num()!=30||Weight<.01f)return;
        static const TCHAR* Names[]={TEXT("thumb"),TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")};
        for(int32 F=0;F<5;++F)for(int32 K=0;K<3;++K){
            const auto I=Find(P,*FString::Printf(TEXT("%s_0%d_%s"),Names[F],K+1,Right?TEXT("r"):TEXT("l")));if(I.GetInt()==INDEX_NONE)continue;
            P[I].SetRotation(FQuat::Slerp(P[I].GetRotation(),W.Fingers[(Right?15:0)+F*3+K],Weight).GetNormalized());
        }
    }
    /** Put the left hand on the gun. Without a fitted grip, the reload clip's first frame holds the contact pose. */
    void Support(FPoseContext& Out) const{
        const auto& W=*In.Weapon;Close(Out.Pose,W,true,1);if(!W.ReloadClip)return;
        const bool Fitted=W.Fingers.Num()==30;float Weight=1;
        if(In.ReloadAge>=0&&In.ReloadAge<W.ReloadTime){const float T=In.ReloadAge/W.ReloadTime;Weight=FMath::Max(1-Ease(T/.09f),Ease((T-.9f)/.1f));}
        if(!In.bFirstPerson&&In.EquipAge<W.EquipTime)Weight*=Ease((In.EquipAge/W.EquipTime-.7f)/.3f);
        if(Weight<.01f)return;
        FPoseContext Touch(Out);Sample(W.ReloadClip,0,Touch);
        FCompactPose& P=Out.Pose;
        const auto U=Find(P,TEXT("upperarm_l")),L=Find(P,TEXT("lowerarm_l")),H=Find(P,TEXT("hand_l"));
        if(U.GetInt()==INDEX_NONE||L.GetInt()==INDEX_NONE||H.GetInt()==INDEX_NONE)return;
        FTransform Upper=Component(P,U),Lower=Component(P,L),Hand=Component(P,H);
        const FTransform Contact=(Fitted?W.LeftHand:Component(Touch.Pose,H).GetRelativeTransform(GunIn(Touch.Pose)))*GunIn(P);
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
        Close(P,W,false,Weight);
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
        const float Up=1-Ease(In.EquipAge/FMath::Max(.05f,In.Weapon->EquipTime));   // Raised from below on a swap.
        const FQuat Low(FVector::XAxisVector,FMath::DegreesToRadians(-38*Up));
        const FTransform Wanted(Low*Swing,Drift+FVector(0,-4*Up,-24*Up));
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
            AnimationCore::SolveTwoBoneIK(Upper,Lower,Hand,Elbows[S],Hands[S].GetLocation(),true,.97,1.35);
            Hand.SetRotation(Hands[S].GetRotation());Hand.SetLocation(Hands[S].GetLocation());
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
        if(W.ReloadClip&&In.ReloadAge>=0&&In.ReloadAge<W.ReloadTime){
            const float T=In.ReloadAge/W.ReloadTime;
            BlendIn(Pose,W.ReloadClip,T*W.ReloadClip->GetPlayLength(),Ease(T/.09f)*(1-Ease((T-.88f)/.12f)));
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
FAnimInstanceProxy* UOperatorAnim::CreateAnimInstanceProxy(){return new FOperatorAnimProxy(this);}
