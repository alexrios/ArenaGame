// ArenaFramework
#include "Player/ArenaRigAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"

namespace
{
struct FArenaRigProxy final : FAnimInstanceProxy
{
 using FAnimInstanceProxy::FAnimInstanceProxy;
 UAnimSequence* Lower = nullptr;
 UAnimSequence* Upper = nullptr;
 int32 LA=0, LB=0, UA=0, UB=0, LowerState=-1, UpperState=-1;
 int32 PreviousLowerState=-1, PreviousUpperState=-1;
 float LAlpha=0, UAlpha=0, Pitch=0, Step=0, Transition=1;
 TArray<FTransform> LastPose, TransitionPose;
 TArray<uint8> UpperBones;
 uint16 BoneSerial=0;
 int32 SpineIndex=INDEX_NONE;
 virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
 {
  FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
  const auto* Rig = CastChecked<UArenaRigAnimInstance>(Instance);
  Lower=Rig->LowerAnimation; Upper=Rig->UpperAnimation;
  LA=Rig->LowerA; LB=Rig->LowerB; UA=Rig->UpperA; UB=Rig->UpperB;
  LAlpha=Rig->LowerAlpha; UAlpha=Rig->UpperAlpha; Pitch=Rig->AimPitch;
  LowerState=Rig->LowerState; UpperState=Rig->UpperState; Step=DeltaSeconds;
 }
 static void Sample(UAnimSequence* Anim, int32 Frame, FPoseContext& Pose)
 {
  Pose.ResetToRefPose();
  FAnimationPoseData Data(Pose);
  const double Time=FMath::Clamp(Frame / 30.0, 0.0, double(Anim->GetPlayLength()));
  Anim->GetAnimationPose(Data, FAnimExtractContext(Time, false));
 }
 virtual bool Evaluate(FPoseContext& Output) override
 {
  if (!Lower || !Upper) { Output.ResetToRefPose(); return true; }
  FPoseContext LowerNext(Output), UpperNow(Output), UpperNext(Output);
  Sample(Lower, LA, Output); Sample(Lower, LB, LowerNext);
  Sample(Upper, UA, UpperNow); Sample(Upper, UB, UpperNext);
  const auto& Bones=Output.Pose.GetBoneContainer();
  if (BoneSerial!=Bones.GetSerialNumber() || UpperBones.Num()!=Output.Pose.GetNumBones())
  {
   BoneSerial=Bones.GetSerialNumber(); SpineIndex=INDEX_NONE;
   UpperBones.SetNum(Output.Pose.GetNumBones());
   const auto& Ref=Bones.GetReferenceSkeleton();
   for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
   {
    const FName Name=Ref.GetBoneName(Bones.MakeMeshPoseIndex(Bone).GetInt());
    UpperBones[Bone.GetInt()]=Name.ToString().StartsWith(TEXT("body_")) || Name==TEXT("head") || Name==TEXT("hand_r");
    if (Name==TEXT("spine_01")) SpineIndex=Bone.GetInt();
   }
   // LOD/model changes can reuse the same pose size with different bone indices.
   LastPose.Reset(); TransitionPose.Reset(); Transition=1;
  }
  const bool Changed=LowerState!=PreviousLowerState || UpperState!=PreviousUpperState;
  if (Changed && LastPose.Num()==Output.Pose.GetNumBones())
  {
   TransitionPose=LastPose; Transition=0;
  }
  Transition=FMath::Min(1.f, Transition+Step/.08f);
  LastPose.SetNum(Output.Pose.GetNumBones());
  for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
  {
   const bool IsUpper=UpperBones[Bone.GetInt()]!=0;
   FTransform Target;
   if (IsUpper) Target.Blend(UpperNow.Pose[Bone],UpperNext.Pose[Bone],UAlpha);
   else Target.Blend(Output.Pose[Bone],LowerNext.Pose[Bone],LAlpha);
   if (Bone.GetInt()==SpineIndex) Target.SetRotation(FRotator(Pitch,0,0).Quaternion()*Target.GetRotation());
   if (Transition<1 && TransitionPose.Num()==LastPose.Num())
   {
    FTransform Smoothed; Smoothed.Blend(TransitionPose[Bone.GetInt()],Target,Transition); Target=Smoothed;
   }
   Target.NormalizeRotation(); Output.Pose[Bone]=Target; LastPose[Bone.GetInt()]=Target;
  }
  PreviousLowerState=LowerState; PreviousUpperState=UpperState;
  return true;
 }
};
}
FAnimInstanceProxy* UArenaRigAnimInstance::CreateAnimInstanceProxy() { return new FArenaRigProxy(this); }
void UArenaRigAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
