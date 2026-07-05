// ArenaGame

#include "ArenaGameCharacter.h"

AArenaGameCharacter::AArenaGameCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Manny dressing removed: AArenaCharacter::RefreshCharacterModel() drives
	// the visible body entirely from the OA MD3 pipeline (PMD_* data assets),
	// hiding GetMesh() once a model resolves - which it always does in
	// practice (CharacterModel defaults to "sarge", always batch-imported).
	// This class remains only as the project's configured pawn override.
}
