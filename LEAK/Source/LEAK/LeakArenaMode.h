#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "InstanceDataTypes.h"
#include "MassEntityQuery.h"
#include "LeakArenaMode.generated.h"

class UInstancedStaticMeshComponent;

USTRUCT()
struct FLeakSlugFragment : public FMassFragment
{
	GENERATED_BODY()

	FVector Position = FVector::ZeroVector;
	float Health = 24.f;
	FPrimitiveInstanceId MeshId;
};

UCLASS()
class ALeakArenaPawn : public APawn
{
	GENERATED_BODY()

public:
	ALeakArenaPawn();
	virtual void Tick(float DeltaSeconds) override;
};

UCLASS()
class ALeakArenaMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALeakArenaMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SlugMeshes;

	FMassEntityQuery SlugQuery;
	FMassArchetypeHandle SlugArchetype;
	float SpawnCooldown = 0.f;
	float AttackCooldown = 0.f;
	float DamageCooldown = 0.f;
	float PlayerHealth = 100.f;
	float Elapsed = 0.f;
	int32 Kills = 0;
};
