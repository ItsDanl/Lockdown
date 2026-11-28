#include "World/SecurityDrone.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "World/LockdownWorldHelpers.h"

namespace
{
	const FVector DroneRotorOffset(0.f, 55.f, 35.f);
	const FVector DroneRotorScale(0.6f, 0.6f, 0.03f);
	constexpr float DroneMaxPitchDown = 75.f; // hovers above the player, so it must aim steeply down
	constexpr float DroneIdlePitch = -25.f;   // watch the floor ahead, not the ceiling height
	constexpr float DroneIdleSweep = 30.f;    // the body already turns to face the patrol direction
	constexpr float DroneArriveTolerance = 5.f;
	constexpr float DroneFloorTraceDepth = 2000.f;
}

ASecurityDrone::ASecurityDrone()
{
	TurretType = ETurretType::Small;
	MaxPitchDown = DroneMaxPitchDown;
	IdlePitch = DroneIdlePitch;
	IdleSweepAngle = DroneIdleSweep;

	// No pedestal for a flying unit.
	BaseMesh->SetVisibility(false);
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LeftRotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftRotor"));
	LeftRotor->SetupAttachment(YawPivot);
	LockdownWorld::SetBasicMesh(LeftRotor, TEXT("Cylinder"));
	LeftRotor->SetRelativeLocation(FVector(DroneRotorOffset.X, -DroneRotorOffset.Y, DroneRotorOffset.Z));
	LeftRotor->SetRelativeScale3D(DroneRotorScale);
	LeftRotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RightRotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightRotor"));
	RightRotor->SetupAttachment(YawPivot);
	LockdownWorld::SetBasicMesh(RightRotor, TEXT("Cylinder"));
	RightRotor->SetRelativeLocation(DroneRotorOffset);
	RightRotor->SetRelativeScale3D(DroneRotorScale);
	RightRotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASecurityDrone::BeginPlay()
{
	// Points are relative to the transform as placed, before ATurret applies its type scale.
	const FTransform Origin = GetActorTransform();
	WorldRoute.Reset();
	WorldRoute.Add(Origin.GetLocation());
	for (const FVector& Point : PatrolPoints)
	{
		WorldRoute.Add(Origin.TransformPosition(Point));
	}
	RouteIndex = WorldRoute.Num() > 1 ? 1 : 0;
	BobPhase = FMath::FRandRange(0.f, UE_TWO_PI);

	Super::BeginPlay();
}

void ASecurityDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsExploding())
	{
		return;
	}
	if (IsDisabled())
	{
		UpdateFall(DeltaSeconds);
		return;
	}
	if (!IsAlert())
	{
		UpdatePatrol(DeltaSeconds);
	}

	// Bob is applied as a delta so it never accumulates into the patrol position.
	BobPhase += DeltaSeconds * BobSpeed;
	const float NewBob = BobHeight * FMath::Sin(BobPhase);
	AddActorWorldOffset(FVector(0.f, 0.f, NewBob - CurrentBob));
	CurrentBob = NewBob;
}

void ASecurityDrone::UpdatePatrol(float DeltaSeconds)
{
	if (WorldRoute.Num() < 2)
	{
		return;
	}
	if (PauseRemaining > 0.f)
	{
		PauseRemaining -= DeltaSeconds;
		return;
	}

	const FVector Here = GetActorLocation() - FVector(0.f, 0.f, CurrentBob);
	const FVector Goal = WorldRoute[RouteIndex];
	const FVector Next = FMath::VInterpConstantTo(Here, Goal, DeltaSeconds, PatrolSpeed);
	SetActorLocation(Next + FVector(0.f, 0.f, CurrentBob));

	// Face the direction of travel; the inherited idle sweep then scans around that heading.
	const FVector Travel = (Goal - Here).GetSafeNormal2D();
	if (!Travel.IsNearlyZero())
	{
		const FRotator Facing(0.f, Travel.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, BodyTurnSpeed));
	}

	if (FVector::DistSquared(Next, Goal) <= FMath::Square(DroneArriveTolerance))
	{
		RouteIndex = (RouteIndex + 1) % WorldRoute.Num();
		PauseRemaining = PauseAtPoint;
	}
}

void ASecurityDrone::UpdateFall(float DeltaSeconds)
{
	if (bLanded)
	{
		return;
	}
	// The root is a plain scene component (no collision), so find the floor with a trace.
	const FVector Location = GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DroneFall), false, this);
	const bool bFloor = GetWorld()->LineTraceSingleByChannel(Hit, Location, Location - FVector(0.f, 0.f, DroneFloorTraceDepth),
		ECC_Visibility, Params);
	const float FloorZ = bFloor ? Hit.ImpactPoint.Z : Location.Z - DroneFloorTraceDepth;
	const float NewZ = FMath::Max(FloorZ, Location.Z - FallSpeed * DeltaSeconds);
	SetActorLocation(FVector(Location.X, Location.Y, NewZ));
	bLanded = NewZ <= FloorZ;
}
