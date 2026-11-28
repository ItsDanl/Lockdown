#include "Components/SightComponent.h"

#include "Components/HealthComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Player/LockdownCharacter.h"
#include "TimerManager.h"

namespace
{
	// How many missed checks still count as "fresh" sight.
	constexpr float FreshSightChecks = 2.5f;
	// Fraction of the target's half-height used for the upper LOS trace (peeking over cover).
	constexpr float UpperBodyFraction = 0.8f;
}

USightComponent::USightComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void USightComponent::BeginPlay()
{
	Super::BeginPlay();
	SetSightEnabled(true);
}

void USightComponent::SetSightEnabled(bool bEnabled)
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(CheckTimer);
	if (bEnabled)
	{
		// Random first delay so a room of enemies does not trace on the same frame.
		Timers.SetTimer(CheckTimer, this, &USightComponent::Check, CheckInterval, true,
			FMath::FRandRange(0.f, CheckInterval));
	}
	else
	{
		Target.Reset();
		SetState(ESightState::Idle);
	}
}

bool USightComponent::HasFreshSight() const
{
	return GetWorld()->GetTimeSeconds() - LastSeenTime <= CheckInterval * FreshSightChecks;
}

USceneComponent* USightComponent::GetEye() const
{
	return Eye ? Eye.Get() : (GetOwner() ? GetOwner()->GetRootComponent() : nullptr);
}

void USightComponent::Check()
{
	USceneComponent* EyeComp = GetEye();
	if (!EyeComp)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector EyeLocation = EyeComp->GetComponentLocation();
	APawn* Player = FindLivingPlayer();

	bool bCanSee = false;
	if (Player)
	{
		const FVector PlayerLoc = Player->GetActorLocation();
		const bool bInRange = FVector::DistSquared(EyeLocation, PlayerLoc) <= FMath::Square(DetectionRange);
		const bool bInCone = State != ESightState::Idle || IsInCone(EyeLocation, PlayerLoc);
		bCanSee = bInRange && bInCone && HasLineOfSight(EyeLocation, Player);
	}

	if (bCanSee)
	{
		Target = Player;
		LastSeenTime = Now;
		AimLocation = Player->GetActorLocation() + Player->GetVelocity() * LeadTime;

		if (State == ESightState::Idle)
		{
			SuspicionStartTime = Now;
			SetState(ESightState::Suspicious);
		}
		else if (State == ESightState::Suspicious && Now - SuspicionStartTime >= ReactionDelay)
		{
			SetState(ESightState::Alerted);
		}
	}
	else if (State != ESightState::Idle && Now - LastSeenTime >= LoseSightTime)
	{
		Target.Reset();
		SetState(ESightState::Idle);
	}
}

APawn* USightComponent::FindLivingPlayer() const
{
	ALockdownCharacter* Character = Cast<ALockdownCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Character)
	{
		return nullptr;
	}
	const UHealthComponent* TargetHealth = Character->GetHealthComponent();
	return (TargetHealth && TargetHealth->IsDead()) ? nullptr : Character;
}

bool USightComponent::IsInCone(const FVector& EyeLocation, const FVector& TargetLocation) const
{
	const FVector ToTarget = (TargetLocation - EyeLocation).GetSafeNormal();
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
	return FVector::DotProduct(GetEye()->GetForwardVector(), ToTarget) >= CosHalfAngle;
}

bool USightComponent::HasLineOfSight(const FVector& EyeLocation, AActor* TargetActor) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LockdownSight), false, GetOwner());

	// Trace to body centre and upper body, so a player peeking over cover is still seen.
	const FVector Centre = TargetActor->GetActorLocation();
	FVector Origin, Extent;
	TargetActor->GetActorBounds(true, Origin, Extent);
	const FVector Points[2] = { Centre, FVector(Centre.X, Centre.Y, Centre.Z + Extent.Z * UpperBodyFraction) };

	for (const FVector& Point : Points)
	{
		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, EyeLocation, Point, ECC_Visibility, Params);
		// Player capsules usually ignore Visibility (no hit); a hit on the player also counts as seen.
		if (!bBlocked || Hit.GetActor() == TargetActor)
		{
			return true;
		}
	}
	return false;
}

void USightComponent::SetState(ESightState NewState)
{
	if (State != NewState)
	{
		State = NewState;
		OnStateChanged.Broadcast(NewState);
	}
}
