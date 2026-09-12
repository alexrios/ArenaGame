// ArenaFramework
#pragma once
#include "Animation/AnimInstance.h"
#include "ArenaRigAnimInstance.generated.h"
class UAnimSequence;

/** Independent locomotion and upper-body poses evaluated by Unreal's skeletal pipeline. */
UCLASS(Transient)
class ARENAGAMEPLAY_API UArenaRigAnimInstance : public UAnimInstance
{
 GENERATED_BODY()
public:
 UPROPERTY(Transient) TObjectPtr<UAnimSequence> LowerAnimation;
 UPROPERTY(Transient) TObjectPtr<UAnimSequence> UpperAnimation;
 int32 LowerA = 171, LowerB = 171, UpperA = 151, UpperB = 151;
 int32 LowerState = -1, UpperState = -1;
 float LowerAlpha = 0, UpperAlpha = 0, AimPitch = 0;
protected:
 virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
 virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
