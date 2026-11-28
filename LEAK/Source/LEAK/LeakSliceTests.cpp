#if WITH_DEV_AUTOMATION_TESTS

#include "LeakArenaMode.h"
#include "Camera/CameraComponent.h"
#include "LeakSnowfieldComponent.h"
#include "ProceduralMeshComponent.h"
#include "LeakArenaWidget.h"
#include "SpineSkeletonAnimationComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "MassEntitySubsystem.h"
#include "MassExecutionContext.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakCombatTimingTest, "LEAK.Slice.CombatTiming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakCombatTimingTest::RunTest(const FString& Parameters)
{
	ULeakCombatComponent* Combat = NewObject<ULeakCombatComponent>();
	TestTrue(TEXT("Skill is ready at the start of a run"), Combat->StartCast(0., FVector::RightVector));
	TestFalse(TEXT("Cannot change aim during a cast"), Combat->StartCast(1., FVector::ForwardVector));
	TestEqual(TEXT("Aim remains locked"), Combat->CastDirection, FVector::RightVector);
	TArray<int32> Waves;
	for (int32 Frame = 0; Frame <= 360; ++Frame)
	{
		int32 Rays = 0;
		if (Combat->TakeFireWave(Frame / 60., Rays)) Waves.Add(Rays);
	}
	const TArray<int32> Expected = {3, 3, 3, 5, 5, 5, 5};
	TestTrue(TEXT("Seven waves with the overload spread"), Waves == Expected);
	TestFalse(TEXT("Sword available after six seconds"), Combat->IsCasting());
	TestEqual(TEXT("Recharge starts at cast end"), Combat->SkillReadyAt, 66.);
	TestFalse(TEXT("Cannot cast before cooldown ends"), Combat->StartCast(65.99, FVector::ForwardVector));
	TestTrue(TEXT("Can cast again when cooldown ends"), Combat->StartCast(66., FVector::ForwardVector));

	Combat->Experience = 11;
	Combat->ApplyUpgrade(ELeakUpgrade::Heater);
	TestEqual(TEXT("First level carries excess experience"), Combat->Experience, 7);
	const double Step = 1. / 60.;
	for (int32 Frame = 1; Frame <= 540; ++Frame)
	{
		const FVector From((Frame - 1) * 5., 0., 0.);
		Combat->AdvanceHeater(Frame * Step, Step, From, From + FVector(5., 0., 0.));
		if (Frame == 495) TestTrue(TEXT("Warning precedes expansion"), Combat->IsWarning(Frame * Step));
		if (Frame == 537) TestTrue(TEXT("Level two reaches 3.2 metres"), FMath::IsNearlyEqual(Combat->WaveRadius, 320., 0.01));
	}
	TestEqual(TEXT("One heat wave"), Combat->HeatWaveId, 1);
	TestTrue(TEXT("Center locks at warning end"), Combat->HeatCenter.Equals(FVector(2550., 0., 0.), 0.01));
	TestEqual(TEXT("Only unexpired embers remain"), Combat->Embers.Num(), 7);
	for (int32 Sample = 19; Sample <= 25; ++Sample)
	{
		const FVector ExpectedPoint(Sample * 105., 0., 0.);
		TestTrue(TEXT("Ember lies on the sampled path"), Combat->Embers.ContainsByPredicate(
			[&](const FLeakEmber& Ember) { return Ember.Position.Equals(ExpectedPoint, 0.01); }));
	}
	for (int32 Frame = 541; Frame <= 700; ++Frame)
		Combat->AdvanceHeater(Frame * Step, Step, FVector::ZeroVector, FVector::ZeroVector);
	TestTrue(TEXT("Stationary player leaves no new embers"), Combat->Embers.IsEmpty());

	auto* SkillCombat = NewObject<ULeakCombatComponent>();
	SkillCombat->Experience = 500;
	TestTrue(TEXT("Fresh combat casts at start"), SkillCombat->StartCast(0., FVector::RightVector));
	int32 DummyRays = 0;
	while (SkillCombat->IsCasting()) SkillCombat->TakeFireWave(6., DummyRays);
	TestTrue(TEXT("FowlPate applies cleanly"), SkillCombat->ApplyUpgrade(ELeakUpgrade::FowlPate, 26.));
	TestTrue(TEXT("FowlPate boosts skill charge rate"), FMath::IsNearlyEqual(SkillCombat->SkillChargeRate(), 1.35, 0.001));
	TestTrue(TEXT("FowlPate reduces device cooldowns"), FMath::IsNearlyEqual(SkillCombat->DeviceCooldownScale(), 0.92, 0.001));
	TestTrue(TEXT("FowlPate rescales remaining skill cooldown"), FMath::IsNearlyEqual(SkillCombat->SkillReadyAt, 26. + 40. / 1.35, 0.001));
	TestTrue(TEXT("GaulishCoin applies cleanly"), SkillCombat->ApplyUpgrade(ELeakUpgrade::GaulishCoin, 26.));
	TestTrue(TEXT("GaulishCoin grants instant skill charge"), FMath::IsNearlyEqual(SkillCombat->SkillReadyAt, 26. + 19. / 1.35, 0.001));
	SkillCombat->OnRecordCollected(26.);
	TestTrue(TEXT("Collected record shortens skill cooldown"), FMath::IsNearlyEqual(SkillCombat->SkillReadyAt, 26. + 18.4 / 1.35, 0.001));
	TestTrue(TEXT("Next cast uses accelerated recharge"), SkillCombat->StartCast(100., FVector::ForwardVector));
	TestTrue(TEXT("Accelerated recharge ends early"), FMath::IsNearlyEqual(SkillCombat->SkillReadyAt, 106. + 60. / 1.35, 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakLoadoutTest, "LEAK.Slice.Loadout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakLoadoutTest::RunTest(const FString& Parameters)
{
	using Choice = ELeakUpgrade;
	auto* Combat = NewObject<ULeakCombatComponent>();
	TestEqual(TEXT("Slice has six slots per item group"), Combat->Loadout.Slots(), 6);
	TestFalse(TEXT("Cards require enough records"), Combat->ApplyUpgrade(Choice::LivingArmor));
	Combat->Experience = 500;
	Combat->ApplyUpgrade(Choice::LivingArmor);
	const int32 BeforeDuplicate = Combat->Experience;
	TestFalse(TEXT("Duplicate relic rejected"), Combat->ApplyUpgrade(Choice::LivingArmor));
	TestEqual(TEXT("Rejected card costs no records"), Combat->Experience, BeforeDuplicate);
	Combat->ApplyUpgrade(Choice::SteamArmor);
	Combat->TakeContactHit(1.);
	Combat->TakeContactHit(1.75);
	TestEqual(TEXT("Armor reduces the hit and extends immunity"), Combat->Barrier, 38.f);
	for (int32 Time = 2; Time <= 7; ++Time) Combat->TakeContactHit(Time);
	TestEqual(TEXT("Damage over the barrier reaches health"), Combat->Health, 96.f);
	Combat->AdvanceBarrier(36.99);
	TestEqual(TEXT("Taking a hit resets barrier recovery"), Combat->Barrier, 0.f);
	Combat->AdvanceBarrier(37.);
	TestEqual(TEXT("Recover after thirty combat seconds"), Combat->Barrier, 15.f);

	Combat->ApplyUpgrade(Choice::RiotGear);
	TestTrue(TEXT("Fourth relic fits alongside starting equipment"), Combat->ApplyUpgrade(Choice::Blade));
	for (int32 Rank = 0; Rank < 3; ++Rank) Combat->ApplyUpgrade(Choice::CloudTotem);
	TestEqual(TEXT("Upgraded totem occupies one of five held relic slots"), Combat->Loadout.HeldRelics().Num(), 5);
	TestFalse(TEXT("Recipe alone cannot evolve a device"), Combat->Loadout.CanTake(Choice::PulseDetonation));
	for (int32 Rank = 1; Rank < 4; ++Rank) Combat->ApplyUpgrade(Choice::Heater);
	FRandomStream Random(42);
	TestTrue(TEXT("Ready evolution is reserved"), Combat->Loadout.Draw(true, Random).Contains(Choice::PulseDetonation));
	Combat->ApplyUpgrade(Choice::PulseDetonation);
	TestEqual(TEXT("Evolution keeps the recipe's damage modifier"), Combat->Damage(12.f, ELeakDamage::Arts), 18.f);
	TestEqual(TEXT("Evolution keeps the device in its slot"), Combat->Loadout.Rank(Choice::Heater), 4);
	TestFalse(TEXT("An evolution cannot repeat"), Combat->Loadout.CanTake(Choice::PulseDetonation));

	for (int32 Rank = 1; Rank < 4; ++Rank) Combat->ApplyUpgrade(Choice::Sword);
	for (int32 Rank = 0; Rank < 3; ++Rank) Combat->ApplyUpgrade(Choice::Ballista);
	TestTrue(TEXT("Sixth relic fills the last relic slot"), Combat->ApplyUpgrade(Choice::FowlPate));
	TestFalse(TEXT("Full relic slots block a seventh relic"), Combat->Loadout.CanTake(Choice::GaulishCoin));
	const TArray<Choice> LastCard = {Choice::Ballista};
	TestTrue(TEXT("Only the remaining legal card is dealt"), Combat->Loadout.Draw(false, Random) == LastCard);
	Combat->ApplyUpgrade(Choice::Ballista);
	Combat->ApplyUpgrade(Choice::PiercingVolley);
	TestFalse(TEXT("Maxed loadout exhausts supply"), Combat->Loadout.HasUpgrades());

	FLeakLoadout Physical;
	for (int32 Rank = 0; Rank < 4; ++Rank) Physical.Take(Choice::Ballista);
	Physical.Take(Choice::Blade);
	TestTrue(TEXT("Recipe obtained after level four also reserves evolution"), Physical.Draw(true, Random).Contains(Choice::PiercingVolley));
	Physical.Take(Choice::PiercingVolley);
	TestEqual(TEXT("Volley replaces ordinary bolt damage"), Physical.Ballista().Damage, 52.f);
	FLeakLoadout Collector;
	Collector.Initialize(1, {}, 35);
	TestEqual(TEXT("Default record pickup radius"), Collector.ExperiencePickupRadius(), 150.);
	for (int32 Rank = 1; Rank <= 3; ++Rank)
	{
		TestTrue(TEXT("Totem upgrades fit in one relic slot"), Collector.Take(Choice::CloudTotem));
		TestEqual(TEXT("Each rank extends pickup range"), Collector.ExperiencePickupRadius(), 150. + Rank * 60.);
		TestFalse(TEXT("Totem occupies the relic slot"), Collector.CanTake(Choice::Blade));
	}
	TestFalse(TEXT("Maxed totem leaves the card pool"), Collector.CanTake(Choice::CloudTotem));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakRunTest, "LEAK.Slice.RunFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakRunTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ALeakArenaPawn* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!TestNotNull(TEXT("Arena mode"), Mode) || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);

	for (int32 Frame = 0; Frame < 400 && Mode->State() == ELeakRunState::Combat; ++Frame)
		Mode->Tick(0.1f);
	if (!TestTrue(TEXT("First real kill drops collected within 40 seconds"), Mode->State() == ELeakRunState::Supply)) return false;
	AddInfo(FString::Printf(TEXT("First supply at %.2f combat seconds after %d kills"), Mode->Time(), Mode->KillCount()));
	const double SupplyTime = Mode->Time();
	const int32 SupplyKills = Mode->KillCount();
	const TArray<ELeakUpgrade> Expected = {ELeakUpgrade::Heater, ELeakUpgrade::Blade, ELeakUpgrade::RiotGear};
	TestTrue(TEXT("First offer has fixed choices"), Mode->Choices() == Expected);
	Mode->Tick(5.f);
	TestEqual(TEXT("Supply freezes clock"), Mode->Time(), SupplyTime);
	TestEqual(TEXT("Supply freezes enemies"), Mode->KillCount(), SupplyKills);
	Mode->ChooseUpgrade(99);
	TestTrue(TEXT("Invalid submission keeps offer open"), Mode->State() == ELeakRunState::Supply);
	Mode->ChooseUpgrade(0);
	Mode->ChooseUpgrade(0);
	TestEqual(TEXT("Only one altar upgrade is applied"), Pawn->Combat->Loadout.Rank(ELeakUpgrade::Heater), 2);
	TestEqual(TEXT("Only one level is spent"), Pawn->Combat->Level, 2);

	// Keep the player alive while exercising normal spawning and combat up to extraction.
	for (int32 Frame = 0; Frame < 1000 && Mode->Time() < Mode->Duration(); ++Frame)
	{
		if (Mode->State() == ELeakRunState::Supply) Mode->ChooseUpgrade(0);
		Pawn->Combat->Health = 100.f;
		Mode->Tick(0.1f);
	}
	TestTrue(TEXT("Timer ends in victory"), Mode->State() == ELeakRunState::Victory);
	Mode->Tick(1.f);
	TestEqual(TEXT("Result freezes the clock"), Mode->Time(), Mode->Duration());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakFullRunTest, "LEAK.Full.WavesAndChest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakFullRunTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	auto* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!Mode || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);
	Mode->OptionsString = TEXT("?Run=Full?Seed=4247");
	Mode->Tick(0.f);
	auto& Combat = *Pawn->Combat;
	TestEqual(TEXT("Full run has six slots per item group"), Combat.Loadout.Slots(), 6);
	TestEqual(TEXT("Eight minute clock"), Mode->Duration(), 480.);
	TestFalse(TEXT("Starts without the altar"), Combat.Loadout.Has(ELeakUpgrade::Heater));
	Mode->Elapsed = 20.;
	Mode->Tick(0.05f);
	TestEqual(TEXT("No pulse before acquisition"), Combat.HeatWaveId, 0);
	Combat.Experience = Combat.ExperienceNeeded();
	Mode->Tick(0.05f);
	if (!TestTrue(TEXT("First offer includes a new altar"), Mode->Choices().Contains(ELeakUpgrade::Heater))) return false;
	Mode->ChooseUpgrade(Mode->Choices().Find(ELeakUpgrade::Heater));
	TestTrue(TEXT("Altar starts its clock on acquisition"), Combat.WarningEnd > Mode->Time() + 8.);
	for (int32 Rank = 1; Rank < 4; ++Rank) Combat.ApplyUpgrade(ELeakUpgrade::Heater, Mode->Time(), true);
	Combat.ApplyUpgrade(ELeakUpgrade::RiotGear, Mode->Time(), true);
	FRandomStream Random(4247);
	TestFalse(TEXT("Ready recipe initially waits for the chest"), Combat.Loadout.Draw(false, Random).Contains(ELeakUpgrade::PulseDetonation));

	Mode->Elapsed = 60.;
	Mode->Tick(0.05f);
	TestEqual(TEXT("Second wave at one minute"), Mode->WaveIndex, 1);
	Mode->Elapsed = 180.;
	Mode->Tick(0.05f);
	TestEqual(TEXT("Alternating flanks at three minutes"), Mode->WaveIndex, 2);
	auto& Manager = World->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	FMassExecutionContext Context(Manager, 0.016f);
	int32 Defenders = 0;
	Mode->SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (FLeakSlugFragment& Enemy : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
		{
			if (Enemy.Kind != ELeakEnemy::Defender) continue;
			++Defenders;
			Enemy.Position = Pawn->GetActorLocation();
			Mode->DamageSlug(Enemy, 100.f, Enemy.Position, ELeakDamage::Physical);
			TestEqual(TEXT("Defender absorbs 60 percent physical damage"), Enemy.Health, 140.f);
			Mode->DamageSlug(Enemy, 140.f, Enemy.Position, ELeakDamage::Arts);
		}
	});
	TestEqual(TEXT("One scheduled elite"), Defenders, 1);
	const int32 BeforeElite = Combat.Experience;
	Mode->Tick(0.05f);
	if (!TestTrue(TEXT("Collecting the elite drop opens a chest"), Mode->State() == ELeakRunState::Chest)) return false;
	const int32 Level = Combat.Level, Records = Combat.Experience;
	TestEqual(TEXT("Elite record awards eight XP"), Records - BeforeElite, 8);
	const double Opened = Mode->Time();
	Mode->Tick(1.f);
	TestEqual(TEXT("Chest freezes combat"), Mode->Time(), Opened);
	if (!TestTrue(TEXT("Evolution takes reward priority"), Mode->Choices().Contains(ELeakUpgrade::PulseDetonation))) return false;
	Mode->ChooseUpgrade(Mode->Choices().Find(ELeakUpgrade::PulseDetonation));
	TestEqual(TEXT("Free reward preserves XP"), Combat.Experience, Records);
	TestEqual(TEXT("Free reward preserves level"), Combat.Level, Level);
	TestEqual(TEXT("First evolution recorded"), Mode->FirstEvolution, Opened);
	TestTrue(TEXT("Simultaneous earned level queued after chest"), Mode->State() == ELeakRunState::Supply);
	Mode->NextChoiceInput = 0.;
	Mode->ChooseUpgrade(0);
	Mode->Elapsed = 300.;
	Mode->Tick(0.05f);
	TestEqual(TEXT("Four active entry points at five minutes"), Mode->EntryEdges().Num(), 4);
	Mode->Elapsed = 420.;
	Mode->Tick(0.05f);
	bool bFoundHound = false;
	Mode->SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		for (const FLeakSlugFragment& Enemy : Chunk.GetFragmentView<FLeakSlugFragment>())
			bFoundHound |= Enemy.Kind == ELeakEnemy::Hound;
	});
	TestTrue(TEXT("Hounds enter at seven minutes"), bFoundHound);
	Mode->Elapsed = 479.99;
	Mode->Tick(0.1f);
	TestTrue(TEXT("Eight minutes ends the run"), Mode->State() == ELeakRunState::Victory);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakOffscreenSpawnTest, "LEAK.Arena.OffscreenSpawns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakOffscreenSpawnTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	auto* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!Mode || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);
	Mode->Tick(0.f);

	// This view contains the entire old 1700 cm slice spawn ring.
	auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	if (!Camera) return false;
	Camera->OrthoWidth = 10000.f;
	Camera->AspectRatio = 2.f;
	Pawn->SetActorLocationAndRotation(FVector(3200., -2400., 50.), FRotator(0., 117., 0.));
	Mode->Tick(0.f);
	if (!TestTrue(TEXT("Updated spawn view"), Mode->bHasSpawnView)) return false;

	auto& Manager = World->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	Mode->SpawnGroup(Manager);
	Mode->bFullRun = true;
	Mode->WaveIndex = 4;
	Mode->Elapsed = 420.;
	Mode->SpawnGroup(Manager);
	int32 Expected = LeakRunRules(false).Waves[0].Batch + Mode->Wave().Batch;
#if !UE_BUILD_SHIPPING
	Mode->PendingDeveloperSpawns = 3;
	Mode->SpawnDeveloperBatch();
	Expected += 3;
	TestEqual(TEXT("Developer batch was placed"), Mode->PendingDeveloperSpawns, 0);
#endif
	TestEqual(TEXT("Every requested enemy spawned"), Mode->LivingSlugs, Expected);
	const double HalfWidth = Camera->OrthoWidth * 0.5;
	const double HalfHeight = HalfWidth / Camera->AspectRatio;
	for (const FLeakSlugVisual& Enemy : Mode->SlugVisuals)
	{
		const FVector Offset = Enemy.GroundPosition - Camera->GetComponentLocation();
		const double X = FMath::Abs(FVector::DotProduct(Offset, Camera->GetRightVector()));
		const double Y = FMath::Abs(FVector::DotProduct(Offset, Camera->GetUpVector()));
		const double Radius = Mode->EnemyVisualRadii[int32(Enemy.Kind)];
		TestTrue(TEXT("Whole enemy clears the rotated camera after obstacle correction"),
			X > HalfWidth + Radius || Y > HalfHeight + Radius);
	}
	Mode->bHasSpawnView = false;
	TestFalse(TEXT("Missing view defers spawning"), Mode->SpawnEnemyAtEdge(Manager, 0, 0.5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakSnowfieldRoundTripTest, "LEAK.Slice.SnowfieldRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakSnowfieldRoundTripTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	auto* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!Mode || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);
	Mode->Tick(0.05f);

	auto ReadGround = [Mode]()
	{
		TMap<FIntPoint, int32> Ground;
		TInlineComponentArray<UPaperTileMapComponent*> Chunks(Mode);
		for (UPaperTileMapComponent* Chunk : Chunks)
		{
			if (!Chunk->IsVisible()) continue;
			for (int32 Y = 0; Y < Chunk->TileMap->MapHeight; ++Y)
			{
				for (int32 X = 0; X < Chunk->TileMap->MapWidth; ++X)
				{
					const FVector Center = Chunk->GetTileCenterPosition(X, Y, 0, true);
					Ground.Add(FIntPoint(FMath::RoundToInt(Center.X), FMath::RoundToInt(Center.Y)),
						Chunk->GetTile(X, Y, 0).PackedTileIndex);
				}
			}
		}
		return Ground;
	};
	const auto StartGround = ReadGround();
	TInlineComponentArray<UProceduralMeshComponent*> Meshes(Mode);
	UProceduralMeshComponent* Forest = nullptr;
	for (auto* Mesh : Meshes)
		if (Mesh->GetAttachParent() == Mode->Snowfield) Forest = Mesh;
	if (!TestNotNull(TEXT("Independent forest mesh"), Forest)) return false;
	auto ReadFirstTrunk = [Forest](FVector& Out)
	{
		const auto* Section = Forest->GetProcMeshSection(0);
		if (!Section || Section->ProcVertexBuffer.Num() < 4) return false;
		Out = (Section->ProcVertexBuffer[0].Position + Section->ProcVertexBuffer[1].Position) * 0.5;
		return true;
	};
	FVector Trunk;
	if (!TestTrue(TEXT("Visible forest has tree instances"), ReadFirstTrunk(Trunk))) return false;
	const FVector Approach = Trunk - FVector(80., 0., 0.);
	const FVector Stopped = Mode->Snowfield->MoveAroundTrees(Approach, FVector(160., 0., 0.), 28., false);
	TestTrue(TEXT("Player stops at the near side of the visible trunk"), Stopped.Equals(Trunk - FVector(56., 0., 0.), 0.01));
	const FVector Spawn = Mode->Snowfield->MoveAroundTrees(Trunk, FVector::ZeroVector, 22., false);
	TestEqual(TEXT("Enemy spawn is pushed clear of the trunk"), FVector::Dist2D(Spawn, Trunk), 50.);
	FVector Enemy = Approach;
	for (int32 Step = 0; Step < 100; ++Step)
	{
		const FVector Travel = (Trunk + FVector(100., 0., 0.) - Enemy).GetClampedToMaxSize(4.);
		Enemy = Mode->Snowfield->MoveAroundTrees(Enemy, Travel, 22., true);
		if (!TestTrue(TEXT("Pursuing enemy stays outside trunk"), FVector::Dist2D(Enemy, Trunk) >= 49.999)) return false;
	}
	TestTrue(TEXT("Enemy passes around the tree"), Enemy.X > Trunk.X);
	const FIntPoint Post(-256, -512);
	if (!TestEqual(TEXT("Carved post at the starting fork"), StartGround.FindRef(Post), 27)) return false;
	const FVector Drop(Post.X, Post.Y, 35.);
	Mode->ExperienceDrops.Add({Drop, 1});
	const FVector Start = Pawn->GetActorLocation();
	const FVector Diagonal = FVector(1., -1., 0.).GetSafeNormal();
	Pawn->SetActorLocation(Start + Diagonal * 12000.);
	Mode->Tick(0.05f);
	TestTrue(TEXT("Both axes cross the old arena boundary"), Pawn->GetActorLocation().X > 2800. && Pawn->GetActorLocation().Y < -2800.);
	const auto FarGround = ReadGround();
	TestFalse(TEXT("Starting fork has left the visible terrain"), FarGround.Contains(Post));
	TestEqual(TEXT("Distant ground covers the same number of tiles"), FarGround.Num(), StartGround.Num());
	TestTrue(TEXT("Drop retains its world position"), Mode->Records().ContainsByPredicate(
		[&](const FLeakExperienceDrop& Record) { return Record.Position == Drop && Record.PickupTime < 0.; }));
	Pawn->SetActorLocation(Start);
	Mode->Tick(0.05f);
	TestTrue(TEXT("Round trip returns to start"), Pawn->GetActorLocation().Equals(Start, 0.01));
	TestTrue(TEXT("Every returning tile matches its original artwork"), StartGround.OrderIndependentCompareEqual(ReadGround()));
	FVector ReturningTrunk;
	TestTrue(TEXT("Returning forest restores its tree positions"), ReadFirstTrunk(ReturningTrunk) && ReturningTrunk.Equals(Trunk));
	Pawn->SetActorLocation(FVector(Drop.X + 210., Drop.Y, Start.Z));
	Mode->Tick(0.05f);
	TestEqual(TEXT("Record stays beyond the base radius"), Pawn->Combat->Experience, 0);
	Pawn->Combat->Loadout.Take(ELeakUpgrade::CloudTotem);
	Mode->Tick(0.1f);
	TestEqual(TEXT("Totem reaches an existing record at its boundary"), Pawn->Combat->Experience, 1);
	Mode->Tick(0.3f);
	TestEqual(TEXT("Pickup animation awards experience only once"), Pawn->Combat->Experience, 1);
	TestTrue(TEXT("Collected drop is removed"), Mode->ExperienceDrops.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakMovementTest, "LEAK.Slice.CameraRelativeMovement",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FLeakMovementTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(UGameMapsSettings::GetGameDefaultMap(), true);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		APlayerController* Controller = World->GetFirstPlayerController();
		ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr;
		ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
		if (!TestNotNull(TEXT("Arena pawn"), Pawn) || !TestNotNull(TEXT("Arena mode"), Mode)) return true;
		auto* Animation = Pawn->FindComponentByClass<USpineSkeletonAnimationComponent>();
		if (!TestNotNull(TEXT("Talulah animation"), Animation)) return true;
		Mode->Tick(0.1f);
		Mode->StartRun(false);
		const FKey Keys[] = { EKeys::W, EKeys::A, EKeys::S, EKeys::D };
		const FVector2D ScreenDirections[] = { {0, -1}, {-1, 0}, {0, 1}, {1, 0} };
		for (const double Yaw : {0., 125.})
		{
			Pawn->SetActorRotation(FRotator(0., Yaw, 0.));
			Controller->SetControlRotation(Pawn->GetActorRotation());
			Controller->UpdateCameraManager(0.1f);
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
			{
				const float PreviousScale = Animation->GetScaleX();
				const FVector Before = Pawn->GetActorLocation();
				Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index], IE_Pressed, 1.f));
				Controller->PlayerTick(0.1f);
				Mode->Tick(0.1f);
				Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index], IE_Released, 0.f));
				Controller->PlayerTick(0.1f);
				FVector2D Start(0.), End(0.);
				const bool bProjected = Controller->ProjectWorldLocationToScreen(Before, Start)
					&& Controller->ProjectWorldLocationToScreen(Pawn->GetActorLocation(), End);
				TestTrue(FString::Printf(TEXT("%s at yaw %.0f: world delta %s, projected %d, screen delta %s"),
					*Keys[Index].ToString(), Yaw, *(Pawn->GetActorLocation() - Before).ToString(), bProjected, *(End - Start).ToString()),
					bProjected && (End - Start).GetSafeNormal().Equals(ScreenDirections[Index], 0.01));
				const double Horizontal = ScreenDirections[Index].X;
				const float ExpectedScale = Horizontal == 0. ? PreviousScale : float(Horizontal);
				TestEqual(TEXT("Sprite faces horizontal travel and keeps facing on vertical travel"),
					Animation->GetScaleX(), ExpectedScale);
			}
		}
		Pawn->PlaySlash(-Pawn->GetActorRightVector());
		TestEqual(TEXT("Slash faces a target on the left"), Animation->GetScaleX(), -1.f);
		Pawn->Move(FVector::ZeroVector, Animation->GetAnimationDuration(TEXT("Attack")) + 0.1);
		TestEqual(TEXT("After the slash, idle faces the last horizontal movement"), Animation->GetScaleX(), 1.f);
		return true;
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakRestartTest, "LEAK.Slice.RestartFromResult",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FLeakRestartTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(UGameMapsSettings::GetGameDefaultMap(), true);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
		ALeakArenaPawn* Pawn = Cast<ALeakArenaPawn>(World->GetFirstPlayerController()->GetPawn());
		if (!TestNotNull(TEXT("Default map uses arena rules"), Mode) || !TestNotNull(TEXT("Default pawn"), Pawn)) return true;
		Mode->Tick(0.f);
		Mode->StartRun(false);
		Pawn->Combat->Health = 0.f;
		Mode->Tick(0.1f);
		TestTrue(TEXT("Zero health ends run"), Mode->State() == ELeakRunState::Defeat);
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, ULeakArenaWidget::StaticClass());
		if (!TestEqual(TEXT("One arena HUD in the viewport"), Widgets.Num(), 1)) return true;
		TArray<UWidget*> Controls;
		Widgets[0]->WidgetTree->GetAllWidgets(Controls);
		for (UWidget* Control : Controls)
		{
			UButton* Button = Cast<UButton>(Control);
			if (Button && Button->IsVisible())
			{
				Button->OnClicked.Broadcast();
				ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([this, OldMode = TWeakObjectPtr<ALeakArenaMode>(Mode)]()
				{
					UWorld* NewWorld = AutomationCommon::GetAnyGameWorld();
					ALeakArenaMode* NewMode = NewWorld ? NewWorld->GetAuthGameMode<ALeakArenaMode>() : nullptr;
					if (!NewMode || NewMode == OldMode.Get() || NewMode->Time() <= 0.) return false;
					ALeakArenaPawn* NewPawn = CastChecked<ALeakArenaPawn>(NewWorld->GetFirstPlayerController()->GetPawn());
					TestEqual(TEXT("Fresh health"), NewPawn->Combat->Health, 100.f);
					TestEqual(TEXT("Fresh equipment"), NewPawn->Combat->Loadout.Rank(ELeakUpgrade::Heater), 1);
					TestEqual(TEXT("Fresh kill count"), NewMode->KillCount(), 0);
					TestTrue(TEXT("Fresh combat clock"), NewMode->State() == ELeakRunState::Combat && NewMode->Time() < 2.);
					return true;
				}, [this]() { AddError(TEXT("Restart button did not load a fresh run")); return true; }, 20.f));
				return true;
			}
		}
		AddError(TEXT("No result button visible"));
		return true;
	}));
	return true;
}

#endif
