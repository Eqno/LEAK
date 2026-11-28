#include "LeakArenaMode.h"

#include "LeakArenaWidget.h"
#include "LeakMapConfig.h"
#include "LeakVisualConfig.h"
#include "LeakSnowfieldComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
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
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonAnimationComponent.h"
#include "SpineSkeletonRendererComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

namespace
{
constexpr double CombatStep = 1. / 60.;
constexpr double SlugSkeletonScale = 0.5;
const FVector2D OperatorShadowSize(32., 80.);
const FVector TalulahFootAnchor(0., 0., -50.);

FVector ShadowPlaneScale(const FVector2D& Size)
{
	// The engine plane is 100 cm square.
	return FVector(Size.X / 100., Size.Y / 100., 1.);
}

// Entry distance along this step's segment into a target's circular hit area.
bool ShotEntry(const FVector& Offset, const FVector& Direction, double Travel, double& Entry)
{
	const double Along = Offset.X * Direction.X + Offset.Y * Direction.Y;
	const double ChordSquared = FMath::Square(ULeakArenaConfig::Get().ProjectileHitRadius) - (Offset.SizeSquared2D() - Along * Along);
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
	constexpr int32 Size = 96;
	TArray<FColor> Pixels;
	Pixels.Reserve(Size * Size);
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float U = (2.f * X + 1.f) / Size - 1.f;
			const float V = (2.f * Y + 1.f) / Size - 1.f;
			// Keep the contact core underfoot and let the softer outer shadow fall slightly to one side.
			const float CoreRadius = FMath::Sqrt(U * U + V * V);
			const float OuterRadius = FMath::Sqrt(FMath::Square((U - 0.06f) / 0.92f)
				+ FMath::Square((V + 0.08f) / 0.90f));
			const float Core = 0.38f * (1.f - FMath::SmoothStep(0.25f, 0.66f, CoreRadius));
			const float Outer = 0.27f * (1.f - FMath::SmoothStep(0.46f, 1.f, OuterRadius));
			const float Alpha = Core + (1.f - Core) * Outer;
			Pixels.Emplace(24, 28, 39, uint8(FMath::RoundToInt(255.f * Alpha)));
		}
	}
	return MakeSpriteMaterial(Owner, Base, Size, Size, Pixels, TF_Bilinear);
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
	Camera->SetRelativeLocation(ULeakArenaConfig::Get().CameraOffset);
	Camera->SetRelativeRotation(ULeakArenaConfig::Get().CameraRotation);
	Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
	Camera->OrthoWidth = ULeakArenaConfig::Get().CameraWidth;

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
	Animation->AfterUpdateWorldTransform.AddDynamic(this, &ALeakArenaPawn::ApplyTalulahFootsteps);
	SetOperatorRig(ULeakArenaConfig::Get().PlayerSkeleton, ULeakArenaConfig::Get().PlayerAtlas);
}

bool ALeakArenaPawn::SetOperatorRig(const FString& Skeleton, const FString& Atlas)
{
	const FSoftObjectPath SkeletonPath(Skeleton);
	const FSoftObjectPath AtlasPath(Atlas);
	StridePhase = 0.;
	TalulahWalkWeight = 0.f;
	Sprite->SetRelativeLocation(TalulahFootAnchor);
	bSpineReady = false;
	if (FPackageName::DoesPackageExist(SkeletonPath.GetLongPackageName()) && FPackageName::DoesPackageExist(AtlasPath.GetLongPackageName()))
	{
		Animation->SkeletonData = Cast<USpineSkeletonDataAsset>(SkeletonPath.TryLoad());
		Animation->Atlas = Cast<USpineAtlasAsset>(AtlasPath.TryLoad());
		bSpineReady = Animation->Atlas && Animation->Atlas->atlasPages.IsValidIndex(0)
			&& Animation->Atlas->atlasPages[0] && Animation->HasAnimation(ULeakArenaConfig::Get().IdleClip);
	}
	Body->SetVisibility(!bSpineReady, false);
	Animation->SetComponentTickEnabled(bSpineReady);
	Sprite->SetComponentTickEnabled(bSpineReady);
	if (bSpineReady)
	{
		if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
			Animation->AddTickPrerequisiteActor(Mode);
		Animation->SetAnimation(0, ULeakArenaConfig::Get().IdleClip, true);
	}
	return bSpineReady;
}

void ALeakArenaPawn::Move(const FVector& Direction, double Step)
{
	SlashFacingRemaining = FMath::Max(0., SlashFacingRemaining - Step);
	const FVector Before = GetActorLocation();
	const FVector Travel = Direction * (Combat->UsesFireWaves() ? ULeakArenaConfig::Get().MoveSpeed : Combat->Operator->Speed) * Step;
	const auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	const auto* Field = Mode ? Mode->GetSnowfield() : nullptr;
	const FVector Position = Field ? Field->MoveAroundTrees(Before, Travel, ULeakArenaConfig::Get().PlayerBodyRadius, false) : Before + Travel;
	LastStepDisplacement = Position - Before;
	const bool bMoving = !Position.Equals(Before);
	if (bSpineReady)
	{
		MovementScaleX = SpriteScaleForDirection(Position - Before, MovementScaleX);
		const bool bCastPose = Combat->UsesFireWaves() && Combat->IsCasting();
		if (!bCastPose && SlashFacingRemaining <= 0.) Animation->SetScaleX(MovementScaleX);
		if (Combat->UsesFireWaves())
		{
			TalulahWalkWeight = FMath::FInterpConstantTo(TalulahWalkWeight, bMoving ? 1.f : 0.f, float(Step), 8.f);
			if (bMoving)
			{
				// Step backward when moving away from the direction of a slash or cast.
				const double Sign = Animation->GetScaleX() * MovementScaleX < 0.f ? -1. : 1.;
				constexpr double StrideLength = 240.;
				StridePhase = FMath::Fmod(StridePhase + Sign * LastStepDisplacement.Size2D() / StrideLength, 1.);
			}
		}
		else
		{
			StridePhase = bMoving ? FMath::Fmod(StridePhase + LastStepDisplacement.Size() / 110., 1.) : 0.;
			const double Lift = 1.5 * (1. - FMath::Cos(2. * UE_PI * StridePhase));
			Sprite->SetRelativeLocation(TalulahFootAnchor + FVector::UpVector * Lift);
		}
	}
	if (Direction.IsNearlyZero()) return;
	Facing = Direction;
	SetActorLocation(Position);
}

void ALeakArenaPawn::ApplyTalulahFootsteps(USpineSkeletonComponent* Component)
{
	if (TalulahWalkWeight <= 0.f) return;
	spine::Skeleton* Skeleton = Component->GetSkeleton();
	auto* LeftLeg = Skeleton->findIkConstraint("F_Shoes_L");
	auto* RightLeg = Skeleton->findIkConstraint("F_Shoes_R");
	if (!LeftLeg || !RightLeg) return;

	spine::Bone* Feet[] = { LeftLeg->getTarget(), RightLeg->getTarget() };
	const FVector2f ClipFeet[] = {
		{ Feet[0]->getX(), Feet[0]->getY() },
		{ Feet[1]->getX(), Feet[1]->getY() }
	};
	const float MidX = (ClipFeet[0].X + ClipFeet[1].X) * 0.5f;
	const float Angle = float(2. * UE_PI * StridePhase);
	float Swing, Lift;
	FMath::SinCos(&Swing, &Lift, Angle);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = Side == 0 ? 1.f : -1.f;
		// Narrow the combat stance and raise only the foot swinging forward.
		const float WalkX = FMath::Lerp(ClipFeet[Side].X, MidX, 0.65f) + Sign * 36.f * Swing;
		const float FootLift = FMath::Max(0.f, Sign * Lift);
		Feet[Side]->setX(FMath::Lerp(ClipFeet[Side].X, WalkX, TalulahWalkWeight));
		Feet[Side]->setY(ClipFeet[Side].Y + 24.f * FootLift * FootLift * TalulahWalkWeight);
	}
	Skeleton->updateWorldTransform();
	// The renderer reads the solved world pose. Return local inputs to the clip for the next tick.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Feet[Side]->setX(ClipFeet[Side].X);
		Feet[Side]->setY(ClipFeet[Side].Y);
	}
}

void ALeakArenaPawn::InterpolateMovement(double Alpha)
{
	// The camera and sprite share this offset between the last two simulation positions.
	const FVector Offset = LastStepDisplacement * (Alpha - 1.);
	Body->SetRelativeLocation(GetActorTransform().InverseTransformVector(Offset));
}

FVector ALeakArenaPawn::SkillMarkerLocation() const
{
	// Anchor above the horns in Spine space, so turning and swinging the sword don't move the marker.
	if (bSpineReady) return Sprite->GetComponentTransform().TransformPosition(FVector(0., 0., 400.));
	return Body->Bounds.Origin + Sprite->GetUpVector() * Body->Bounds.SphereRadius;
}

void ALeakArenaPawn::AddContactShadow(UStaticMesh* Plane, UMaterialInterface* Material)
{
	CreateContactShadow(Body, Plane, Material, ShadowPlaneScale(OperatorShadowSize), TalulahFootAnchor);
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
	const bool bSkillAttack = Combat->IsCasting() && (Combat->Uses(TEXT("SilverAsh")) || Combat->Uses(TEXT("Lappland")));
	const FString Clip = bSkillAttack && Animation->HasAnimation(TEXT("Skill")) ? TEXT("Skill") : ULeakArenaConfig::Get().AttackClip;
	SlashFacingRemaining = Animation->GetAnimationDuration(Clip);
	Animation->SetAnimation(1, Clip, false);
	Animation->AddEmptyAnimation(1, 0.1f, 0.f);
}

void ALeakArenaPawn::PlayCastAnimation(double Duration)
{
	if (!bSpineReady) return;
	if (Combat->Uses(TEXT("W")) && Animation->HasAnimation(TEXT("Skill_3")))
	{
		Animation->SetAnimation(2, TEXT("Skill_3"), false);
		Animation->AddEmptyAnimation(2, 0.1f, 0.f);
	}
	if (!Combat->UsesFireWaves()) return;
	Animation->ClearTrack(1);
	SlashFacingRemaining = 0.;
	Animation->SetScaleX(SpriteScaleForDirection(Combat->CastDirection, MovementScaleX));
	Sprite->SetRelativeLocation(TalulahFootAnchor);

	const FString Begin = ULeakArenaConfig::Get().CastBeginClip;
	const FString Loop = ULeakArenaConfig::Get().CastLoopClip;
	const FString End = ULeakArenaConfig::Get().CastEndClip;
	if (!Animation->HasAnimation(Begin) || !Animation->HasAnimation(Loop) || !Animation->HasAnimation(End)) return;
	const float BeginTime = Animation->GetAnimationDuration(Begin);
	const float EndTime = Animation->GetAnimationDuration(End);
	// Spine measures each queued delay from the start of the preceding clip.
	const float LoopTime = FMath::Max(UE_KINDA_SMALL_NUMBER, float(Duration) - BeginTime - EndTime);
	Animation->SetAnimation(0, Begin, false);
	Animation->AddAnimation(0, Loop, true, BeginTime);
	Animation->AddAnimation(0, End, false, LoopTime);
	Animation->AddAnimation(0, ULeakArenaConfig::Get().IdleClip, true, EndTime);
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
		TalulahWalkWeight = 0.f;
		Sprite->SetRelativeLocation(TalulahFootAnchor);
		Animation->ClearTrack(2);
		Animation->ClearTrack(1);
		Animation->SetAnimation(0, ULeakArenaConfig::Get().DeathClip, false);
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
	AttackMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("AttackEffects"));
	AttackMesh->SetupAttachment(GetRootComponent());
	AttackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttackMesh->SetCanEverAffectNavigation(false);
	AttackMesh->SetCastShadow(false);
	AttackMesh->SetTranslucentSortPriority(1);
}

void ALeakArenaMode::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->AllowAudioPlayback())
	{
		for (const FLeakSoundSettings& Settings : GetDefault<ULeakAudioConfig>()->Sounds)
		{
			FLeakSoundPlayback& Playback = ArenaSounds.FindOrAdd(Settings.Event);
			SoundTriggers.AddUnique(Settings.Trigger.IsNone() ? Settings.Event : Settings.Trigger, Settings.Event);
			Playback.RequiredItem = Settings.RequiredItem;
			Playback.MinLevel = Settings.MinLevel;
			Playback.bSpatial = Settings.bSpatial;
			Playback.Attenuation = Settings.bSpatial ? Settings.Attenuation.LoadSynchronous() : nullptr;
			Playback.Pitch = FMath::Max(0.01f, Settings.Pitch);
			Playback.Volume = FMath::Max(0.f, Settings.Volume);
			Playback.MinInterval = FMath::Max(0., Settings.MinInterval);
			Playback.Sound = Playback.Volume > 0.f ? Settings.Asset.LoadSynchronous() : nullptr;
		}
	}
	SupplyRandom.GenerateNewSeed();
	RecordMesh->SetMaterial(0, MakeRecordMaterial(this, ShadowMaterial));
	AttackMesh->SetMaterial(0, MakeSpriteMaterial(this, ShadowMaterial, 1, 1, {FColor::White}));
	ShadowMaterial = MakeShadowMaterial(this, ShadowMaterial);
	for (const FLeakEnemyStats& Enemy : ULeakArenaConfig::Get().Enemies)
	{
		const FString& Path = Enemy.Skeleton;
		const FString Asset = FPackageName::GetShortName(Path);
		const FString ObjectPath = FString(Path) + TEXT(".") + Asset;
		const FString AtlasPath = FString(Path) + TEXT("_Atlas.") + Asset + TEXT("_Atlas");
		auto* Skeleton = LoadObject<USpineSkeletonDataAsset>(nullptr, *ObjectPath);
		auto* Atlas = LoadObject<USpineAtlasAsset>(nullptr, *AtlasPath);
		EnemySkeletons.Add(Skeleton);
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
				if (auto* Move = Data->findAnimation(TCHAR_TO_UTF8(*Enemy.MoveAnimation))) Durations.X = Move->getDuration();
				if (auto* Die = Data->findAnimation(TCHAR_TO_UTF8(*Enemy.DeathAnimation))) Durations.Y = Die->getDuration();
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
		const int32 RequestedStage = UGameplayStatics::GetIntOption(OptionsString, TEXT("Stage"), INDEX_NONE);
		if (RequestedStage != INDEX_NONE) SelectStage(RequestedStage);
		const FName RequestedOperator(*UGameplayStatics::ParseOption(OptionsString, TEXT("Operator")));
		if (ULeakOperatorConfig::Get().Find(RequestedOperator)) SelectedOperator = RequestedOperator;
		const FString Requested = UGameplayStatics::ParseOption(OptionsString, TEXT("Run"));
		const auto& Runs = ULeakRunConfig::Get();
		const FName RequestedId(*Requested);
		if (Runs.Find(RequestedId)) StartRun(RequestedId);
		else if (!Widget) StartRun(Runs.DefaultMode);
	}
	if (RunState == ELeakRunState::Combat)
	{
		const auto& Controls = ULeakArenaConfig::Get();
		bHasSpawnView = UpdateSpawnView(*Controller, *Pawn);
#if !UE_BUILD_SHIPPING
		if (Widget && Controller->WasInputKeyJustPressed(Controls.DeveloperKey))
		{
			bDeveloperPanelOpen = !bDeveloperPanelOpen;
			UpdateInputMode();
		}
		if (bHasSpawnView && PendingDeveloperSpawns > 0) SpawnDeveloperBatch();
#endif
		const FVector LocalInput = FVector(
			int32(Controller->IsInputKeyDown(Controls.ForwardKey)) - int32(Controller->IsInputKeyDown(Controls.BackKey)),
			int32(Controller->IsInputKeyDown(Controls.RightKey)) - int32(Controller->IsInputKeyDown(Controls.LeftKey)), 0).GetSafeNormal();
		FVector ViewLocation;
		FRotator ViewRotation;
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FRotationMatrix CameraAxes(ViewRotation);
		SlugSpriteRotation = FRotationMatrix::MakeFromXZ(
			CameraAxes.GetUnitAxis(EAxis::Y), CameraAxes.GetUnitAxis(EAxis::Z)).ToQuat();
		const FVector Movement = FRotator(0., ViewRotation.Yaw, 0.).RotateVector(LocalInput);
		bRequestedCast |= Controller->WasInputKeyJustPressed(Controls.CastKey);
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
			UpdateAttackVisuals(*Pawn);
		}
	}
	Snowfield->UpdateView(*Controller, Pawn->GetActorLocation());
	DrawField();
	if (Widget) Widget->Refresh(*this, *Pawn->Combat);
}

void ALeakArenaMode::PlayArenaSound(FName Event, TOptional<FVector> Origin)
{
	const auto* Pawn = Cast<ALeakArenaPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	for (auto It = SoundTriggers.CreateConstKeyIterator(Event); It; ++It)
	{
		auto& Cue = ArenaSounds.FindChecked(It.Value());
		if (Pawn && Pawn->Combat->Level < Cue.MinLevel) continue;
		if (!Cue.RequiredItem.IsNone() && (!Pawn || !Pawn->Combat->Loadout.Has(Cue.RequiredItem))) continue;
		PlaySoundCue(Cue, Pawn, Origin);
	}
}

void ALeakArenaMode::PlaySoundCue(FLeakSoundPlayback& Cue, const ALeakArenaPawn* Pawn, TOptional<FVector> Origin)
{
	if (!Cue.Sound) return;
	// Fixed-step catch-up can resolve several attacks or pickups within one audio frame.
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now < Cue.NextPlayTime) return;
	Cue.NextPlayTime = Now + Cue.MinInterval;
	if (Cue.bSpatial)
	{
		const FVector Location = Origin.Get(Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector);
		UGameplayStatics::PlaySoundAtLocation(this, Cue.Sound, Location, FRotator::ZeroRotator,
			Cue.Volume, Cue.Pitch, 0.f, Cue.Attenuation);
	}
	else UGameplayStatics::PlaySound2D(this, Cue.Sound, Cue.Volume, Cue.Pitch);
}

void ALeakArenaMode::ChangeState(ELeakRunState NewState)
{
	RunState = NewState;
	UpdateMusic();
	switch (NewState)
	{
	case ELeakRunState::Supply: PlayArenaSound(TEXT("Supply")); break;
	case ELeakRunState::Chest: PlayArenaSound(TEXT("Chest")); break;
	case ELeakRunState::Victory: PlayArenaSound(TEXT("Victory")); break;
	case ELeakRunState::Defeat: PlayArenaSound(TEXT("Defeat")); break;
	default: break;
	}
	Remainder = 0.;
	bRequestedCast = false;
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr)
		Pawn->SetRunAnimationState(NewState);
	UpdateInputMode();
}

void ALeakArenaMode::UpdateMusic()
{
	if (!GetWorld()->AllowAudioPlayback()) return;
	const auto* Audio = GetDefault<ULeakAudioConfig>();
	const auto& Themes = ULeakMapConfig::Get().Themes;
	const int32 Stage = Snowfield->CurrentMapIndex();
	FName Track;
	if (RunState == ELeakRunState::SelectMode) Track = Audio->MenuMusic;
	else if (RunState != ELeakRunState::Victory && RunState != ELeakRunState::Defeat && Themes.IsValidIndex(Stage))
		Track = Themes[Stage].BattleMusic;
	if (PlayingMusic == Track) return;

	if (IsValid(MusicPlayer))
	{
		MusicPlayer->OnAudioFinishedNative.RemoveAll(this);
		MusicPlayer->FadeOut(0.45f, 0.f);
	}
	MusicPlayer = nullptr;
	MusicLoop = nullptr;
	PlayingMusic = NAME_None;
	if (Track.IsNone() || Audio->MusicVolume <= 0.f) return;

	auto LoadSection = [Track](const TCHAR* Suffix)
	{
		const FString Asset = Track.ToString() + Suffix;
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Music/%s.%s"), *Asset, *Asset));
	};
	MusicLoop = LoadSection(TEXT("_loop"));
	if (!MusicLoop) return;
	USoundBase* Intro = LoadSection(TEXT("_intro"));
	MusicPlayer = UGameplayStatics::CreateSound2D(this, Intro ? Intro : MusicLoop.Get(), Audio->MusicVolume);
	if (!MusicPlayer) return;
	PlayingMusic = Track;
	if (Intro) MusicPlayer->OnAudioFinishedNative.AddUObject(this, &ALeakArenaMode::StartMusicLoop);
	MusicPlayer->FadeIn(0.45f);
}

void ALeakArenaMode::StartMusicLoop(UAudioComponent* FinishedIntro)
{
	if (FinishedIntro != MusicPlayer || !MusicLoop) return;
	MusicPlayer = UGameplayStatics::SpawnSound2D(this, MusicLoop, GetDefault<ULeakAudioConfig>()->MusicVolume);
}

void ALeakArenaMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(MusicPlayer))
	{
		MusicPlayer->OnAudioFinishedNative.RemoveAll(this);
		MusicPlayer->Stop();
	}
	Super::EndPlay(EndPlayReason);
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

bool ALeakArenaMode::SelectStage(int32 MapIndex)
{
	return RunState == ELeakRunState::SelectMode && Snowfield->SelectMap(MapIndex);
}

bool ALeakArenaMode::StartRun(FName ModeId)
{
	if (RunState != ELeakRunState::SelectMode) return false;
	ALeakArenaPawn* Pawn = Cast<ALeakArenaPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Pawn) return false;
	const FLeakRunRules* Selected = ULeakRunConfig::Get().Find(ModeId);
	const auto* Operator = ULeakOperatorConfig::Get().Find(SelectedOperator);
	if (!Selected || !Selected->IsPlayable() || !Operator) return false;
	if (!Operator->IsTalulah())
	{
		const FString Object = Operator->Rig + TEXT(".") + FPackageName::GetShortName(Operator->Rig);
		const FString Atlas = Operator->Rig + TEXT("_Atlas.") + FPackageName::GetShortName(Operator->Rig) + TEXT("_Atlas");
		if (Operator->Ranks.IsEmpty() || !Pawn->SetOperatorRig(Object, Atlas)) return false;
	}
	else Pawn->SetOperatorRig(ULeakArenaConfig::Get().PlayerSkeleton, ULeakArenaConfig::Get().PlayerAtlas);
	Pawn->Combat->Operator = Operator;
	Pawn->Combat->MaxHealth = Operator->IsTalulah() ? ULeakArenaConfig::Get().PlayerHealth : Operator->Health;
	Pawn->Combat->Health = Pawn->Combat->MaxHealth;
	Pawn->Combat->SkillReadyAt = Operator->Skill().InitialCooldown;
	ActiveRules = Selected;
	Pawn->Combat->Loadout.Initialize(Rules().Slots, Rules().StartingItems, Rules().DamageBonusPercent, Operator->Weapon);
	NextElite = Rules().FirstEliteTime;
	NextSpawn = Wave().Start;
	Pawn->Combat->InitializeStartingEffects();
	for (const FLeakItemArt& Item : ULeakItemConfig::Get().Items)
		if (Pawn->Combat->Loadout.Has(Item.Id)) EquipWeaponPattern(*Pawn, Item.Id);
	if (Rules().bSeeded)
	{
		Seed = UGameplayStatics::GetIntOption(OptionsString, TEXT("Seed"), ULeakArenaConfig::Get().DefaultSeed);
		SupplyRandom.Initialize(Seed);
		SpawnRandom.Initialize(Seed ^ 0x56ea);
		Snowfield->SetRunSeed(Seed);
		UE_LOG(LogTemp, Display, TEXT("LEAK Run seed=%d duration=%.0f"), Seed, Duration());
	}
	else
	{
		SpawnRandom.GenerateNewSeed();
	}
	++RewardRevision;
	ChangeState(ELeakRunState::Combat);
	PlayArenaSound(TEXT("Deploy"));
	return true;
}

void ALeakArenaMode::CheckSupply(const ULeakCombatComponent& Combat)
{
	if (bSupplyExhausted || Combat.Experience < Combat.ExperienceNeeded()) return;
	if (Combat.Level == 1)
	{
		Offers.Reset();
		for (FName Entry : Rules().FirstOffer)
		{
			const FName Item = Combat.Operator ? Combat.Operator->ResolveItem(Entry) : Entry;
			if (Offers.Num() < ULeakItemConfig::Get().OfferLimit() && Combat.Loadout.CanTake(Item)) Offers.AddUnique(Item);
		}
	}
	if (Combat.Level != 1 || Offers.IsEmpty())
		Offers = Combat.Loadout.Draw(!Rules().bEliteChests || ReadyLevelsWithoutChest >= ULeakItemConfig::Get().EvolutionWaitLevels, SupplyRandom);
	if (!Offers.IsEmpty()) ChangeState(ELeakRunState::Supply);
}

void ALeakArenaMode::ChooseUpgrade(int32 Slot)
{
	const bool bChest = RunState == ELeakRunState::Chest;
	if ((!bChest && RunState != ELeakRunState::Supply) || !Offers.IsValidIndex(Slot) || FPlatformTime::Seconds() < NextChoiceInput) return;
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr;
	if (!Pawn) return;
	const FName Choice = Offers[Slot];
	const TArray<FName> Ready = Pawn->Combat->Loadout.Evolutions();
	if (!Pawn->Combat->ApplyUpgrade(Choice, Elapsed, bChest)) return;
	EquipWeaponPattern(*Pawn, Choice);
	PlayArenaSound(TEXT("Confirm"));
	++RewardRevision;
	if (bChest || Ready.IsEmpty() || Ready.Contains(Choice)) ReadyLevelsWithoutChest = 0;
	else ++ReadyLevelsWithoutChest;
	if (Ready.Contains(Choice) && FirstEvolution < 0.) FirstEvolution = Elapsed;
	if (Rules().bLogRun)
		UE_LOG(LogTemp, Display, TEXT("LEAK Reward seed=%d t=%.2f level=%d chest=%d choice=%s firstEvolution=%.2f %s"),
			Seed, Elapsed, Pawn->Combat->Level, int32(bChest), *Choice.ToString(), FirstEvolution, *Pawn->Combat->Loadout.Summary());
	bSupplyExhausted = !Pawn->Combat->Loadout.HasUpgrades(!Rules().bEliteChests || ReadyLevelsWithoutChest >= ULeakItemConfig::Get().EvolutionWaitLevels);
	Offers.Reset();
	ChangeState(ELeakRunState::Combat);
	CheckSupply(*Pawn->Combat);
	if (RunState == ELeakRunState::Supply) NextChoiceInput = FPlatformTime::Seconds() + ULeakArenaConfig::Get().ChoiceDelay;
	if (Widget) Widget->Refresh(*this, *Pawn->Combat);
}

void ALeakArenaMode::RestartRun(bool bReturnToMenu)
{
	if (bRestarting || (RunState != ELeakRunState::Victory && RunState != ELeakRunState::Defeat)) return;
	bRestarting = true;
	FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	if (FPackageName::IsTempPackage(Map)) Map = UGameMapsSettings::GetGameDefaultMap();
	FString Options;
	if (!bReturnToMenu)
	{
		Options = TEXT("Run=") + Rules().Id.ToString();
		if (Rules().bSeeded) Options += FString::Printf(TEXT("?Seed=%d"), Seed);
		Options += FString::Printf(TEXT("?Stage=%d"), Snowfield->CurrentMapIndex());
	}
	if (!Options.IsEmpty()) Options += TEXT("?");
	Options += TEXT("Operator=") + SelectedOperator.ToString();
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

TArray<int32, TInlineAllocator<4>> ALeakArenaMode::EntryEdges() const
{
	switch (Wave().Pattern)
	{
	case ELeakEntryPattern::Front:
		if (Wave().FlankEvery > 0 && (WaveBatch + 1) % Wave().FlankEvery == 0) return {0, (WaveBatch / Wave().FlankEvery) % 2 ? 1 : 3};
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
	if (Wave().Pattern != ELeakEntryPattern::Surround || Rules().bEliteChests || Wave().ReinforcementEvery > 0)
	{
		const auto Edges = EntryEdges();
		const bool bEliteDue = Rules().bEliteChests && Elapsed >= NextElite && LivingSlugs < Rules().EnemyLimit;
		// Leave room for the scheduled chest carrier even if the player kites a full horde.
		const int32 SpawnLimit = Rules().EnemyLimit - (Rules().bEliteChests && !bEliteDue ? 1 : 0);
		const int32 Count = FMath::Min(Wave().Batch, SpawnLimit - LivingSlugs);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Edge = Edges.IsEmpty() ? SpawnRandom.RandRange(0, 3) : Edges[Index % Edges.Num()];
			const bool bSpawnElite = bEliteDue && Index == 0;
			FName Kind = Wave().Enemy;
			if (bSpawnElite) Kind = Rules().EliteEnemy;
			else if (Wave().ReinforcementEvery > 0 && Index % Wave().ReinforcementEvery == 0) Kind = Wave().Reinforcement;
			if (SpawnEnemyAtEdge(Manager, Edge, SpawnRandom.FRandRange(0.45f, 0.55f), Kind) && bSpawnElite)
				NextElite += Rules().EliteInterval;
		}
		++WaveBatch;
		return;
	}
	const int32 Count = FMath::Min(Wave().Batch, Rules().EnemyLimit - LivingSlugs);
	const int32 Edge = SpawnRandom.RandRange(0, 3);
	const double Along = SpawnRandom.FRandRange(0.1f, 0.8f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		SpawnEnemyAtEdge(Manager, Edge, Along + 0.03 * Index, Wave().Enemy);
	}
}

bool ALeakArenaMode::SpawnEnemyAtEdge(FMassEntityManager& Manager, int32 Edge, double Along, FName Kind)
{
	if (!bHasSpawnView) return false;
	const FPlane& Plane = SpawnPlanes[Edge];
	const FVector Border = FMath::Lerp(SpawnCorners[Edge], SpawnCorners[(Edge + 1) % 4], Along);
	const FVector Outward = Plane.GetNormal().GetSafeNormal2D();
	const double GroundSlope = FVector::DotProduct(Plane.GetNormal(), Outward);
	if (GroundSlope <= UE_KINDA_SMALL_NUMBER) return false;
	const int32 EnemyIndex = ULeakArenaConfig::Get().EnemyIndex(Kind);
	if (!EnemyVisualRadii.IsValidIndex(EnemyIndex)) return false;
	const double Radius = EnemyVisualRadii[EnemyIndex];
	const FVector Candidate = Border + Outward * ((Radius + 80.) / GroundSlope);
	const FVector Foot = Snowfield->MoveAroundTrees(Candidate, FVector::ZeroVector, ULeakArenaConfig::Get().Enemy(Kind).BodyRadius, false);
	const double Clearance = Plane.PlaneDot(Foot);
	if (!FMath::IsFinite(Clearance) || Clearance <= Radius) return false;
	const FMassEntityHandle Entity = Manager.CreateEntity(SlugArchetype);
	FLeakSlugFragment& Slug = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Entity);
	Slug.Position = FVector(Foot.X, Foot.Y, 35.);
	Slug.Kind = Kind;
	Slug.Health = ULeakArenaConfig::Get().Enemy(Kind).Health;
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
	if (RunState != ELeakRunState::Combat || !bDeveloperPanelOpen || !Snowfield->SwitchMap()) return false;
	UpdateMusic();
	return true;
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
	const int32 PreviousHeatWave = Combat.HeatWaveId;
	Combat.AdvanceHeater(Elapsed, Step, From, PlayerPosition);
	if (Combat.HeatWaveId != PreviousHeatWave) PlayArenaSound(TEXT("AltarPulse"), Combat.HeatCenter);
	Combat.AdvanceBarrier(Elapsed);
	const auto& ItemConfig = ULeakItemConfig::Get();
	bool bCastStarted = false;
	if (bRequestedCast)
	{
		if (Combat.StartCast(Elapsed, Pawn.Facing))
		{
			bCastStarted = true;
			Pawn.PlayCastAnimation(Combat.Skill().Duration);
			PlayArenaSound(TEXT("SkillCast"));
		}
		bRequestedCast = false;
	}
	int32 Rays = 0;
	if (Combat.TakeFireWave(Elapsed, Rays))
	{
		PlayArenaSound(TEXT("FireWave"));
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			const double Angle = (Ray - (Rays - 1) / 2.) * ItemConfig.Skill.RayAngle;
			Shots.Add({PlayerPosition, Combat.CastDirection.RotateAngleAxis(Angle, FVector::UpVector), ItemConfig.Skill.Range});
		}
	}

	FMassEntityManager& Manager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	while (Rules().Waves.IsValidIndex(WaveIndex + 1) && Elapsed >= Rules().Waves[WaveIndex + 1].Start)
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
	const auto& Arena = ULeakArenaConfig::Get();
	const auto* Sword = Combat.Loadout.HasEffect(ELeakItemEffect::Sword) ? &Combat.Loadout.Sword() : nullptr;
	FVector AttackDirection = FVector::ZeroVector;
	double NearestSquared = Sword ? FMath::Square(Sword->Reach) : 0.;
	const bool bCanSlash = Sword && !Combat.IsCasting() && Elapsed >= Combat.NextSlash;
	const bool bCanFire = Combat.Loadout.HasEffect(ELeakItemEffect::Ballista) && Elapsed >= Combat.NextBolt;
	double NearestBoltSquared = bCanFire ? FMath::Square(Combat.Loadout.Ballista().Range) : 0.;
	FVector BoltDirection = FVector::ZeroVector;
	const float PulseDamage = Combat.WaveRadius >= 0. ? Combat.Damage(Combat.Loadout.Altar().Damage, ELeakDamage::Arts) : 0.f;
	const double PreviousContactHit = Combat.LastContactHitTime();
	for (int32 Index = DeathBlasts.Num() - 1; Index >= 0; --Index)
	{
		const FDeathBlast& Blast = DeathBlasts[Index];
		if (Elapsed < Blast.Expires) continue;
		Blasts.Add({Blast.Center, Elapsed + ULeakVisualConfig::Get().FlashSeconds, Blast.Radius});
		if (FVector::DistSquared2D(PlayerPosition, Blast.Center) <= FMath::Square(Blast.Radius))
			Combat.TakeHit(Elapsed, Blast.Damage, false);
		DeathBlasts.RemoveAtSwap(Index);
	}
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
		{
			if (Slug.Health <= 0.f) continue;
			const FVector OldPosition = Slug.Position;
			const FVector Offset = PlayerPosition - Slug.Position;
			const double Distance = Offset.Size2D();
			const FVector Direction = Offset.GetSafeNormal2D();
			const auto& Enemy = Arena.Enemy(Slug.Kind);
			if (Elapsed >= Slug.StunUntil && Distance <= Arena.ContactRadius) Combat.TakeContactHit(Elapsed, Enemy.ContactDamage);
			else if (Elapsed >= Slug.StunUntil)
			{
				const double Speed = Enemy.Speed * (Elapsed < Slug.SlowUntil ? ItemConfig.SlowMultiplier : 1.);
				const FVector Travel = Direction * FMath::Min(Speed * Step, Distance - Arena.ContactRadius + 1.);
				Slug.Position = Snowfield->MoveAroundTrees(Slug.Position, Travel, Enemy.BodyRadius, true);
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
	if (!Combat.UsesFireWaves()) AdvanceOperatorWeapon(Pawn, Manager, Context, bCastStarted, Step);
	if (!AttackDirection.IsNearlyZero())
	{
		Combat.NextSlash = Elapsed + Sword->Cooldown;
		Pawn.PlaySlash(AttackDirection);
		PlayArenaSound(TEXT("SwordSwing"));
		SlashOrigin = PlayerPosition;
		SlashDirection = AttackDirection;
		SlashReach = Sword->Reach;
		SlashHalfAngle = Sword->HalfAngle;
		const double SlashMinimumDot = FMath::Cos(FMath::DegreesToRadians(SlashHalfAngle));
		const float SlashDamage = Combat.Damage(Sword->Damage, ELeakDamage::Physical);
		SlashVisibleUntil = Elapsed + ULeakVisualConfig::Get().SlashSeconds;
		TOptional<FVector> SwordHitLocation;
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (FLeakSlugFragment& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
			{
				if (Slug.Health <= 0.f) continue;
				const FVector Offset = Slug.Position - PlayerPosition;
				if (Offset.SizeSquared2D() <= FMath::Square(SlashReach) &&
					(Offset.IsNearlyZero(16.) || FVector::DotProduct(Offset.GetSafeNormal2D(), AttackDirection) >= SlashMinimumDot))
				{
					DamageSlug(Slug, SlashDamage, PlayerPosition, ELeakDamage::Physical);
					if (!SwordHitLocation.IsSet()) SwordHitLocation = Slug.Position;
				}
			}
		});
		if (SwordHitLocation.IsSet()) PlayArenaSound(TEXT("SwordHit"), SwordHitLocation);
	}
	if (!BoltDirection.IsNearlyZero())
	{
		PlayArenaSound(TEXT("BallistaFire"));
		const FLeakBoltStats& Stats = Combat.Loadout.Ballista();
		const int32 Spread = Combat.Loadout.HasEffect(ELeakItemEffect::Volley) ? ItemConfig.VolleySidePairs : 0;
		for (int32 Ray = -Spread; Ray <= Spread; ++Ray)
			Bolts.Add({PlayerPosition, BoltDirection.RotateAngleAxis(Ray * ItemConfig.VolleyAngleStep, FVector::UpVector),
				Stats.Range, Stats.Pierce, Combat.Damage(Stats.Damage, ELeakDamage::Physical), {}});
		Combat.NextBolt = Elapsed + Stats.Cooldown * Combat.DeviceCooldownScale();
	}
	if (Combat.LastContactHitTime() != PreviousContactHit && Combat.Health > 0.f)
		PlayArenaSound(TEXT("ContactHit"));
	DetonateEmbers(Context, Combat);
	AdvanceBolts(Manager, Context, Step);
	AdvanceShots(Context, Combat, Step);
	AdvanceWeaponPatterns(Context, Pawn);
	ResolveDeaths(Manager, Context);
	const double PickupRadiusSquared = FMath::Square(Combat.Loadout.ExperiencePickupRadius());
	const int32 PreviousExperience = Combat.Experience;
	for (int32 Index = ExperienceDrops.Num() - 1; Index >= 0; --Index)
	{
		FLeakExperienceDrop& Drop = ExperienceDrops[Index];
		if (Drop.PickupTime >= 0.)
		{
			if (Elapsed - Drop.PickupTime >= Arena.ExperiencePickupSeconds)
				ExperienceDrops.RemoveAtSwap(Index, EAllowShrinking::No);
		}
		else if (FVector::DistSquared2D(Drop.Position, PlayerPosition) <= PickupRadiusSquared)
		{
			Drop.PickupTime = Elapsed;
			Combat.Experience += Drop.Value;
			Combat.OnRecordCollected(Elapsed);
		}
	}
	if (Combat.Experience > PreviousExperience) PlayArenaSound(TEXT("RecordPickup"));
	if (Rules().bLogRun && Elapsed >= NextMinute)
	{
		UE_LOG(LogTemp, Display, TEXT("LEAK Minute seed=%d t=%d level=%d xp=%d kills=%d firstEvolution=%.2f %s"),
			Seed, NextMinute, Combat.Level, Combat.Experience, Kills, FirstEvolution, *Combat.Loadout.Summary());
		NextMinute += 60;
	}
	if (Combat.Health <= 0.f) ChangeState(ELeakRunState::Defeat);
	else if (Elapsed >= Duration()) ChangeState(ELeakRunState::Victory);
	else
	{
		const int32 Chest = Chests.IndexOfByPredicate([&](const FVector& P) { return FVector::DistSquared2D(P, PlayerPosition) <= FMath::Square(Arena.ChestPickupRadius); });
		if (Chest != INDEX_NONE)
		{
			Chests.RemoveAtSwap(Chest);
			Offers = Combat.Loadout.DrawChest(SupplyRandom);
			ReadyLevelsWithoutChest = 0;
			if (!Offers.IsEmpty()) ChangeState(ELeakRunState::Chest);
		}
		else CheckSupply(Combat);
	}
}

void ALeakArenaMode::DetonateEmbers(FMassExecutionContext& Context, ULeakCombatComponent& Combat)
{
	if (Combat.WaveRadius < 0. || !Combat.Loadout.HasEffect(ELeakItemEffect::Detonation)) return;
	const auto& ItemConfig = ULeakItemConfig::Get();
	TArray<FVector, TInlineAllocator<8>> Centers;
	Combat.Embers.RemoveAllSwap([&](const FLeakEmber& Ember)
	{
		const double Distance = FVector::Dist2D(Ember.Position, Combat.HeatCenter);
		if (Distance < Combat.PreviousRadius || Distance > Combat.WaveRadius) return false;
		Centers.Add(Ember.Position);
		Blasts.Add({Ember.Position, Elapsed + ULeakVisualConfig::Get().FlashSeconds, ItemConfig.DetonationRadius});
		return true;
	});
	if (Centers.IsEmpty()) return;
	PlayArenaSound(TEXT("EmberDetonation"), Centers[0]);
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
		if (!Hits.IsEmpty()) PlayArenaSound(TEXT("BallistaHit"), Bolt.Position + Bolt.Direction * Hits[0].Entry);
		for (const FHit& Hit : Hits)
		{
			auto& Target = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Hit.Entity);
			DamageSlug(Target, Bolt.Damage, Bolt.Position, Bolt.Type);
			if (Bolt.Projectile == ELeakProjectile::WolfBlade) Target.ApplySpiritualDestruction(Elapsed);
			if (Bolt.FollowUpArtsDamage > 0.f) DamageSlug(Target, Bolt.FollowUpArtsDamage, Bolt.Position, ELeakDamage::Arts);
			if (Bolt.Knockback > 0. && Target.Health > 0.f)
			{
				const double Radius = ULeakArenaConfig::Get().Enemy(Target.Kind).BodyRadius;
				Target.Position = Snowfield->MoveAroundTrees(Target.Position, Bolt.Direction * Bolt.Knockback, Radius, true);
			}
			Bolt.Hit.Add(Hit.Entity);
			Blasts.Add({Bolt.Position + Bolt.Direction * Hit.Entry, Elapsed + ULeakVisualConfig::Get().FlashSeconds, 38., true});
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
			PlayArenaSound(TEXT("FireImpact"), Center);
			Blasts.Add({Center, Elapsed + ULeakVisualConfig::Get().FlashSeconds, Skill.BlastRadius});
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

void ALeakArenaMode::EquipWeaponPattern(ALeakArenaPawn& Pawn, FName Item)
{
	const auto& Definition = ULeakItemConfig::Get().Item(Item);
	if (Definition.WeaponRanks.IsEmpty() || WeaponPatterns.Contains(Item)) return;
	UClass* Pattern = Definition.WeaponPattern.IsNull() ? ULeakWeaponPattern::StaticClass() : Definition.WeaponPattern.LoadSynchronous();
	if (!ensureMsgf(Pattern && !Pattern->HasAnyClassFlags(CLASS_Abstract), TEXT("Invalid weapon pattern on %s"), *Item.ToString())) return;
	WeaponPatterns.Add(Item, NewObject<ULeakWeaponPattern>(&Pawn, Pattern));
	NextWeaponAttack.Add(Item, Elapsed);
}

void ALeakArenaMode::AdvanceWeaponPatterns(FMassExecutionContext& Context, ALeakArenaPawn& Pawn)
{
	for (const auto& Pair : WeaponPatterns)
	{
		double& Next = NextWeaponAttack.FindChecked(Pair.Key);
		if (Elapsed < Next) continue;
		const auto& Ranks = ULeakItemConfig::Get().Item(Pair.Key).WeaponRanks;
		const int32 Rank = Pawn.Combat->Loadout.Rank(Pair.Key);
		const auto& Settings = Ranks[FMath::Clamp(Rank - 1, 0, Ranks.Num() - 1)];
		Next = Elapsed + FMath::Max(CombatStep, Settings.Interval * Pawn.Combat->DeviceCooldownScale());
		TArray<FVector> Targets;
		const FVector Origin = Pawn.GetActorLocation();
		const double RangeSquared = FMath::Square(FMath::Max(0., Settings.TargetRange));
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (const auto& Slug : Chunk.GetFragmentView<FLeakSlugFragment>())
				if (Slug.Health > 0.f && FVector::DistSquared2D(Origin, Slug.Position) <= RangeSquared) Targets.Add(Slug.Position);
		});
		for (const auto& Strike : Pair.Value->Attack(&Pawn, Rank, Settings, Targets, Elapsed))
		{
			if (Strike.Radius <= 0. || Strike.Center.ContainsNaN()) continue;
			if (!Strike.Sound.IsNone()) PlayArenaSound(Strike.Sound, Strike.Center);
			Blasts.Add({Strike.Center, Elapsed + ULeakVisualConfig::Get().FlashSeconds, Strike.Radius});
			const auto Type = Strike.bPhysical ? ELeakDamage::Physical : ELeakDamage::Arts;
			const float Damage = Pawn.Combat->Damage(Strike.Damage, Type);
			SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
			{
				for (auto& Slug : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
				{
					if (Slug.Health <= 0.f || FVector::DistSquared2D(Strike.Center, Slug.Position) > FMath::Square(Strike.Radius)) continue;
					DamageSlug(Slug, Damage, Strike.Center, Type);
					Slug.SlowUntil = FMath::Max(Slug.SlowUntil, Elapsed + Strike.SlowSeconds);
				}
			});
		}
	}
}

void ALeakArenaMode::DamageSlug(FLeakSlugFragment& Slug, float Damage, const FVector& Source, ELeakDamage Type)
{
	if (Slug.Health <= 0.f || Damage <= 0.f) return;
	const auto& Enemy = ULeakArenaConfig::Get().Enemy(Slug.Kind);
	if (Elapsed < Slug.SpiritualDestructionUntil) Damage *= 1.15f;
	if (Type == ELeakDamage::Arts)
	{
		const float Spray = Elapsed < Slug.FlameVulnerableUntil ? 0.25f : 0.f;
		const float Field = Elapsed < Slug.ArtsVulnerableUntil ? Slug.ArtsVulnerability : 0.f;
		Damage *= 1.f + FMath::Max(Spray, Field);
	}
	if (SelectedOperator == TEXT("W") && Type == ELeakDamage::Physical && Elapsed < Slug.StunUntil) Damage *= 1.4f;
	if (SelectedOperator == TEXT("SilverAsh") && (Enemy.bDropsChest || Slug.Kind == TEXT("Hound"))) Damage *= 1.15f;
	Slug.Health -= Damage * (Type == ELeakDamage::Physical ? Enemy.PhysicalMultiplier : Enemy.ArtsMultiplier);
	FLeakSlugVisual& Visual = SlugVisuals[Slug.VisualIndex];
	if (Enemy.bShowHealth) Visual.HealthFraction = FMath::Clamp(Slug.Health / Enemy.Health, 0.f, 1.f);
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
			const auto& Enemy = ULeakArenaConfig::Get().Enemy(Slugs[Index].Kind);
			if (Enemy.DeathBlastDamage > 0.f && Elapsed >= Slugs[Index].SpiritualDestructionUntil)
				DeathBlasts.Add({Slugs[Index].Position, Elapsed + Enemy.DeathBlastDelay, Enemy.DeathBlastRadius, Enemy.DeathBlastDamage});
			if (Visual.Animation) Visual.Animation->SetAnimation(0, Enemy.DeathAnimation, false);
			if (Enemy.Experience > 0) ExperienceDrops.Add({Slugs[Index].Position, Enemy.Experience});
			if (Rules().bEliteChests && Enemy.bDropsChest) Chests.Add(Slugs[Index].Position);
		}
	});
	if (Defeated.IsEmpty()) return;
	PlayArenaSound(TEXT("EnemyDeath"), Manager.GetFragmentDataChecked<FLeakSlugFragment>(Defeated[0]).Position);
	for (const FMassEntityHandle Entity : Defeated) Manager.DestroyEntity(Entity);
	Kills += Defeated.Num();
	LivingSlugs -= Defeated.Num();
}

int32 ALeakArenaMode::CreateSlugVisual(double Phase, const FVector& GroundPosition, FName Kind)
{
	const int32 Index = SlugVisuals.Add(FLeakSlugVisual{});
	FLeakSlugVisual& Visual = SlugVisuals[Index];
	Visual.GroundPosition = GroundPosition;
	Visual.Kind = Kind;
	const int32 EnemyIndex = ULeakArenaConfig::Get().EnemyIndex(Kind);
	Visual.MoveDuration = EnemyClipDurations[EnemyIndex].X;
	Visual.DeathDuration = EnemyClipDurations[EnemyIndex].Y;
	if (Visual.MoveDuration <= 0.f || Visual.DeathDuration <= 0.f) return Index;

	Visual.ClipStart = Elapsed - Phase * Visual.MoveDuration;
	Visual.Animation = NewObject<USpineSkeletonAnimationComponent>(this);
	Visual.Animation->SkeletonData = EnemySkeletons[EnemyIndex];
	Visual.Animation->Atlas = EnemyAtlases[EnemyIndex];
	AddInstanceComponent(Visual.Animation);
	Visual.Animation->RegisterComponent();
	Visual.Animation->SetComponentTickEnabled(false);
	Visual.Animation->SetAnimation(0, ULeakArenaConfig::Get().Enemy(Kind).MoveAnimation, true);

	Visual.Renderer = NewObject<USpineSkeletonRendererComponent>(this);
	Visual.Renderer->SetupAttachment(GetRootComponent());
	Visual.Renderer->SetRelativeScale3D(FVector(SlugSkeletonScale));
	Visual.Renderer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual.Renderer->SetCastShadow(false);
	AddInstanceComponent(Visual.Renderer);
	Visual.Renderer->SetWorldLocationAndRotation(GroundPosition, SlugSpriteRotation);
	Visual.Renderer->RegisterComponent();
	Visual.Renderer->SetComponentTickEnabled(false);
	const FVector2D& ShadowSize = ULeakArenaConfig::Get().Enemies[EnemyIndex].ShadowSize;
	Visual.Shadow = CreateContactShadow(Visual.Renderer, ShadowPlane, ShadowMaterial, ShadowPlaneScale(ShadowSize));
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
			{
				const FVector2D& ShadowSize = ULeakArenaConfig::Get().Enemy(Visual.Kind).ShadowSize;
				Visual.Shadow->SetWorldScale3D(ShadowPlaneScale(ShadowSize * Opacity));
			}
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
			FMath::Clamp((Elapsed - Drop.PickupTime) / FMath::Max(UE_DOUBLE_SMALL_NUMBER, ULeakArenaConfig::Get().ExperiencePickupSeconds), 0., 1.);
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

void ALeakArenaMode::DrawField() const
{
	UWorld* World = GetWorld();
	for (const FLeakSlugVisual& Slug : SlugVisuals)
	{
		if (!Slug.Animation)
			GroundRing(World, Slug.GroundPosition, 32., Slug.Kind == TEXT("Slug") ? FColor::Silver : FColor::Red, 3.f);
		if (ULeakArenaConfig::Get().Enemy(Slug.Kind).bShowHealth && !Slug.bDying)
		{
			const FVector Left = Slug.GroundPosition + SlugSpriteRotation.GetAxisZ() * 120. - SlugSpriteRotation.GetAxisX() * 32.;
			DrawDebugLine(World, Left, Left + SlugSpriteRotation.GetAxisX() * (64. * Slug.HealthFraction), FColor::Red, false, 0.f, 0, 5.f);
		}
	}
}
