// ArenaFramework

#include "Weapons/ArenaProjectile.h"

#include "AbilitySystemGlobals.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ArenaCharacter.h"

AArenaProjectile::AArenaProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	InitialLifeSpan = 15.0f; // Q3 rocket lifetime

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	SetRootComponent(CollisionSphere);
	CollisionSphere->InitSphereRadius(5.0f);
	CollisionSphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionSphere->SetNotifyRigidBodyCollision(true);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->ProjectileGravityScale = 0.0f; // rocket/plasma: linear (TR_LINEAR)
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->InitialSpeed = 2812.5f;
	ProjectileMovement->MaxSpeed = 0.0f;
}

void AArenaProjectile::SetSpeed(float Speed)
{
	ProjectileMovement->InitialSpeed = Speed;
	ProjectileMovement->Velocity = GetActorForwardVector() * Speed;
}

void AArenaProjectile::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	CollisionSphere->OnComponentHit.AddDynamic(this, &AArenaProjectile::OnHit);
	if (AActor* MyInstigator = GetInstigator())
	{
		CollisionSphere->IgnoreActorWhenMoving(MyInstigator, true); // no self-collision at muzzle
	}
}

void AArenaProjectile::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (HasAuthority())
	{
		Explode(OtherActor, Hit.ImpactPoint);
	}
}

void AArenaProjectile::Explode(AActor* DirectHitActor, const FVector& Location)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;

	UAbilitySystemComponent* SourceASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetInstigator());

	// Direct hit (full damage, directional knockback along flight path).
	if (DirectHitActor)
	{
		if (UAbilitySystemComponent* TargetASC =
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(DirectHitActor))
		{
			UArenaCombatStatics::ApplyArenaDamage(TargetASC, SourceASC, DirectDamage, DirectModTag);
			UArenaCombatStatics::ApplyKnockback(DirectHitActor, GetVelocity().GetSafeNormal(), DirectDamage);
		}
	}

	// Radial splash: dmg x (1 - dist/radius), skip the direct-hit actor (Q3 ignore),
	// INCLUDE the shooter - self splash at half damage + full knockback = rocket jump.
	if (SplashDamage > 0.0f && SplashRadius > 0.0f)
	{
		TArray<AActor*> Overlaps;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AArenaCharacter::StaticClass(), Overlaps);
		for (AActor* Target : Overlaps)
		{
			if (Target == DirectHitActor)
			{
				continue;
			}
			const float Dist = FVector::Dist(Target->GetActorLocation(), Location);
			if (Dist > SplashRadius)
			{
				continue;
			}
			const float Damage = SplashDamage * (1.0f - Dist / SplashRadius);
			if (Damage <= 0.0f)
			{
				continue;
			}

			if (UAbilitySystemComponent* TargetASC =
				UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target))
			{
				FGameplayTagContainer RadialTags;
				RadialTags.AddTag(ArenaGameplayTags::Damage_Radial);
				UArenaCombatStatics::ApplyArenaDamage(TargetASC, SourceASC, Damage, SplashModTag, RadialTags);

				// Q3 radial knockback: direction to target center +24 qu (75 uu) Z lift.
				const FVector KnockDir =
					(Target->GetActorLocation() + FVector(0, 0, 75.0f) - Location).GetSafeNormal();
				UArenaCombatStatics::ApplyKnockback(Target, KnockDir, Damage);
			}
		}
	}

	// TODO(M3): explosion GameplayCue (FX/sound/decal).
	Destroy();
}
