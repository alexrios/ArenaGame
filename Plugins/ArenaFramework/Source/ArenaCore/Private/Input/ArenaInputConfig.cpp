// ArenaFramework

#include "Input/ArenaInputConfig.h"

const UInputAction* UArenaInputConfig::FindNativeInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound) const
{
	for (const FArenaInputAction& Action : NativeInputActions)
	{
		if (Action.InputAction && Action.InputTag == InputTag)
		{
			return Action.InputAction;
		}
	}

	if (bLogNotFound)
	{
		UE_LOG(LogTemp, Error, TEXT("Can't find NativeInputAction for tag [%s] on InputConfig [%s]."),
			*InputTag.ToString(), *GetNameSafe(this));
	}
	return nullptr;
}

const UInputAction* UArenaInputConfig::FindAbilityInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound) const
{
	for (const FArenaInputAction& Action : AbilityInputActions)
	{
		if (Action.InputAction && Action.InputTag == InputTag)
		{
			return Action.InputAction;
		}
	}

	if (bLogNotFound)
	{
		UE_LOG(LogTemp, Error, TEXT("Can't find AbilityInputAction for tag [%s] on InputConfig [%s]."),
			*InputTag.ToString(), *GetNameSafe(this));
	}
	return nullptr;
}
