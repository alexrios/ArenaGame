// ArenaFramework
#pragma once
#include "CoreMinimal.h"
class UObject;
class USoundBase;
enum class EArenaSoundRange : uint8 { Footstep, Action, Weapon };
/** Shared distance/spatialization policy for world audio; UI/announcer remain 2D. */
namespace ArenaAudio
{
 ARENACORE_API void PlayWorld(const UObject* Context, USoundBase* Sound, const FVector& Location,
  EArenaSoundRange Range = EArenaSoundRange::Action, float Volume = 1.f);
}
