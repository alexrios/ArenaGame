// ArenaFramework

#pragma once

#include "UObject/Interface.h"
#include "ArenaTeamAgentInterface.generated.h"

UINTERFACE(MinimalAPI)
class UArenaTeamAgentInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Minimal team identity for ArenaCore systems (damage execution) without
 * depending on gameplay classes. 255 = no team.
 */
class ARENACORE_API IArenaTeamAgentInterface
{
	GENERATED_BODY()

public:
	virtual uint8 GetArenaTeamId() const = 0;
};
