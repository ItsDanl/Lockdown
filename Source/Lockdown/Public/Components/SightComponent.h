#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/LockdownTypes.h"
#include "SightComponent.generated.h"

class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSightStateChanged, ESightState, NewState);

/**
 * Vision shared by every enemy: a cone + line-of-sight check from an eye component, run on a timer.
 * Seen -> Suspicious, after ReactionDelay -> Alerted, after LoseSightTime unseen -> Idle.
 * The cone only matters for acquiring the player; once suspicious it tracks in 360 degrees.
 */
UCLASS(ClassGroup = (Lockdown), meta = (BlueprintSpawnableComponent))
class LOCKDOWN_API USightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USightComponent();

	/** Component whose location/forward vector is the eye. Defaults to the owner's root. */
	void SetEye(USceneComponent* InEye) { Eye = InEye; }

	/** Disabled sight forgets the target and stops checking. */
	void SetSightEnabled(bool bEnabled);

	ESightState GetState() const { return State; }

	/** Last seen player location plus LeadTime of velocity. */
	const FVector& GetAimLocation() const { return AimLocation; }

	APawn* GetTarget() const { return Target.Get(); }

	/** True if the player was seen within the last couple of checks (never act on stale sight). */
	bool HasFreshSight() const;

	UPROPERTY(BlueprintAssignable, Category = "Lockdown|Sight")
	FOnSightStateChanged OnStateChanged;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight")
	float DetectionRange = 2000.f;

	/** Half-angle of the vision cone in degrees. */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight", meta = (ClampMin = "1", ClampMax = "180"))
	float HalfAngleDegrees = 45.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight")
	float ReactionDelay = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight")
	float LoseSightTime = 2.f;

	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight", meta = (ClampMin = "0.02"))
	float CheckInterval = 0.1f;

	/** Seconds of target velocity added to the aim point (0 = no lead). */
	UPROPERTY(EditAnywhere, Category = "Lockdown|Sight")
	float LeadTime = 0.12f;

protected:
	virtual void BeginPlay() override;

private:
	void Check();
	APawn* FindLivingPlayer() const;
	bool IsInCone(const FVector& EyeLocation, const FVector& TargetLocation) const;
	bool HasLineOfSight(const FVector& EyeLocation, AActor* TargetActor) const;
	void SetState(ESightState NewState);
	USceneComponent* GetEye() const;

	UPROPERTY()
	TObjectPtr<USceneComponent> Eye;

	FTimerHandle CheckTimer;
	ESightState State = ESightState::Idle;
	TWeakObjectPtr<APawn> Target;
	FVector AimLocation = FVector::ZeroVector;
	float LastSeenTime = -1000.f;
	float SuspicionStartTime = 0.f;
};
