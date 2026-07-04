// ArenaGame

#include "ArenaGameCharacter.h"

#include "Components/SkeletalMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AArenaGameCharacter::AArenaGameCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> BodyAnim(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));

	USkeletalMeshComponent* Body = GetMesh();
	if (BodyMesh.Succeeded())
	{
		Body->SetSkeletalMesh(BodyMesh.Object);
	}
	if (BodyAnim.Succeeded())
	{
		Body->SetAnimInstanceClass(BodyAnim.Class);
	}

	// Align the mannequin with the Q3-metric capsule (HalfHeight 88).
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
	Body->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	// First person: hide own body from the owning client (Q3 style); other
	// players see the full mannequin. FP arms come with the weapon pass (M2+).
	Body->SetOwnerNoSee(true);
}
