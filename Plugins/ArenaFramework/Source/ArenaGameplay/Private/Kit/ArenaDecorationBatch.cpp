// ArenaFramework
#include "Kit/ArenaDecorationBatch.h"
#include "Components/InstancedStaticMeshComponent.h"

AArenaDecorationBatch::AArenaDecorationBatch()
{
 PrimaryActorTick.bCanEverTick = false;
 bReplicates = false;
 Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Instances"));
 SetRootComponent(Instances);
 Instances->SetMobility(EComponentMobility::Static);
 Instances->SetCollisionProfileName(TEXT("NoCollision"));
 Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Instances->SetGenerateOverlapEvents(false);
 Instances->SetCanEverAffectNavigation(false);
 Instances->SetCastShadow(false);
}
