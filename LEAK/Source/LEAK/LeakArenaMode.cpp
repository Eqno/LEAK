#include "LeakArenaMode.h"

#include "LeakArenaWidget.h"
#include "LeakSnowfieldComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GameMapsSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MassEntityManager.h"
#include "MassEntitySubsystem.h"
#include "MassExecutionContext.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "SceneView.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonAnimationComponent.h"
#include "SpineSkeletonRendererComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

namespace
{
constexpr double CombatStep = 1. / 60.;
constexpr double SlugSkeletonScale = 0.5;
// The engine plane is 100 cm square. X is ground depth, Y is screen width.
const FVector TalulahShadowScale(0.35, 0.66, 1.);
const FVector TalulahFootAnchor(0., 0., -50.);
const FVector SlugShadowScale(0.23, 0.42, 1.);
constexpr double SlashTrailDuration = 0.16;

// Entry distance along this step's segment into a target's circular hit area.
bool ShotEntry(const FVector& Offset, const FVector& Direction, double Travel, double& Entry)
{
	const double Along = Offset.X * Direction.X + Offset.Y * Direction.Y;
	const double ChordSquared = FMath::Square(35.) - (Offset.SizeSquared2D() - Along * Along);
	if (ChordSquared < 0.) return false;
	const double HalfChord = FMath::Sqrt(ChordSquared);
	Entry = FMath::Max(0., Along - HalfChord);
	return Along + HalfChord >= 0. && Entry <= Travel;
}

void GroundRing(UWorld* World, const FVector& Center, double Radius, FColor Color, float Width)
{
	DrawDebugCircle(World, Center, Radius, 48, Color, false, 0.f, 0, Width,
		FVector::ForwardVector, FVector::RightVector);
}

UMaterialInterface* MakeSpriteMaterial(UObject* Owner, UMaterialInterface* Base, int32 Width, int32 Height,
	const TArray<FColor>& Pixels, TextureFilter Filter = TF_Default)
{
	if (!Base) return nullptr;
	UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None,
		TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor)));
	if (!Texture) return nullptr;
	Texture->Filter = Filter;
	Texture->RefreshSamplerStates();
	auto* Material = UMaterialInstanceDynamic::Create(Base, Owner);
	Material->SetTextureParameterValue(TEXT("SpriteTexture"), Texture);
	return Material;
}

UMaterialInterface* MakeRecordMaterial(UObject* Owner, UMaterialInterface* Base)
{
	constexpr int32 Width = 18, Height = 12;
	const FColor Ink(32, 67, 82);
	TArray<FColor> Pixels;
	Pixels.Reserve(2 * Width * Height);
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < 2 * Width; ++X)
		{
			const int32 U = X % Width;
			FColor Color = X < Width ? FColor(69, 237, 219) : FColor(196, 166, 255);
			if (U < 2 || U >= Width - 2 || Y < 2 || Y >= Height - 2) Color = Ink;
			if (U >= 4 && U <= 6 && Y >= 4 && Y <= 7) Color = FColor::White;
			if (U >= 9 && ((Y == 4 && U < 14) || (Y == 7 && U < 12))) Color = Ink;
			Pixels.Add(Color);
		}
	}
	return MakeSpriteMaterial(Owner, Base, Width * 2, Height, Pixels, TF_Nearest);
}

UMaterialInterface* MakeShadowMaterial(UObject* Owner, UMaterialInterface* Base)
{
	if (!Base) return nullptr;
	constexpr int32 Size = 48;
	TArray<FColor> Pixels;
	Pixels.Reserve(Size * Size);
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float U = (2.f * X + 1.f) / Size - 1.f;
			const float V = (2.f * Y + 1.f) / Size - 1.f;
			const float Weight = FMath::Max(0.f, 1.f - U * U - V * V);
			Pixels.Emplace(32, 42, 55, uint8(92.f * Weight * Weight));
		}
	}
	return MakeSpriteMaterial(Owner, Base, Size, Size, Pixels);
}

UStaticMeshComponent* CreateContactShadow(USceneComponent* Parent, UStaticMesh* Plane,
	UMaterialInterface* Material, const FVector& Scale, const FVector& Offset = FVector::ZeroVector)
{
	if (!Plane || !Material) return nullptr;
	AActor* Owner = Parent->GetOwner();
	auto* Shadow = NewObject<UStaticMeshComponent>(Owner);
	Shadow->SetMobility(EComponentMobility::Movable);
	Shadow->SetupAttachment(Parent);
	// Follow the Spine origin but keep the ellipse flat on the ground.
	Shadow->SetAbsolute(false, true, true);
	Shadow->SetRelativeLocation(Offset);
	Shadow->SetRelativeScale3D(Scale);
	Shadow->SetStaticMesh(Plane);
	Shadow->SetMaterial(0, Material);
	Shadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shadow->SetCanEverAffectNavigation(false);
	Shadow->SetCastShadow(false);
	Shadow->SetTranslucentSortPriority(-2);
	Owner->AddInstanceComponent(Shadow);
	Shadow->RegisterComponent();
	return Shadow;
}
}

ALeakArenaPawn::ALeakArenaPawn()
{
	Combat = CreateDefaultSubobject<ULeakCombatComponent>(TEXT("Combat"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SimulationRoot")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body->SetStaticMesh(BodyMesh.Object);

	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ArenaCamera"));
	Camera->SetupAttachment(Body);
	Camera->SetRelativeLocation(FVector(-900, 0, 1700));
	Camera->SetRelativeRotation(FRotator(-62, 0, 0));
	Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
	Camera->OrthoWidth = 2000.f;

	Animation = CreateDefaultSubobject<USpineSkeletonAnimationComponent>(TEXT("TalulahAnimation"));
	Sprite = CreateDefaultSubobject<USpineSkeletonRendererComponent>(TEXT("TalulahRenderer"));
	Sprite->SetupAttachment(Body);
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetRelativeLocation(TalulahFootAnchor);
	Sprite->SetRelativeScale3D(FVector(0.5f));
	// Spine draws in local X/Z. Align those axes with screen right/up.
	const FRotationMatrix ViewAxes(Camera->GetRelativeRotation());
	Sprite->SetRelativeRotation(FRotationMatrix::MakeFromXZ(
		ViewAxes.GetUnitAxis(EAxis::Y), ViewAxes.GetUnitAxis(EAxis::Z)).Rotator());
	Sprite->AddTickPrerequisiteComponent(Animation);
}

void ALeakArenaPawn::BeginPlay()
{
	Super::BeginPlay();
	const FSoftObjectPath SkeletonPath(TEXT("/Game/Characters/Talulah/Front/char_4247_oxi.char_4247_oxi"));
	const FSoftObjectPath AtlasPath(TEXT("/Game/Characters/Talulah/Front/char_4247_oxi_Atlas.char_4247_oxi_Atlas"));
	if (FPackageName::DoesPackageExist(SkeletonPath.GetLongPackageName()) && FPackageName::DoesPackageExist(AtlasPath.GetLongPackageName()))
	{
		Animation->SkeletonData = Cast<USpineSkeletonDataAsset>(SkeletonPath.TryLoad());
		Animation->Atlas = Cast<USpineAtlasAsset>(AtlasPath.TryLoad());
		bSpineReady = Animation->Atlas && Animation->Atlas->atlasPages.IsValidIndex(0)
			&& Animation->Atlas->atlasPages[0] && Animation->HasAnimation(TEXT("Idle"));
	}
	Animation->SetComponentTickEnabled(bSpineReady);
	Sprite->SetComponentTickEnabled(bSpineReady);
	if (bSpineReady)
	{
		Body->SetVisibility(false, false);
		if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
			Animation->AddTickPrerequisiteActor(Mode);
		Animation->SetAnimation(0, TEXT("Idle"), true);
	}
}

void ALeakArenaPawn::Move(const FVector& Direction, double Step)
{
	SlashFacingRemaining = FMath::Max(0., SlashFacingRemaining - Step);
	const FVector Before = GetActorLocation();
	const FVector Travel = Direction * 500. * Step;
	const auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	const auto* Field = Mode ? Mode->GetSnowfield() : nullptr;
	const FVector Position = Field ? Field->MoveAroundTrees(Before, Travel, 28., false) : Before + Travel;
	LastStepDisplacement = Position - Before;
	const bool bMoving = !Position.Equals(Before);
	if (bSpineReady)
	{
		MovementScaleX = SpriteScaleForDirection(Position - Before, MovementScaleX);
		if (!Combat->IsCasting() && SlashFacingRemaining <= 0.) Animation->SetScaleX(MovementScaleX);
		// The operator's combat rig has no walk clip. Keep the sword pose and lift the sprite with each step.
		StridePhase = bMoving && !Combat->IsCasting() ? FMath::Fmod(StridePhase + LastStepDisplacement.Size() / 110., 1.) : 0.;
		const double Lift = 1.5 * (1. - FMath::Cos(2. * UE_PI * StridePhase));
		Sprite->SetRelativeLocation(TalulahFootAnchor + FVector::UpVector * Lift);
	}
	if (Direction.IsNearlyZero()) return;
	Facing = Direction;
	SetActorLocation(Position);
}

void ALeakArenaPawn::InterpolateMovement(double Alpha)
{
	// The camera and sprite share this offset between the last two simulation positions.
	const FVector Offset = LastStepDisplacement * (Alpha - 1.);
	Body->SetRelativeLocation(GetActorTransform().InverseTransformVector(Offset));
}

void ALeakArenaPawn::AddContactShadow(UStaticMesh* Plane, UMaterialInterface* Material)
{
	CreateContactShadow(Body, Plane, Material, TalulahShadowScale, Sprite->GetRelativeLocation());
}

float ALeakArenaPawn::SpriteScaleForDirection(const FVector& Direction, float PreviousScale) const
{
	// Talulah faces local +X in the source skeleton, aligned with screen right.
	const double ScreenX = FVector::DotProduct(Direction, Sprite->GetForwardVector());
	if (FMath::IsNearlyZero(ScreenX, UE_KINDA_SMALL_NUMBER)) return PreviousScale;
	return ScreenX > 0. ? 1.f : -1.f;
}

void ALeakArenaPawn::PlaySlash(const FVector& Direction)
{
	if (!bSpineReady) return;
	Animation->SetScaleX(SpriteScaleForDirection(Direction, MovementScaleX));
	SlashFacingRemaining = Animation->GetAnimationDuration(TEXT("Attack"));
	Animation->SetAnimation(1, TEXT("Attack"), false);
	Animation->AddEmptyAnimation(1, 0.1f, 0.f);
}

void ALeakArenaPawn::PlayCastAnimation(double Duration)
{
	if (!bSpineReady) return;
	Animation->ClearTrack(1);
	SlashFacingRemaining = 0.;
	Animation->SetScaleX(SpriteScaleForDirection(Combat->CastDirection, MovementScaleX));
	Sprite->SetRelativeLocation(TalulahFootAnchor);

	const FString Begin = TEXT("Skill_3_Begin");
	const FString Loop = TEXT("Skill_3_Loop");
	const FString End = TEXT("Skill_3_End");
	if (!Animation->HasAnimation(Begin) || !Animation->HasAnimation(Loop) || !Animation->HasAnimation(End)) return;
	const float BeginTime = Animation->GetAnimationDuration(Begin);
	const float EndTime = Animation->GetAnimationDuration(End);
	// Spine measures each queued delay from the start of the preceding clip.
	const float LoopTime = FMath::Max(UE_KINDA_SMALL_NUMBER, float(Duration) - BeginTime - EndTime);
	Animation->SetAnimation(0, Begin, false);
	Animation->AddAnimation(0, Loop, true, BeginTime);
	Animation->AddAnimation(0, End, false, LoopTime);
	Animation->AddAnimation(0, TEXT("Idle"), true, EndTime);
}

void ALeakArenaPawn::UpdateHurtTint(double Now)
{
	const float Strength = Combat->Health > 0.f
		? float(FMath::Clamp(1. - (Now - Combat->LastContactHitTime()) / 0.24, 0., 1.)) : 0.f;
	Sprite->Color = FMath::Lerp(FLinearColor::White, FLinearColor(1.f, 0.12f, 0.18f), Strength);
}

void ALeakArenaPawn::SetRunAnimationState(ELeakRunState State)
{
	LastStepDisplacement = FVector::ZeroVector;
	InterpolateMovement(1.);
	if (!bSpineReady) return;
	Animation->SetAutoPlay(State == ELeakRunState::Combat || State == ELeakRunState::Defeat);
	if (State == ELeakRunState::Defeat)
	{
		Sprite->SetRelativeLocation(TalulahFootAnchor);
		Animation->ClearTrack(1);
		Animation->SetAnimation(0, TEXT("Die"), false);
	}
}

ALeakArenaMode::ALeakArenaMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ALeakArenaPawn::StaticClass();
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ArenaRoot")));
	Snowfield = CreateDefaultSubobject<ULeakSnowfieldComponent>(TEXT("Snowfield"));
	Snowfield->SetupAttachment(GetRootComponent());
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShadowBase(
		TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial"));
	ShadowPlane = Plane.Object;
	ShadowMaterial = ShadowBase.Object;
	RecordMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BattleRecords"));
	RecordMesh->SetupAttachment(GetRootComponent());
	RecordMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RecordMesh->SetCanEverAffectNavigation(false);
	RecordMesh->SetCastShadow(false);
	// Shadows draw at -2 and all Spine characters at the default priority 0.
	RecordMesh->SetTranslucentSortPriority(-1);
	SlashTrail = CreateDefaultSubobject<ULineBatchComponent>(TEXT("SlashTrail"));
	SlashTrail->SetupAttachment(GetRootComponent());
	SlashTrail->PrimaryComponentTick.bStartWithTickEnabled = false;
}

void ALeakArenaMode::BeginPlay()
{
	Super::BeginPlay();
	SupplyRandom.GenerateNewSeed();
	RecordMesh->SetMaterial(0, MakeRecordMaterial(this, ShadowMaterial));
	ShadowMaterial = MakeShadowMaterial(this, ShadowMaterial);
	for (const TCHAR* Path : {TEXT("/Game/Characters/OriginiumSlug/enemy_1007_slime"),
		TEXT("/Game/Characters/Hound/enemy_1000_gopro"), TEXT("/Game/Characters/HeavyDefender/enemy_1006_shield")})
	{
		const FString Asset = FPackageName::GetShortName(Path);
		const FString ObjectPath = FString(Path) + TEXT(".") + Asset;
		const FString AtlasPath = FString(Path) + TEXT("_Atlas.") + Asset + TEXT("_Atlas");
		auto* Skeleton = LoadObject<USpineSkeletonDataAsset>(nullptr, *ObjectPath);
		auto* Atlas = LoadObject<USpineAtlasAsset>(nullptr, *AtlasPath);
		const int32 KindIndex = EnemySkeletons.Add(Skeleton);
		EnemyAtlases.Add(Atlas);
		FVector2f Durations(0.f, 0.f);
		// Include the defender's health bar, the shadow and the debug fallback.
		double VisualRadius = 160.;
		if (Skeleton && Atlas && Atlas->atlasPages.IsValidIndex(0) && Atlas->atlasPages[0])
		{
			if (spine::SkeletonData* Data = Skeleton->GetSkeletonData(Atlas->GetAtlas()))
			{
				const FVector2D Extent(
					FMath::Max(FMath::Abs(Data->getX()), FMath::Abs(Data->getX() + Data->getWidth())),
					FMath::Max(FMath::Abs(Data->getY()), FMath::Abs(Data->getY() + Data->getHeight())));
				VisualRadius = FMath::Max(VisualRadius, Extent.Size() * SlugSkeletonScale);
				const char* Clip = KindIndex == int32(ELeakEnemy::Hound) ? "Run_Loop" : "Move_Loop";
				if (auto* Move = Data->findAnimation(Clip)) Durations.X = Move->getDuration();
				if (auto* Die = Data->findAnimation("Die")) Durations.Y = Die->getDuration();
			}
		}
		EnemyClipDurations.Add(Durations);
		EnemyVisualRadii.Add(VisualRadius);
	}
	const bool bHasSnowfield = Snowfield->HasGround();
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		FEngineShowFlags& Flags = *Viewport->GetEngineShowFlags();
		Flags.SetLighting(false);
		Flags.SetUnlitViewmode(true);
		Flags.SetDynamicShadows(false);
		Flags.SetFog(false);
		Flags.SetVolumetricFog(false);
		Flags.SetAtmosphere(false);
		Flags.SetCloud(false);
		if (bHasSnowfield) Flags.SetLandscape(false);
		Flags.SetPostProcessing(false);
	}
	SetActorHiddenInGame(false);
	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	const UScriptStruct* Fragments[] = {FLeakSlugFragment::StaticStruct()};
	SlugArchetype = Manager.CreateArchetype(Fragments);
	SlugQuery = FMassEntityQuery(Manager.AsShared());
	SlugQuery.AddRequirement<FLeakSlugFragment>(EMassFragmentAccess::ReadWrite);

	if (bHasSnowfield) return;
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
	ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr;
	if (!Pawn || !SlugArchetype.IsValid() || bRestarting) return;
	if (!bStarted)
	{
		bStarted = true;
		// The tops of the painted landmarks point along world +X. The attached
		// camera must start at that yaw even when PIE inherits a rotated spawn.
		Pawn->SetActorLocationAndRotation(FVector(0, 0, 50), FRotator::ZeroRotator);
		Controller->SetControlRotation(FRotator::ZeroRotator);
		Pawn->AddContactShadow(ShadowPlane, ShadowMaterial);
		AddTickPrerequisiteActor(Controller);
		if (Controller->IsLocalController() && GetWorld()->GetGameViewport())
		{
			Widget = CreateWidget<ULeakArenaWidget>(Controller);
			Widget->AddToViewport();
		}
		ChangeState(ELeakRunState::SelectMode);
		const FString Requested = UGameplayStatics::ParseOption(OptionsString, TEXT("Run"));
		if (!Widget || Requested == TEXT("Full") || Requested == TEXT("Slice"))
			StartRun(Requested == TEXT("Full"));
	}
	if (RunState == ELeakRunState::Combat)
	{
		bHasSpawnView = UpdateSpawnView(*Controller, *Pawn);
#if !UE_BUILD_SHIPPING
		if (Widget && Controller->WasInputKeyJustPressed(EKeys::T))
		{
			bDeveloperPanelOpen = !bDeveloperPanelOpen;
			UpdateInputMode();
		}
		if (bHasSpawnView && PendingDeveloperSpawns > 0) SpawnDeveloperBatch();
#endif
		const FVector LocalInput = FVector(
			int32(Controller->IsInputKeyDown(EKeys::W)) - int32(Controller->IsInputKeyDown(EKeys::S)),
			int32(Controller->IsInputKeyDown(EKeys::D)) - int32(Controller->IsInputKeyDown(EKeys::A)), 0).GetSafeNormal();
		FVector ViewLocation;
		FRotator ViewRotation;
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FRotationMatrix CameraAxes(ViewRotation);
		SlugSpriteRotation = FRotationMatrix::MakeFromXZ(
			CameraAxes.GetUnitAxis(EAxis::Y), CameraAxes.GetUnitAxis(EAxis::Z)).ToQuat();
		const FVector Movement = FRotator(0., ViewRotation.Yaw, 0.).RotateVector(LocalInput);
		bRequestedCast |= Controller->WasInputKeyJustPressed(EKeys::SpaceBar);
		const double PreviousTime = Elapsed;
		Remainder += DeltaSeconds;
		while (Remainder >= CombatStep && RunState == ELeakRunState::Combat)
		{
			Remainder -= CombatStep;
			Simulate(*Pawn, Movement, CombatStep);
		}
		Pawn->InterpolateMovement(RunState == ELeakRunState::Combat ? Remainder / CombatStep : 1.);
		if (Elapsed != PreviousTime)
		{
			Pawn->UpdateHurtTint(Elapsed);
			UpdateSlugVisuals();
			UpdateRecordMesh(*Controller, Pawn->GetActorLocation());
			UpdateSlashTrail();
		}
	}
	Snowfield->UpdateView(*Controller, Pawn->GetActorLocation());
	DrawField(*Pawn);
	if (Widget) Widget->Refresh(*this, *Pawn->Combat);
}

void ALeakArenaMode::ChangeState(ELeakRunState NewState)
{
	RunState = NewState;
	Remainder = 0.;
	bRequestedCast = false;
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr)
		Pawn->SetRunAnimationState(NewState);
	UpdateInputMode();
}

void ALeakArenaMode::UpdateInputMode()
{
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Controller || !Controller->GetLocalPlayer() || !GetWorld()->GetGameViewport()) return;
	bool bShowCursor = RunState != ELeakRunState::Combat;
#if !UE_BUILD_SHIPPING
	bShowCursor |= bDeveloperPanelOpen;
#endif
	Controller->bShowMouseCursor = bShowCursor;
	if (Controller->bShowMouseCursor)
	{
		FInputModeGameAndUI Input;
		Input.SetHideCursorDuringCapture(false);
		Controller->SetInputMode(Input);
	}
	else Controller->SetInputMode(FInputModeGameOnly());
}

void ALeakArenaMode::StartRun(bool bFull)
{
	if (RunState != ELeakRunState::SelectMode) return;
	ALeakArenaPawn* Pawn = Cast<ALeakArenaPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Pawn) return;
	bFullRun = bFull;
	Pawn->Combat->Loadout.Initialize(Rules().Slots, Rules().bStartsWithAltar, Rules().RelicBonusPercent);
	if (bFullRun)
	{
		Seed = UGameplayStatics::GetIntOption(OptionsString, TEXT("Seed"), 4247);
		SupplyRandom.Initialize(Seed);
		SpawnRandom.Initialize(Seed ^ 0x56ea);
		Snowfield->SetRunSeed(Seed);
		UE_LOG(LogTemp, Display, TEXT("LEAK Run seed=%d duration=%.0f"), Seed, Duration());
	}
	++RewardRevision;
	ChangeState(ELeakRunState::Combat);
}

void ALeakArenaMode::CheckSupply(const ULeakCombatComponent& Combat)
{
	if (bSupplyExhausted || Combat.Experience < Combat.ExperienceNeeded()) return;
	if (Combat.Level == 1)
	{
		Offers.Reset();
		for (ELeakUpgrade Item : Rules().FirstOffer)
			if (Combat.Loadout.CanTake(Item)) Offers.Add(Item);
	}
	if (Combat.Level != 1 || Offers.IsEmpty())
		Offers = Combat.Loadout.Draw(!Rules().bEliteChests || ReadyLevelsWithoutChest >= 2, SupplyRandom);
	if (!Offers.IsEmpty()) ChangeState(ELeakRunState::Supply);
}

void ALeakArenaMode::ChooseUpgrade(int32 Slot)
{
	const bool bChest = RunState == ELeakRunState::Chest;
	if ((!bChest && RunState != ELeakRunState::Supply) || !Offers.IsValidIndex(Slot) || FPlatformTime::Seconds() < NextChoiceInput) return;
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr;
	if (!Pawn) return;
	const ELeakUpgrade Choice = Offers[Slot];
	const TArray<ELeakUpgrade> Ready = Pawn->Combat->Loadout.Evolutions();
	if (!Pawn->Combat->ApplyUpgrade(Choice, Elapsed, bChest)) return;
	++RewardRevision;
	if (bChest || Ready.IsEmpty() || Ready.Contains(Choice)) ReadyLevelsWithoutChest = 0;
	else ++ReadyLevelsWithoutChest;
	if (Ready.Contains(Choice) && FirstEvolution < 0.) FirstEvolution = Elapsed;
	if (bFullRun)
		UE_LOG(LogTemp, Display, TEXT("LEAK Reward seed=%d t=%.2f level=%d chest=%d choice=%d firstEvolution=%.2f %s"),
			Seed, Elapsed, Pawn->Combat->Level, int32(bChest), int32(Choice), FirstEvolution, *Pawn->Combat->Loadout.Summary());
	bSupplyExhausted = !Pawn->Combat->Loadout.HasUpgrades(!Rules().bEliteChests || ReadyLevelsWithoutChest >= 2);
	Offers.Reset();
	ChangeState(ELeakRunState::Combat);
	CheckSupply(*Pawn->Combat);
	if (RunState == ELeakRunState::Supply) NextChoiceInput = FPlatformTime::Seconds() + 0.35;
	if (Widget) Widget->Refresh(*this, *Pawn->Combat);
}

void ALeakArenaMode::RestartRun()
{
	if (bRestarting || (RunState != ELeakRunState::Victory && RunState != ELeakRunState::Defeat)) return;
	bRestarting = true;
	FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	if (FPackageName::IsTempPackage(Map)) Map = UGameMapsSettings::GetGameDefaultMap();
	const FString Options = bFullRun ? FString::Printf(TEXT("Run=Full?Seed=%d"), Seed) : FString(TEXT("Run=Slice"));
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

TArray<int32, TInlineAllocator<4>> ALeakArenaMode::EntryEdges() const
{
	switch (Wave().Pattern)
	{
	case ELeakEntryPattern::Front:
		if (WaveIndex == 1 && WaveBatch % 4 == 3) return {0, (WaveBatch / 4) % 2 ? 1 : 3};
		return {0};
	case ELeakEntryPattern::AlternateSides: return {(WaveBatch % 2) ? 1 : 3};
	case ELeakEntryPattern::AllSides: return {0, 1, 2, 3};
	case ELeakEntryPattern::Pincer: return {1, 3};
	default: return {};
	}
}

bool ALeakArenaMode::UpdateSpawnView(const APlayerController& Controller, ALeakArenaPawn& Pawn)
{
	FMatrix ViewProjection;
	if (const ULocalPlayer* Player = Controller.GetLocalPlayer())
	{
		FSceneViewProjectionData View;
		if (!Player->ViewportClient || !Player->ViewportClient->Viewport ||
			!Player->GetProjectionData(Player->ViewportClient->Viewport, View)) return false;
		const FIntRect& Rect = View.GetConstrainedViewRect();
		if (Rect.Width() <= 0 || Rect.Height() <= 0) return false;
		ViewProjection = View.ComputeViewProjectionMatrix();
	}
	else
	{
		// A headless simulation has no viewport. Use the arena camera's authored aspect ratio.
		if (GetWorld()->GetGameViewport()) return false;
		UCameraComponent* Camera = Pawn.FindComponentByClass<UCameraComponent>();
		if (!Camera) return false;
		FMinimalViewInfo View;
		Camera->GetCameraView(0.f, View);
		FMatrix ViewMatrix, ProjectionMatrix;
		UGameplayStatics::CalculateViewProjectionMatricesFromMinimalView(View, {}, ViewMatrix, ProjectionMatrix, ViewProjection);
	}
	if (!ViewProjection.GetFrustumTopPlane(SpawnPlanes[0]) || !ViewProjection.GetFrustumRightPlane(SpawnPlanes[1]) ||
		!ViewProjection.GetFrustumBottomPlane(SpawnPlanes[2]) || !ViewProjection.GetFrustumLeftPlane(SpawnPlanes[3])) return false;
	const FPlane Ground(FVector(0., 0., 1.), FVector::UpVector);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (!FMath::IntersectPlanes3(SpawnCorners[Index], Ground, SpawnPlanes[(Index + 3) % 4], SpawnPlanes[Index]) ||
			SpawnCorners[Index].ContainsNaN()) return false;
	}
	return true;
}

void ALeakArenaMode::SpawnGroup(FMassEntityManager& Manager)
{
	if (bFullRun)
	{
		const auto Edges = EntryEdges();
		const bool bEliteDue = Elapsed >= NextElite && LivingSlugs < Rules().EnemyLimit;
		// Leave room for the scheduled chest carrier even if the player kites a full horde.
		const int32 SpawnLimit = Rules().EnemyLimit - (bEliteDue ? 0 : 1);
		const int32 Count = FMath::Min(Wave().Batch, SpawnLimit - LivingSlugs);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Edge = Edges[Index % Edges.Num()];
			ELeakEnemy Kind = ELeakEnemy::Slug;
			if (bEliteDue && Index == 0) Kind = ELeakEnemy::Defender;
			else if (Wave().HoundEvery && Index % Wave().HoundEvery == 0) Kind = ELeakEnemy::Hound;
			if (SpawnEnemyAtEdge(Manager, Edge, SpawnRandom.FRandRange(0.45f, 0.55f), Kind) && Kind == ELeakEnemy::Defender)
				NextElite += 60;
		}
		++WaveBatch;
		return;
	}
	const int32 Count = FMath::Min(Wave().Batch, Rules().EnemyLimit - LivingSlugs);
	const int32 Edge = FMath::RandRange(0, 3);
	const double Along = FMath::FRandRange(0.1f, 0.8f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		SpawnEnemyAtEdge(Manager, Edge, Along + 0.03 * Index);
	}
}

bool ALeakArenaMode::SpawnEnemyAtEdge(FMassEntityManager& Manager, int32 Edge, double Along, ELeakEnemy Kind)
{
	if (!bHasSpawnView) return false;
	const FPlane& Plane = SpawnPlanes[Edge];
	const FVector Border = FMath::Lerp(SpawnCorners[Edge], SpawnCorners[(Edge + 1) % 4], Along);
	const FVector Outward = Plane.GetNormal().GetSafeNormal2D();
	const double GroundSlope = FVector::DotProduct(Plane.GetNormal(), Outward);
	if (GroundSlope <= UE_KINDA_SMALL_NUMBER) return false;
	const double Radius = EnemyVisualRadii[int32(Kind)];
	const FVector Candidate = Border + Outward * ((Radius + 80.) / GroundSlope);
	const FVector Foot = Snowfield->MoveAroundTrees(Candidate, FVector::ZeroVector, 22., false);
	const double Clearance = Plane.PlaneDot(Foot);
	if (!FMath::IsFinite(Clearance) || Clearance <= Radius) return false;
	const FMassEntityHandle Entity = Manager.CreateEntity(SlugArchetype);
	FLeakSlugFragment& Slug = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Entity);
	Slug.Position = FVector(Foot.X, Foot.Y, 35.);
	Slug.Kind = Kind;
	if (Kind == ELeakEnemy::Hound) Slug.Health = 22.f;
	if (Kind == ELeakEnemy::Defender) Slug.Health = 180.f;
	Slug.VisualIndex = CreateSlugVisual(FMath::Frac(LivingSlugs * 0.618034), Foot, Kind);
	++LivingSlugs;
	return true;
}

#if !UE_BUILD_SHIPPING
void ALeakArenaMode::QueueDeveloperSpawns(int32 Count)
{
	if (RunState == ELeakRunState::Combat && bDeveloperPanelOpen && Count > 0)
		PendingDeveloperSpawns += Count;
}

bool ALeakArenaMode::SwitchDeveloperMap()
{
	return RunState == ELeakRunState::Combat && bDeveloperPanelOpen && Snowfield->SwitchMap();
}

void ALeakArenaMode::SpawnDeveloperBatch()
{
	// Limit component registrations per frame even when the fixed-step clock catches up.
	const int32 Count = FMath::Min(16, PendingDeveloperSpawns);
	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Edge = FMath::RandRange(0, 3);
		if (SpawnEnemyAtEdge(Manager, Edge, FMath::FRand())) --PendingDeveloperSpawns;
	}
}
#endif

void ALeakArenaMode::Simulate(ALeakArenaPawn& Pawn, const FVector& Movement, double Step)
{
	Elapsed = FMath::Min(Duration(), Elapsed + Step);
	ULeakCombatComponent& Combat = *Pawn.Combat;
	const FVector From = Pawn.GetActorLocation();
	Pawn.Move(Movement, Step);
	const FVector PlayerPosition = Pawn.GetActorLocation();
	Combat.AdvanceHeater(Elapsed, Step, From, PlayerPosition);
	Combat.AdvanceBarrier(Elapsed);
	const auto& ItemConfig = ULeakItemConfig::Get();
	if (bRequestedCast)
	{
		if (Combat.StartCast(Elapsed, Pawn.Facing)) Pawn.PlayCastAnimation(ItemConfig.Skill.Duration);
		bRequestedCast = false;
	}
	int32 Rays = 0;
	if (Combat.TakeFireWave(Elapsed, Rays))
	{
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			const double Angle = (Ray - (Rays - 1) / 2.) * ItemConfig.Skill.RayAngle;
			Shots.Add({PlayerPosition, Combat.CastDirection.RotateAngleAxis(Angle, FVector::UpVector), ItemConfig.Skill.Range});
		}
	}

	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	if (Rules().Waves.IsValidIndex(WaveIndex + 1) && Elapsed >= Rules().Waves[WaveIndex + 1].Start)
	{
		++WaveIndex;
		WaveBatch = 0;
		NextSpawn = Wave().Start;
	}
	if (bHasSpawnView && Elapsed >= NextSpawn)
	{
		SpawnGroup(Manager);
		NextSpawn += Wave().Interval;
		if (NextSpawn <= Elapsed) NextSpawn = Elapsed + Wave().Interval;
	}
	FMassExecutionContext Context(Manager, Step);
	const FLeakSwordStats& Sword = Combat.Loadout.Sword();
	FVector AttackDirection = FVector::ZeroVector;
	double NearestSquared = FMath::Square(Sword.Reach);
	const bool bCanSlash = !Combat.IsCasting() && Elapsed >= Combat.NextSlash;
	const bool bCanFire = Combat.Loadout.Has(ELeakUpgrade::Ballista) && Elapsed >= Combat.NextBolt;
	double NearestBoltSquared = bCanFire ? FMath::Square(Combat.Loadout.Ballista().Range) : 0.;
	FVector BoltDirection = FVector::ZeroVector;
	const float PulseDamage = Combat.WaveRadius >= 0. ? Combat.Damage(Combat.Loadout.Altar().Damage, ELeakDamage::Arts) : 0.f;
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
		{
			if (Slug.Health <= 0.f) continue;
			const FVector OldPosition = Slug.Position;
			const FVector Offset = PlayerPosition - Slug.Position;
			const double Distance = Offset.Size2D();
			const FVector Direction = Offset.GetSafeNormal2D();
			if (Distance <= 52.) Combat.TakeContactHit(Elapsed, Slug.Kind == ELeakEnemy::Defender ? 14.f : 10.f);
			else
			{
				const double BaseSpeed = Slug.Kind == ELeakEnemy::Hound ? 410. : Slug.Kind == ELeakEnemy::Defender ? 190. : 260.;
				const double Speed = BaseSpeed * (Elapsed < Slug.SlowUntil ? ItemConfig.SlowMultiplier : 1.);
				const FVector Travel = Direction * FMath::Min(Speed * Step, Distance - 51.);
				Slug.Position = Snowfield->MoveAroundTrees(Slug.Position, Travel, 22., true);
			}
			if (Combat.WaveRadius >= 0. && Slug.LastHeatWave != Combat.HeatWaveId)
			{
				const double Before = FVector::Dist2D(OldPosition, Combat.HeatCenter) - Combat.PreviousRadius;
				const double After = FVector::Dist2D(Slug.Position, Combat.HeatCenter) - Combat.WaveRadius;
				if (Before * After <= 0.)
				{
					Slug.LastHeatWave = Combat.HeatWaveId;
					DamageSlug(Slug, PulseDamage, Combat.HeatCenter);
					Slug.SlowUntil = Elapsed + ItemConfig.SlowSeconds;
				}
			}
			FLeakSlugVisual& Visual = SlugVisuals[Slug.VisualIndex];
			Visual.GroundPosition = FVector(Slug.Position.X, Slug.Position.Y, 1.);
			const double ScreenX = FVector::DotProduct(Direction, SlugSpriteRotation.GetAxisX());
			if (FMath::Abs(ScreenX) > 0.01) Visual.FacingSign = ScreenX > 0. ? 1.f : -1.f;
			const double DistanceSquared = FVector::DistSquared2D(Slug.Position, PlayerPosition);
			if (bCanFire && Slug.Health > 0.f && DistanceSquared <= NearestBoltSquared)
			{
				NearestBoltSquared = DistanceSquared;
				BoltDirection = Direction.IsNearlyZero() ? Pawn.Facing : -Direction;
			}
			if (bCanSlash && Slug.Health > 0.f && DistanceSquared <= NearestSquared)
			{
				NearestSquared = DistanceSquared;
				AttackDirection = Direction.IsNearlyZero() ? Pawn.Facing : -Direction;
			}
		}
	});
	if (!AttackDirection.IsNearlyZero())
	{
		Combat.NextSlash = Elapsed + Sword.Cooldown;
		Pawn.PlaySlash(AttackDirection);
		SlashOrigin = PlayerPosition;
		SlashDirection = AttackDirection;
		SlashReach = Sword.Reach;
		SlashHalfAngle = Sword.HalfAngle;
		const double SlashMinimumDot = FMath::Cos(FMath::DegreesToRadians(SlashHalfAngle));
		const float SlashDamage = Combat.Damage(Sword.Damage, ELeakDamage::Physical);
		SlashVisibleUntil = Elapsed + SlashTrailDuration;
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
			{
				const FVector Offset = Slug.Position - PlayerPosition;
				if (Offset.SizeSquared2D() <= FMath::Square(SlashReach) &&
					(Offset.IsNearlyZero(16.) || FVector::DotProduct(Offset.GetSafeNormal2D(), AttackDirection) >= SlashMinimumDot))
				{
					DamageSlug(Slug, SlashDamage, PlayerPosition, ELeakDamage::Physical);
				}
			}
		});
	}
	if (!BoltDirection.IsNearlyZero())
	{
		const FLeakBoltStats& Stats = Combat.Loadout.Ballista();
		const int32 Spread = Combat.Loadout.Has(ELeakUpgrade::PiercingVolley) ? ItemConfig.VolleySidePairs : 0;
		for (int32 Ray = -Spread; Ray <= Spread; ++Ray)
			Bolts.Add({PlayerPosition, BoltDirection.RotateAngleAxis(Ray * ItemConfig.VolleyAngleStep, FVector::UpVector),
				Stats.Range, Stats.Pierce, Combat.Damage(Stats.Damage, ELeakDamage::Physical), {}});
		Combat.NextBolt = Elapsed + Stats.Cooldown;
	}
	DetonateEmbers(Context, Combat);
	AdvanceBolts(Manager, Context, Step);
	AdvanceShots(Context, Combat, Step);
	ResolveDeaths(Manager, Context);
	const double PickupRadiusSquared = FMath::Square(Combat.Loadout.ExperiencePickupRadius());
	for (int32 Index = ExperienceDrops.Num() - 1; Index >= 0; --Index)
	{
		FLeakExperienceDrop& Drop = ExperienceDrops[Index];
		if (Drop.PickupTime >= 0.)
		{
			if (Elapsed - Drop.PickupTime >= FLeakExperienceDrop::PickupDuration)
				ExperienceDrops.RemoveAtSwap(Index, EAllowShrinking::No);
		}
		else if (FVector::DistSquared2D(Drop.Position, PlayerPosition) <= PickupRadiusSquared)
		{
			Drop.PickupTime = Elapsed;
			Combat.Experience += Drop.Value;
		}
	}
	if (bFullRun && Elapsed >= NextMinute)
	{
		UE_LOG(LogTemp, Display, TEXT("LEAK Minute seed=%d t=%d level=%d xp=%d kills=%d firstEvolution=%.2f %s"),
			Seed, NextMinute, Combat.Level, Combat.Experience, Kills, FirstEvolution, *Combat.Loadout.Summary());
		NextMinute += 60;
	}
	if (Combat.Health <= 0.f) ChangeState(ELeakRunState::Defeat);
	else if (Elapsed >= Duration()) ChangeState(ELeakRunState::Victory);
	else
	{
		const int32 Chest = Chests.IndexOfByPredicate([&](const FVector& P) { return FVector::DistSquared2D(P, PlayerPosition) <= FMath::Square(150.); });
		if (Chest != INDEX_NONE)
		{
			Chests.RemoveAtSwap(Chest);
			Offers = Combat.Loadout.DrawChest(SupplyRandom);
			ReadyLevelsWithoutChest = 0;
			ChangeState(ELeakRunState::Chest);
		}
		else CheckSupply(Combat);
	}
}

void ALeakArenaMode::DetonateEmbers(FMassExecutionContext& Context, ULeakCombatComponent& Combat)
{
	if (Combat.WaveRadius < 0. || !Combat.Loadout.Has(ELeakUpgrade::PulseDetonation)) return;
	const auto& ItemConfig = ULeakItemConfig::Get();
	TArray<FVector, TInlineAllocator<8>> Centers;
	Combat.Embers.RemoveAllSwap([&](const FLeakEmber& Ember)
	{
		const double Distance = FVector::Dist2D(Ember.Position, Combat.HeatCenter);
		if (Distance < Combat.PreviousRadius || Distance > Combat.WaveRadius) return false;
		Centers.Add(Ember.Position);
		Blasts.Add({Ember.Position, Elapsed + 0.18, ItemConfig.DetonationRadius});
		return true;
	});
	if (Centers.IsEmpty()) return;
	const float Damage = Combat.Damage(ItemConfig.DetonationDamage, ELeakDamage::Arts);
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
		{
			if (Slug.Health <= 0.f || Slug.LastDetonationWave == Combat.HeatWaveId) continue;
			for (const FVector& Center : Centers)
			{
				if (FVector::DistSquared2D(Slug.Position, Center) > FMath::Square(ItemConfig.DetonationRadius)) continue;
				DamageSlug(Slug, Damage, Center);
				Slug.LastDetonationWave = Combat.HeatWaveId;
				Slug.SlowUntil = Elapsed + ItemConfig.SlowSeconds;
				break;
			}
		}
	});
}

void ALeakArenaMode::AdvanceBolts(FMassEntityManager& Manager, FMassExecutionContext& Context, double Step)
{
	struct FHit { FMassEntityHandle Entity; double Entry; };
	for (int32 Index = Bolts.Num() - 1; Index >= 0; --Index)
	{
		FLeakBolt& Bolt = Bolts[Index];
		const double Travel = FMath::Min(ULeakItemConfig::Get().BoltSpeed * Step, Bolt.RemainingRange);
		TArray<FHit, TInlineAllocator<8>> Hits;
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			const auto Slugs = Chunk.GetFragmentView<FLeakSlugFragment>();
			for (int32 Target = 0; Target < Slugs.Num(); ++Target)
			{
				const FLeakSlugFragment& Slug = Slugs[Target];
				double Entry;
				if (Slug.Health > 0.f && ShotEntry(Slug.Position - Bolt.Position, Bolt.Direction, Travel, Entry))
				{
					const FMassEntityHandle Entity = Chunk.GetEntity(Target);
					if (!Bolt.Hit.Contains(Entity)) Hits.Add({Entity, Entry});
				}
			}
		});
		Hits.Sort([](const FHit& A, const FHit& B) { return A.Entry < B.Entry; });
		for (const FHit& Hit : Hits)
		{
			DamageSlug(Manager.GetFragmentDataChecked<FLeakSlugFragment>(Hit.Entity), Bolt.Damage, Bolt.Position, ELeakDamage::Physical);
			Bolt.Hit.Add(Hit.Entity);
			if (--Bolt.RemainingHits == 0) break;
		}
		Bolt.Position += Bolt.Direction * Travel;
		Bolt.RemainingRange -= Travel;
		if (Bolt.RemainingHits == 0 || Bolt.RemainingRange <= 0.) Bolts.RemoveAtSwap(Index);
	}
}

void ALeakArenaMode::AdvanceShots(FMassExecutionContext& Context, ULeakCombatComponent& Combat, double Step)
{
	const auto& Skill = ULeakItemConfig::Get().Skill;
	Blasts.RemoveAllSwap([this](const FLeakFlash& Blast) { return Blast.Expires <= Elapsed; });
	for (int32 Index = Shots.Num() - 1; Index >= 0; --Index)
	{
		FLeakFireShot& Shot = Shots[Index];
		const double Travel = FMath::Min(Skill.Speed * Step, Shot.RemainingRange);
		double FirstHit = TNumericLimits<double>::Max();
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (const FLeakSlugFragment& Slug : Chunk.GetFragmentView<FLeakSlugFragment>())
			{
				if (Slug.Health <= 0.f) continue;
				const FVector Offset = Slug.Position - Shot.Position;
				double Entry;
				if (ShotEntry(Offset, Shot.Direction, Travel, Entry)) FirstHit = FMath::Min(FirstHit, Entry);
			}
		});
		if (FirstHit <= Travel)
		{
			const FVector Center = Shot.Position + Shot.Direction * FirstHit;
			Blasts.Add({Center, Elapsed + 0.18, Skill.BlastRadius});
			SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
			{
				for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
				{
					if (FVector::DistSquared2D(Slug.Position, Center) <= FMath::Square(Skill.BlastRadius))
						DamageSlug(Slug, Combat.Damage(Skill.Damage, ELeakDamage::Arts), Center);
				}
			});
			Shots.RemoveAtSwap(Index);
		}
		else
		{
			Shot.Position += Shot.Direction * Travel;
			Shot.RemainingRange -= Travel;
			if (Shot.RemainingRange <= 0.) Shots.RemoveAtSwap(Index);
		}
	}
}

void ALeakArenaMode::DamageSlug(FLeakSlugFragment& Slug, float Damage, const FVector& Source, ELeakDamage Type)
{
	if (Slug.Health <= 0.f || Damage <= 0.f) return;
	const bool bDefender = Slug.Kind == ELeakEnemy::Defender;
	Slug.Health -= Damage * (bDefender && Type == ELeakDamage::Physical ? 0.4f : 1.f);
	FLeakSlugVisual& Visual = SlugVisuals[Slug.VisualIndex];
	if (bDefender) Visual.HealthFraction = FMath::Clamp(Slug.Health / 180.f, 0.f, 1.f);
	Visual.HitTime = Elapsed;
	Visual.HitDirection = (Slug.Position - Source).GetSafeNormal2D();
}

void ALeakArenaMode::ResolveDeaths(FMassEntityManager& Manager, FMassExecutionContext& Context)
{
	TArray<FMassEntityHandle> Defeated;
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		const auto Slugs = Chunk.GetFragmentView<FLeakSlugFragment>();
		for (int32 Index = 0; Index < Slugs.Num(); ++Index)
		{
			if (Slugs[Index].Health > 0.f) continue;
			Defeated.Add(Chunk.GetEntity(Index));
			FLeakSlugVisual& Visual = SlugVisuals[Slugs[Index].VisualIndex];
			Visual.bDying = true;
			Visual.ClipStart = Elapsed;
			if (Visual.Animation) Visual.Animation->SetAnimation(0, TEXT("Die"), false);
			const bool bElite = Slugs[Index].Kind == ELeakEnemy::Defender;
			ExperienceDrops.Add({Slugs[Index].Position, bElite ? 8 : 1});
			if (bElite) Chests.Add(Slugs[Index].Position);
		}
	});
	if (Defeated.IsEmpty()) return;
	for (const FMassEntityHandle Entity : Defeated) Manager.DestroyEntity(Entity);
	Kills += Defeated.Num();
	LivingSlugs -= Defeated.Num();
}

int32 ALeakArenaMode::CreateSlugVisual(double Phase, const FVector& GroundPosition, ELeakEnemy Kind)
{
	const int32 Index = SlugVisuals.Add(FLeakSlugVisual{});
	FLeakSlugVisual& Visual = SlugVisuals[Index];
	Visual.GroundPosition = GroundPosition;
	Visual.Kind = Kind;
	Visual.MoveDuration = EnemyClipDurations[int32(Kind)].X;
	Visual.DeathDuration = EnemyClipDurations[int32(Kind)].Y;
	if (Visual.MoveDuration <= 0.f || Visual.DeathDuration <= 0.f) return Index;

	Visual.ClipStart = Elapsed - Phase * Visual.MoveDuration;
	Visual.Animation = NewObject<USpineSkeletonAnimationComponent>(this);
	Visual.Animation->SkeletonData = EnemySkeletons[int32(Kind)];
	Visual.Animation->Atlas = EnemyAtlases[int32(Kind)];
	AddInstanceComponent(Visual.Animation);
	Visual.Animation->RegisterComponent();
	Visual.Animation->SetComponentTickEnabled(false);
	Visual.Animation->SetAnimation(0, Kind == ELeakEnemy::Hound ? TEXT("Run_Loop") : TEXT("Move_Loop"), true);

	Visual.Renderer = NewObject<USpineSkeletonRendererComponent>(this);
	Visual.Renderer->SetupAttachment(GetRootComponent());
	Visual.Renderer->SetRelativeScale3D(FVector(SlugSkeletonScale));
	Visual.Renderer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual.Renderer->SetCastShadow(false);
	AddInstanceComponent(Visual.Renderer);
	Visual.Renderer->SetWorldLocationAndRotation(GroundPosition, SlugSpriteRotation);
	Visual.Renderer->RegisterComponent();
	Visual.Renderer->SetComponentTickEnabled(false);
	Visual.Shadow = CreateContactShadow(Visual.Renderer, ShadowPlane, ShadowMaterial, SlugShadowScale);
	return Index;
}

void ALeakArenaMode::UpdateSlugVisuals()
{
	// Give short death clips enough screen time for the silhouette to fade.
	for (auto It = SlugVisuals.CreateIterator(); It; ++It)
	{
		FLeakSlugVisual& Visual = *It;
		const double DeathDuration = FMath::Max(0.75, double(Visual.DeathDuration));
		const double Age = Elapsed - Visual.ClipStart;
		if (Visual.bDying && (!Visual.Animation || Age >= DeathDuration))
		{
			if (Visual.Shadow) Visual.Shadow->DestroyComponent();
			if (Visual.Renderer) Visual.Renderer->DestroyComponent();
			if (Visual.Animation) Visual.Animation->DestroyComponent();
			It.RemoveCurrent();
			continue;
		}
		if (!Visual.Animation) continue;
		const float HitStrength = float(FMath::Clamp(1. - (Elapsed - Visual.HitTime) / 0.16, 0., 1.));
		Visual.Renderer->Color = FMath::Lerp(FLinearColor::White, FLinearColor(1.f, 0.45f, 0.12f), HitStrength);
		const FVector Recoil = Visual.HitDirection * (12. * HitStrength * HitStrength);
		Visual.Renderer->SetWorldLocationAndRotation(Visual.GroundPosition + Recoil, SlugSpriteRotation);
		double ClipTime;
		if (Visual.bDying)
		{
			const float Progress = float(Age / DeathDuration);
			ClipTime = Progress * Visual.DeathDuration;
			const float Darken = FMath::SmoothStep(0.12f, 0.72f, Progress);
			const float Opacity = 1.f - FMath::SmoothStep(0.40f, 1.f, Progress);
			Visual.Renderer->Color = FMath::Lerp(Visual.Renderer->Color, FLinearColor::Black, Darken);
			Visual.Renderer->Color.A = Opacity;
			if (Visual.Shadow)
				Visual.Shadow->SetWorldScale3D(FVector(SlugShadowScale.X * Opacity, SlugShadowScale.Y * Opacity, 1.));
		}
		else ClipTime = FMath::Fmod(Age, double(Visual.MoveDuration));
		Visual.Animation->SetScaleX(Visual.FacingSign);
		Visual.Animation->SetPlaybackTime(static_cast<float>(ClipTime), false);
		// Each renderer shares the arena owner, so give it its own skeleton explicitly.
		Visual.Renderer->UpdateRenderer(Visual.Animation);
	}
}

void ALeakArenaMode::UpdateRecordMesh(const APlayerController& Controller, const FVector& Target)
{
	const FProcMeshSection* Section = RecordMesh->GetProcMeshSection(0);
	if (ExperienceDrops.IsEmpty())
	{
		if (Section) RecordMesh->ClearAllMeshSections();
		return;
	}
	const ULocalPlayer* Player = Controller.GetLocalPlayer();
	FSceneViewProjectionData View;
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport ||
		!Player->GetProjectionData(Player->ViewportClient->Viewport, View)) return;
	FConvexVolume Frustum;
	GetViewFrustumBounds(Frustum, View.ComputeViewProjectionMatrix(), true);
	const FVector Right = SlugSpriteRotation.GetAxisX();
	const FVector Up = SlugSpriteRotation.GetAxisZ();
	TArray<FVector> Vertices;
	TArray<FVector2D> UVs;
	for (const FLeakExperienceDrop& Drop : ExperienceDrops)
	{
		const bool bElite = Drop.Value > 1;
		const double Travel = Drop.PickupTime < 0. ? 0. :
			FMath::Clamp((Elapsed - Drop.PickupTime) / FLeakExperienceDrop::PickupDuration, 0., 1.);
		FVector Center = FMath::Lerp(Drop.Position, Target, Travel * Travel);
		Center += Up * ((bElite ? 32. : 0.) * (1. - Travel) + 2. * FMath::Sin(Elapsed * 3. + Drop.Position.Y * 0.01));
		Center.Z += 20. * FMath::Sin(PI * Travel);
		if (!Frustum.IntersectSphere(Center, 32.f)) continue;
		const double Scale = (bElite ? 1.35 : 1.) * (1. - 0.55 * Travel);
		const FVector X = Right * (18. * Scale), Y = Up * (12. * Scale);
		Vertices.Append({Center - X - Y, Center + X - Y, Center + X + Y, Center - X + Y});
		const double U = bElite ? 0.5 : 0.;
		UVs.Append({FVector2D(U, 1.), FVector2D(U + 0.5, 1.), FVector2D(U + 0.5, 0.), FVector2D(U, 0.)});
	}
	if (Vertices.IsEmpty())
	{
		if (Section) RecordMesh->ClearAllMeshSections();
		return;
	}
	if (Section && Section->ProcVertexBuffer.Num() == Vertices.Num())
	{
		RecordMesh->UpdateMeshSection_LinearColor(0, Vertices, {}, UVs, {}, {});
		return;
	}
	TArray<int32> Indices;
	Indices.Reserve(Vertices.Num() / 4 * 6);
	for (int32 I = 0; I < Vertices.Num(); I += 4)
		Indices.Append({I, I + 2, I + 1, I, I + 3, I + 2});
	RecordMesh->CreateMeshSection_LinearColor(0, Vertices, Indices, {}, UVs, {}, {}, false);
}

void ALeakArenaMode::UpdateSlashTrail()
{
	SlashTrail->Flush();
	const double Remaining = SlashVisibleUntil - Elapsed;
	if (Remaining <= 0.) return;

	// Sweep across the damage cone, then let the tail catch up with the blade.
	const double Progress = FMath::Clamp(1. - Remaining / SlashTrailDuration, 0., 1.);
	const double Head = FMath::Min(1., 0.5 + 1.5 * Progress);
	const double Tail = Progress * Progress;
	constexpr int32 Segments = 14;
	TArray<FBatchedLine, TInlineAllocator<Segments>> Lines;
	FVector Previous = FVector::ZeroVector;
	for (int32 Index = 0; Index <= Segments; ++Index)
	{
		const double T = double(Index) / Segments;
		const double Sweep = FMath::Lerp(Tail, Head, T);
		const double Angle = FMath::Lerp(-SlashHalfAngle, SlashHalfAngle, Sweep);
		const double Radius = SlashReach * (0.72 + 0.28 * FMath::Sin(PI * Sweep));
		const FVector Point = SlashOrigin + SlashDirection.RotateAngleAxis(Angle, FVector::UpVector) * Radius;
		if (Index > 0)
		{
			const FLinearColor Color(1.f, float(0.35 + 0.55 * T), float(0.12 + 0.58 * T), float(1. - Progress));
			const float Width = float(1. + 6. * FMath::Sin(PI * (Index - 0.5) / Segments));
			Lines.Emplace(Previous, Point, Color, -1.f, Width, SDPG_World);
		}
		Previous = Point;
	}
	SlashTrail->DrawLines(Lines);
	SlashTrail->UpdateBounds();
}

void ALeakArenaMode::DrawField(const ALeakArenaPawn& Pawn) const
{
	UWorld* World = GetWorld();
	const ULeakCombatComponent& Combat = *Pawn.Combat;
	const FVector Position = Pawn.GetActorLocation();
	for (const FLeakSlugVisual& Slug : SlugVisuals)
	{
		if (!Slug.Animation)
			GroundRing(World, Slug.GroundPosition, 32., Slug.Kind == ELeakEnemy::Slug ? FColor::Silver : FColor::Red, 3.f);
		if (Slug.Kind == ELeakEnemy::Defender && !Slug.bDying)
		{
			const FVector Left = Slug.GroundPosition + SlugSpriteRotation.GetAxisZ() * 120. - SlugSpriteRotation.GetAxisX() * 32.;
			DrawDebugLine(World, Left, Left + SlugSpriteRotation.GetAxisX() * (64. * Slug.HealthFraction), FColor::Red, false, 0.f, 0, 5.f);
		}
	}
	for (const FLeakEmber& Ember : Combat.Embers)
		DrawDebugPoint(World, Ember.Position, 14.f, FColor::Orange);
	if (Combat.IsWarning(Elapsed))
		GroundRing(World, Position, 75., FColor::Yellow, 7.f);
	if (Combat.WaveRadius >= 0.)
		GroundRing(World, Combat.HeatCenter, Combat.WaveRadius, FColor::Orange, 9.f);
	if (Combat.IsCasting())
		DrawDebugDirectionalArrow(World, Position, Position + Combat.CastDirection * 400., 45.f, FColor::Red, false, 0.f, 0, 4.f);
	for (const FLeakFireShot& Shot : Shots)
		DrawDebugLine(World, Shot.Position, Shot.Position - Shot.Direction * 40., FColor::Yellow, false, 0.f, 0, 8.f);
	for (const FLeakBolt& Bolt : Bolts)
		DrawDebugDirectionalArrow(World, Bolt.Position - Bolt.Direction * 70., Bolt.Position, 18.f, FColor::Silver, false, 0.f, 0, 4.f);
	for (const FLeakFlash& Blast : Blasts)
		GroundRing(World, Blast.Position, Blast.Radius, FColor::Red, 6.f);
}
