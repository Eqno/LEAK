#include "LeakArenaMode.h"

#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MassEntityManager.h"
#include "MassEntitySubsystem.h"
#include "MassExecutionContext.h"
#include "UObject/ConstructorHelpers.h"

ALeakArenaPawn::ALeakArenaPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body->SetStaticMesh(BodyMesh.Object);

	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ArenaCamera"));
	Camera->SetupAttachment(Body);
	Camera->SetRelativeLocation(FVector(-900, 0, 1700));
	Camera->SetRelativeRotation(FRotator(-62, 0, 0));
	Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
	Camera->OrthoWidth = 2500.f;
}

void ALeakArenaPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player)
	{
		return;
	}

	const FVector Direction(
		static_cast<int32>(Player->IsInputKeyDown(EKeys::W)) - static_cast<int32>(Player->IsInputKeyDown(EKeys::S)),
		static_cast<int32>(Player->IsInputKeyDown(EKeys::D)) - static_cast<int32>(Player->IsInputKeyDown(EKeys::A)),
		0);
	FVector Position = GetActorLocation() + Direction.GetSafeNormal() * 500.f * DeltaSeconds;
	Position.X = FMath::Clamp(Position.X, -2800., 2800.);
	Position.Y = FMath::Clamp(Position.Y, -2800., 2800.);
	SetActorLocation(Position);
}

ALeakArenaMode::ALeakArenaMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ALeakArenaPawn::StaticClass();
	SlugMeshes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SlugMeshes"));
	SetRootComponent(SlugMeshes);
	SlugMeshes->SetMobility(EComponentMobility::Movable);
	SlugMeshes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SlugMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	SlugMeshes->SetStaticMesh(SlugMesh.Object);
}

void ALeakArenaMode::BeginPlay()
{
	Super::BeginPlay();
	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	const UScriptStruct* Fragments[] = {FLeakSlugFragment::StaticStruct()};
	SlugArchetype = Manager.CreateArchetype(Fragments);
	SlugQuery = FMassEntityQuery(Manager.AsShared());
	SlugQuery.AddRequirement<FLeakSlugFragment>(EMassFragmentAccess::ReadWrite);

	for (int32 Line = -14; Line <= 14; ++Line)
	{
		const float Offset = Line * 200.f;
		DrawDebugLine(GetWorld(), FVector(-2800, Offset, 0), FVector(2800, Offset, 0), FColor(60, 90, 100), true);
		DrawDebugLine(GetWorld(), FVector(Offset, -2800, 0), FVector(Offset, 2800, 0), FColor(60, 90, 100), true);
	}
}

void ALeakArenaMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	if (!Player || !SlugArchetype.IsValid() || PlayerHealth <= 0.f || Elapsed >= 90.f)
	{
		return;
	}

	Elapsed += DeltaSeconds;
	SpawnCooldown -= DeltaSeconds;
	AttackCooldown -= DeltaSeconds;
	DamageCooldown -= DeltaSeconds;
	if (Elapsed == DeltaSeconds)
	{
		Player->SetActorLocation(FVector(0, 0, 50));
	}
	const FVector PlayerPosition = Player->GetActorLocation();
	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();

	if (SpawnCooldown <= 0.f && SlugMeshes->GetInstanceCount() < 300)
	{
		SpawnCooldown = 1.5f;
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float Spread = Angle + Index * 0.09f;
			const FMassEntityHandle Entity = Manager.CreateEntity(SlugArchetype);
			FLeakSlugFragment& Slug = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Entity);
			Slug.Position = PlayerPosition + FVector(FMath::Cos(Spread), FMath::Sin(Spread), 0) * 1700.f;
			Slug.Position.Z = 35.f;
			Slug.MeshId = SlugMeshes->AddInstanceById(FTransform(FQuat::Identity, Slug.Position, FVector(0.65, 0.45, 0.35)), true);
		}
	}

	FMassExecutionContext Context(Manager, DeltaSeconds);
	FVector AttackDirection = FVector::ZeroVector;
	double NearestDistanceSquared = FMath::Square(260.);
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
		{
			const FVector Offset = PlayerPosition - Slug.Position;
			const FVector Direction = Offset.GetSafeNormal2D();
			const double DistanceSquared = Offset.SizeSquared2D();
			if (DistanceSquared > FMath::Square(52.))
			{
				Slug.Position += Direction * 260.f * DeltaSeconds;
			}
			else if (DamageCooldown <= 0.f)
			{
				PlayerHealth = FMath::Max(0.f, PlayerHealth - 10.f);
				DamageCooldown = 0.65f;
			}
			SlugMeshes->UpdateInstanceTransformById(Slug.MeshId,
				FTransform(Direction.Rotation(), Slug.Position, FVector(0.65, 0.45, 0.35)), true);
			if (AttackCooldown <= 0.f && DistanceSquared < NearestDistanceSquared)
			{
				NearestDistanceSquared = DistanceSquared;
				AttackDirection = -Direction;
			}
		}
	});

	if (!AttackDirection.IsNearlyZero())
	{
		AttackCooldown = 0.9f;
		TArray<FMassEntityHandle> Defeated;
		TArray<FPrimitiveInstanceId> RemovedMeshes;
		constexpr double MinimumDot = 0.64278761; // Cosine of the half-angle.
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			const TArrayView<FLeakSlugFragment> Slugs = Chunk.GetMutableFragmentView<FLeakSlugFragment>();
			for (int32 Index = 0; Index < Slugs.Num(); ++Index)
			{
				FLeakSlugFragment& Slug = Slugs[Index];
				const FVector Offset = Slug.Position - PlayerPosition;
				if (Offset.SizeSquared2D() <= FMath::Square(260.) && FVector::DotProduct(Offset.GetSafeNormal2D(), AttackDirection) >= MinimumDot)
				{
					Slug.Health -= 18.f;
					if (Slug.Health <= 0.f)
					{
						Defeated.Add(Chunk.GetEntity(Index));
						RemovedMeshes.Add(Slug.MeshId);
					}
				}
			}
		});
		DrawDebugDirectionalArrow(GetWorld(), PlayerPosition, PlayerPosition + AttackDirection * 260.f, 35.f, FColor::Orange, false, 0.15f, 0, 5.f);
		for (const FMassEntityHandle Entity : Defeated)
		{
			Manager.DestroyEntity(Entity);
		}
		SlugMeshes->RemoveInstancesById(RemovedMeshes);
		Kills += Defeated.Num();
	}

	SlugMeshes->MarkRenderStateDirty();
	const bool bFinished = PlayerHealth <= 0.f || Elapsed >= 90.f;
	GEngine->AddOnScreenDebugMessage(1, bFinished ? 60.f : 0.f, FColor::White,
		FString::Printf(TEXT("WASD | HP %.0f | %.0f / 90 s | Kills %d%s"), PlayerHealth,
			FMath::Min(Elapsed, 90.f), Kills, PlayerHealth <= 0.f ? TEXT(" | Defeat") : Elapsed >= 90.f ? TEXT(" | Victory") : TEXT("")));
}
