// ArenaGame

#include "ArenaGameGameMode.h"

#include "ArenaGameCharacter.h"

AArenaGameGameMode::AArenaGameGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultPawnClass = AArenaGameCharacter::StaticClass();
}
