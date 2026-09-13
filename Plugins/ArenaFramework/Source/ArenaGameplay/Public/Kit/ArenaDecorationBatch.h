// ArenaFramework
#pragma once
#include "GameFramework/Actor.h"
#include "ArenaDecorationBatch.generated.h"

class UInstancedStaticMeshComponent;

/** Static, noninteractive presentation pieces sharing a mesh and material. */
UCLASS()
class ARENAGAMEPLAY_API AArenaDecorationBatch : public AActor
{
 GENERATED_BODY()
public:
 AArenaDecorationBatch();
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arena|Presentation")
 TObjectPtr<UInstancedStaticMeshComponent> Instances;
};
