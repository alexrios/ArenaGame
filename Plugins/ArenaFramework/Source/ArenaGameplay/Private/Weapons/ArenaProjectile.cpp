// ArenaFramework

#include "Weapons/ArenaProjectile.h"
#include "Weapons/ArenaCombatEffect.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "AbilitySystemGlobals.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
#include "CollisionQueryParams.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "Audio/ArenaAudio.h"
#include "Player/ArenaCharacter.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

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

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComponent->SetupAttachment(CollisionSphere);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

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

void AArenaProjectile::ConfigureBallistics(float GravityScale, bool bInBounces, float InFuseTime)
{
	ProjectileMovement->ProjectileGravityScale = GravityScale;
	bBounces = bInBounces;
	FuseTime = InFuseTime;

	if (bBounces)
	{
		// Q3 grenade: bounce x0.65, rests when slow (g_missile.c:44-51).
		ProjectileMovement->bShouldBounce = true;
		ProjectileMovement->Bounciness = 0.65f;
		ProjectileMovement->BounceVelocityStopSimulatingThreshold = 125.0f; // 40 qu/s
	}

	if (HasAuthority() && FuseTime > 0.0f)
	{
		GetWorldTimerManager().SetTimer(FuseTimerHandle, this, &AArenaProjectile::OnFuseExpired, FuseTime, false);
	}
}

void AArenaProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AArenaProjectile, VisualMesh, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AArenaProjectile, VisualWeaponSlot, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AArenaProjectile, ExplosionSound, COND_InitialOnly);
}

void AArenaProjectile::InitVisuals(const TSoftObjectPtr<UStaticMesh>& InMesh, const TSoftObjectPtr<USoundBase>& InExplosionSound, int32 WeaponSlot)
{
	VisualWeaponSlot = static_cast<uint8>(WeaponSlot);
	VisualMesh = InMesh;
	ExplosionSound = InExplosionSound;
	OnRep_VisualMesh();
}

void AArenaProjectile::OnRep_VisualMesh()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (VisualWeaponSlot == 8)
	{
		// Plasma is an energy orb; OpenArena supplies no MD3 projectile for it.
		MeshComponent->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		MeshComponent->SetRelativeScale3D(FVector(0.14f));
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_CombatFX.M_CombatFX")))
		{
			UMaterialInstanceDynamic* Dynamic = MeshComponent->CreateDynamicMaterialInstance(0, Material);
			Dynamic->SetVectorParameterValue(TEXT("Color"), AArenaCombatEffect::WeaponColor(8));
		}
		return;
	}
	if (!VisualMesh.IsNull())
	{
		MeshComponent->SetStaticMesh(VisualMesh.LoadSynchronous());
	}
}

void AArenaProjectile::OnFuseExpired()
{
	Explode(nullptr, GetActorLocation());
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
	if (!HasAuthority())
	{
		return;
	}

	// Grenades bounce off the world and only contact-detonate on characters.
	if (bBounces && !Cast<ACharacter>(OtherActor))
	{
		return;
	}

	// Start splash visibility outside the contact surface; a trace on the face
	// can hit that same wall at distance zero and suppress exposed splash/rocket jumps.
	Explode(OtherActor, Hit.ImpactPoint + Hit.ImpactNormal * 2.0f);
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
			UArenaCombatStatics::ApplyKnockback(DirectHitActor, GetVelocity().GetSafeNormal(),
				DirectDamage * UArenaCombatStatics::GetDamageOutputMultiplier(SourceASC));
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

			// Q3 CanDamage: splash requires an unobstructed line to the target, so a
			// rocket on the other side of a thin wall/floor must not damage through it.
			FCollisionQueryParams LosParams(SCENE_QUERY_STAT(ArenaSplashLOS), false, this);
			LosParams.AddIgnoredActor(Target);
			FHitResult LosHit;
			if (GetWorld()->LineTraceSingleByChannel(LosHit, Location, Target->GetActorLocation(), ECC_Visibility, LosParams))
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
				UArenaCombatStatics::ApplyKnockback(Target, KnockDir,
					Damage * UArenaCombatStatics::GetDamageOutputMultiplier(SourceASC));
			}
		}
	}

	MulticastExplodeFX(Location, VisualWeaponSlot);
	Destroy();
}

void AArenaProjectile::MulticastExplodeFX_Implementation(FVector Location, uint8 WeaponSlot)
{
	AArenaCombatEffect::SpawnBurst(this, Location, AArenaCombatEffect::WeaponColor(WeaponSlot),
		WeaponSlot == 8 ? 24.0f : 100.0f, WeaponSlot == 8 ? 0.22f : 0.45f);
	if (USoundBase* Sound = ExplosionSound.LoadSynchronous())
	{
		ArenaAudio::PlayWorld(this, Sound, Location, EArenaSoundRange::Weapon);
	}
}
