// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ArenaProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;

/**
 * Q3-style missile (g_missile.c): tiny sphere (Q3 point-traces; ~5 uu keeps gap
 * behavior identical), linear flight, direct-hit damage + radial falloff splash
 * `dmg x (1 - dist/radius)` with the +75 uu Z-lift knockback that pops targets
 * airborne. Radial includes the shooter - that IS the rocket jump.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaProjectile : public AActor
{
	GENERATED_BODY()

public:
	AArenaProjectile();

	virtual void PostInitializeComponents() override;

	// Set by the fire ability at spawn (server), before FinishSpawning.
	float DirectDamage = 100.0f;
	float SplashDamage = 100.0f;
	float SplashRadius = 375.0f;
	FGameplayTag DirectModTag;
	FGameplayTag SplashModTag;

	// Grenade mode: bounce off world, detonate on pawns or when the fuse expires.
	bool bBounces = false;
	float FuseTime = 0.0f;

	void SetSpeed(float Speed);
	void ConfigureBallistics(float GravityScale, bool bInBounces, float InFuseTime);

	// Server-set at spawn; replicated so late/remote clients dress the projectile.
	void InitVisuals(const TSoftObjectPtr<UStaticMesh>& InMesh, const TSoftObjectPtr<USoundBase>& InExplosionSound, int32 WeaponSlot = 5);

	UPROPERTY(VisibleAnywhere, Category = "Arena|Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Projectile")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	void Explode(AActor* DirectHitActor, const FVector& Location);

	// Explosion feedback on every machine, independent of actor replication order.
	// The projectile is destroyed immediately after this RPC. Reliable delivery
	// preserves the explosion notification when its actor channel closes.
	UFUNCTION(NetMulticast, Reliable)
	void MulticastExplodeFX(FVector Location, uint8 WeaponSlot);

	void OnFuseExpired();

	UFUNCTION()
	void OnRep_VisualMesh();

	UPROPERTY(ReplicatedUsing = OnRep_VisualMesh)
	TSoftObjectPtr<UStaticMesh> VisualMesh;

	UPROPERTY(Replicated)
	TSoftObjectPtr<USoundBase> ExplosionSound;

	UPROPERTY(ReplicatedUsing = OnRep_VisualMesh)
	uint8 VisualWeaponSlot = 5;

	bool bExploded = false;
	FTimerHandle FuseTimerHandle;
};
