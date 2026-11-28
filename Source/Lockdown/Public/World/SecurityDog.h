#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/LockdownTypes.h"
#include "SecurityDog.generated.h"

class UStaticMeshComponent;
class UHealthComponent;
class USightComponent;
class UMaterialInstanceDynamic;
class UParticleSystem;
class USoundBase;

/**
 * Robot dog that guards a spot. Once its USightComponent is alerted it chases the player over the nav mesh
 * (AAIController::MoveToLocation) and bites in melee range; when it loses the player it walks back home.
 */
UCLASS()
class LOCKDOWN_API ASecurityDog : public ACharacter
{
	GENERATED_BODY()

public:
	ASecurityDog();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UStaticMeshComponent> EyeMesh;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> LegMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<USightComponent> SightComponent;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog", meta = (ClampMin = "1"))
	float MaxHealth = 75.f;

	/** Slower than the player (600) so running away is an option. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog")
	float ChaseSpeed = 480.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog")
	float ReturnSpeed = 250.f;

	/** Centre-to-centre distance at which a bite lands. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog")
	float BiteRange = 150.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog")
	float BiteDamage = 15.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog", meta = (ClampMin = "0.1"))
	float BiteCooldown = 1.f;

	/** Seconds between chase path updates. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog", meta = (ClampMin = "0.05"))
	float RepathInterval = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Dog")
	float AcceptanceRadius = 60.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	FLinearColor BodyColor = FLinearColor(0.12f, 0.13f, 0.16f);

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	FLinearColor IdleColor = FLinearColor(0.f, 0.9f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	FLinearColor SuspiciousColor = FLinearColor(1.f, 0.8f, 0.f);

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	FLinearColor AlertColor = FLinearColor(1.f, 0.03f, 0.03f);

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	TObjectPtr<UParticleSystem> DeathEffect;

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	TObjectPtr<USoundBase> DeathSound;

	UPROPERTY(EditAnywhere, Category = "Lockdown|FX")
	TObjectPtr<USoundBase> BiteSound;

private:
	UFUNCTION()
	void HandleSightChanged(ESightState NewState);

	UFUNCTION()
	void HandleDeath();

	void Chase();
	void TryBite();
	class AAIController* GetAI() const;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EyeMID;

	FTimerHandle ChaseTimer;
	FVector HomeLocation = FVector::ZeroVector;
	float LastBiteTime = -1000.f;
	bool bIsDead = false;
};
