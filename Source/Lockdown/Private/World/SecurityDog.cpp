#include "World/SecurityDog.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/HealthComponent.h"
#include "Components/SightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "World/LockdownWorldHelpers.h"

namespace
{
	constexpr float DogCapsuleRadius = 34.f; // within the default nav agent radius (35)
	constexpr float DogCapsuleHalfHeight = 50.f;
	constexpr float DogTurnRate = 540.f;
	constexpr float DogHalfAngle = 60.f;
	constexpr float DogLoseSightTime = 4.f; // keeps chasing around a corner for a while
	constexpr float DogBiteMaxHeightGap = 150.f;
	constexpr int32 DogNumLegs = 4;

	// Placeholder layout, relative to the capsule centre (engine cube/cylinder are 100uu).
	const FVector DogBodyLocation(0.f, 0.f, 10.f);
	const FVector DogBodyScale(1.f, 0.45f, 0.4f);
	const FVector DogHeadLocation(60.f, 0.f, 35.f);
	const FVector DogHeadScale(0.4f, 0.32f, 0.3f);
	const FVector DogEyeLocation(80.f, 0.f, 40.f);
	const FVector DogEyeScale(0.1f);
	const FVector DogLegScale(0.12f, 0.12f, 0.4f);
	const FVector DogLegLocations[DogNumLegs] = {
		FVector(35.f, -18.f, -30.f), FVector(35.f, 18.f, -30.f), FVector(-35.f, -18.f, -30.f), FVector(-35.f, 18.f, -30.f) };

	/** Parts only block Visibility so the rifle can hit them; the capsule handles movement. */
	UStaticMeshComponent* MakeDogPart(ACharacter* Owner, FName Name, const TCHAR* Shape, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Owner->GetCapsuleComponent());
		LockdownWorld::SetBasicMesh(Part, Shape);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	}
}

ASecurityDog::ASecurityDog()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(DogCapsuleRadius, DogCapsuleHalfHeight);

	BodyMesh = MakeDogPart(this, TEXT("BodyMesh"), TEXT("Cube"), DogBodyLocation, DogBodyScale);
	HeadMesh = MakeDogPart(this, TEXT("HeadMesh"), TEXT("Cube"), DogHeadLocation, DogHeadScale);
	EyeMesh = MakeDogPart(this, TEXT("EyeMesh"), TEXT("Sphere"), DogEyeLocation, DogEyeScale);
	EyeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 i = 0; i < DogNumLegs; ++i)
	{
		LegMeshes.Add(MakeDogPart(this, *FString::Printf(TEXT("Leg%d"), i), TEXT("Cylinder"), DogLegLocations[i], DogLegScale));
	}

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));

	SightComponent = CreateDefaultSubobject<USightComponent>(TEXT("SightComponent"));
	SightComponent->SetEye(HeadMesh);
	SightComponent->HalfAngleDegrees = DogHalfAngle;
	SightComponent->LoseSightTime = DogLoseSightTime;

	// Rotation comes from the AI controller: it faces the path, or the player while it has focus.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bUseControllerDesiredRotation = true;
	Move->RotationRate = FRotator(0.f, DogTurnRate, 0.f);
	Move->MaxWalkSpeed = ReturnSpeed;

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ASecurityDog::BeginPlay()
{
	// Health must be configured before components initialise CurrentHealth in Super::BeginPlay.
	HealthComponent->SetMaxHealth(MaxHealth);

	Super::BeginPlay();

	HomeLocation = GetActorLocation();
	HealthComponent->OnDeath.AddDynamic(this, &ASecurityDog::HandleDeath);
	SightComponent->OnStateChanged.AddDynamic(this, &ASecurityDog::HandleSightChanged);

	LockdownWorld::ApplyTint(BodyMesh, BodyColor);
	LockdownWorld::ApplyTint(HeadMesh, BodyColor);
	for (UStaticMeshComponent* Leg : LegMeshes)
	{
		LockdownWorld::ApplyTint(Leg, BodyColor);
	}
	EyeMID = LockdownWorld::ApplyTint(EyeMesh, IdleColor);
}

AAIController* ASecurityDog::GetAI() const
{
	return Cast<AAIController>(GetController());
}

void ASecurityDog::HandleSightChanged(ESightState NewState)
{
	AAIController* AI = GetAI();
	if (!AI || bIsDead)
	{
		return;
	}

	FTimerManager& Timers = GetWorldTimerManager();
	switch (NewState)
	{
	case ESightState::Suspicious:
		// Stop and stare during the reaction delay, so the player gets a warning.
		AI->StopMovement();
		AI->SetFocus(SightComponent->GetTarget());
		break;

	case ESightState::Alerted:
		GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
		Timers.SetTimer(ChaseTimer, this, &ASecurityDog::Chase, RepathInterval, true, 0.f);
		break;

	default:
		Timers.ClearTimer(ChaseTimer);
		AI->ClearFocus(EAIFocusPriority::Gameplay);
		GetCharacterMovement()->MaxWalkSpeed = ReturnSpeed;
		AI->MoveToLocation(HomeLocation, AcceptanceRadius, true, true, true, false);
		break;
	}

	if (EyeMID)
	{
		const FLinearColor Color = NewState == ESightState::Alerted ? AlertColor
			: NewState == ESightState::Suspicious ? SuspiciousColor : IdleColor;
		EyeMID->SetVectorParameterValue(LockdownWorld::ColorParamName, Color);
	}
}

void ASecurityDog::Chase()
{
	AAIController* AI = GetAI();
	if (!AI)
	{
		return;
	}
	// Head for where the player was last seen; with fresh sight that is where they are now.
	AI->SetFocus(SightComponent->HasFreshSight() ? SightComponent->GetTarget() : nullptr);
	AI->MoveToLocation(SightComponent->GetAimLocation(), AcceptanceRadius, true, true, true, false);
	TryBite();
}

void ASecurityDog::TryBite()
{
	APawn* Target = SightComponent->GetTarget();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Target || !SightComponent->HasFreshSight() || Now - LastBiteTime < BiteCooldown)
	{
		return;
	}

	const FVector Delta = Target->GetActorLocation() - GetActorLocation();
	if (Delta.Size2D() > BiteRange || FMath::Abs(Delta.Z) > DogBiteMaxHeightGap)
	{
		return;
	}

	LastBiteTime = Now;
	UGameplayStatics::ApplyDamage(Target, BiteDamage, GetController(), this, UDamageType::StaticClass());
	if (BiteSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BiteSound, GetActorLocation());
	}
}

void ASecurityDog::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;

	GetWorldTimerManager().ClearTimer(ChaseTimer);
	SightComponent->SetSightEnabled(false);
	if (AAIController* AI = GetAI())
	{
		AI->StopMovement();
	}

	const FVector Location = GetActorLocation();
	if (DeathEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(this, DeathEffect, Location);
	}
	if (DeathSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DeathSound, Location);
	}
	Destroy();
}
