// ArenaFramework

#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "ArenaCharacterMovementComponent.generated.h"

/**
 * Arena movement: CMC tuned toward Q3 conventions (1 qu = 3.125 uu).
 *
 * Reference targets (bg_pmove.c / bg_local.h, converted):
 *  - Run speed 320 ups -> 1000 uu/s          - Gravity 800 -> 2500 uu/s^2
 *  - Jump velocity 270 -> ~845 uu/s (Z SET)  - Step height 18 qu -> 56 uu
 *  - Ground accel 10, friction 6             - Air accelerate 1.0 (PM_Accelerate rule)
 *
 * M1 implements: Q3 air-acceleration (dot-product rule) in falling physics,
 * knockback friction-lockout window, AddArenaImpulse API, tunables.
 */
UCLASS()
class ARENACORE_API UArenaCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UArenaCharacterMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
