// ArenaFramework

#pragma once

#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "ArenaAttributeSet.generated.h"

/**
 * Standard GAS attribute accessor boilerplate, defined once for all Arena attribute sets.
 */
#define ARENA_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Base class for all Arena attribute sets.
 */
UCLASS(Abstract)
class ARENACORE_API UArenaAttributeSet : public UAttributeSet
{
	GENERATED_BODY()
};
