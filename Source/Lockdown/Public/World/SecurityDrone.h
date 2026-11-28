#pragma once

#include "CoreMinimal.h"
#include "World/Turret.h"
#include "SecurityDrone.generated.h"

class UStaticMeshComponent;

/**
 * Flying turret: slowly loops through PatrolPoints while idle and hovers in place to shoot once it sees the player.
 * Vision, firing, health, explosion and terminal shutdown all come from ATurret.
 */
UCLASS()
class LOCKDOWN_API ASecurityDrone : public ATurret
{
	GENERATED_BODY()

public:
	ASecurityDrone();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UStaticMeshComponent> LeftRotor;

	UPROPERTY(VisibleAnywhere, Category = "Lockdown|Components")
	TObjectPtr<UStaticMeshComponent> RightRotor;

	/** Patrol waypoints relative to the placed drone; the start position is always the first stop. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone", meta = (MakeEditWidget = "true"))
	TArray<FVector> PatrolPoints;

	/** cm/s */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone", meta = (ClampMin = "1"))
	float PatrolSpeed = 200.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone", meta = (ClampMin = "0"))
	float PauseAtPoint = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone")
	float BodyTurnSpeed = 2.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone")
	float BobHeight = 12.f;

	/** Radians/second of the bob sine. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone")
	float BobSpeed = 2.f;

	/** Disabled drones sink this many cm/s until they hit the floor. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Drone")
	float FallSpeed = 300.f;

private:
	void UpdatePatrol(float DeltaSeconds);
	void UpdateFall(float DeltaSeconds);

	TArray<FVector> WorldRoute;
	int32 RouteIndex = 0;
	float PauseRemaining = 0.f;
	float BobPhase = 0.f;
	float CurrentBob = 0.f;
	bool bLanded = false;
};
